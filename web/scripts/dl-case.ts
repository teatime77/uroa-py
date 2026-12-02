/**
 * @file dl-case.ts
 * @brief CLIへ渡すJSONの読込みと、外部の配列データの形状・float32変換を担当する。
 */
import { readFile } from "node:fs/promises";
import { dirname, resolve } from "node:path";

/**
 * @brief 生成する層の選択と、1バッチの再現可能な実行データ。
 */
export interface DeepLearningCase {
    /**
     * @brief JSONの位置から解決したPythonファイルの絶対パス。
     */
    sourcePath: string;
    /**
     * @brief Pythonの層クラス名。
     */
    className: string;
    /**
     * @brief selfを除くコンストラクターの整数引数。
     */
    constructorArguments: ReadonlyMap<string, number>;
    /**
     * @brief バッチ件数。
     */
    batchSize: number;
    /**
     * @brief 入力フィールド名と、バッチを先頭軸に持つ値。
     */
    inputs: Record<string, unknown>;
    /**
     * @brief 共有パラメーター名と値。
     */
    parameters: Record<string, unknown>;
    /**
     * @brief 損失を接続する出力フィールド名。初期CLIでは1個だけ扱う。
     */
    outputName: string;
    /**
     * @brief 出力と同じ形状の教師値。
     */
    target: unknown;
}

/**
 * @brief JSONの辞書を取り出す。配列・null・数値などはこの境界で拒否する。
 * @param value 辞書として検査するJSON値。
 * @param label エラーへ表示する項目名。
 * @return 配列とnullを除くJSONオブジェクト。
 */
function record(value: unknown, label: string): Record<string, unknown> {
    if (value === null || typeof value !== "object" || Array.isArray(value)) {
        throw new Error(`${label}にはJSONオブジェクトを指定してください。`);
    }
    return value as Record<string, unknown>;
}

/**
 * @brief JSONの空でない文字列を取り出す。
 * @param value 文字列として検査するJSON値。
 * @param label エラーへ表示する項目名。
 * @return 空白だけではない文字列。
 */
function text(value: unknown, label: string): string {
    if (typeof value !== "string" || value.trim() === "") {
        throw new Error(`${label}には空でない文字列を指定してください。`);
    }
    return value;
}

/**
 * @brief case.jsonを読み、CLIが所有する設定の型を検査する。
 * @details sourceはcase.jsonからの相対パス。配列の形状は解析後にflattenTensorValuesで検査する。
 * @param path 読み込むcase.jsonのパス。
 * @return 型を検査し、Pythonソースの絶対パスを解決した実行条件。
 */
export async function readDeepLearningCase(path: string): Promise<DeepLearningCase> {
    const data = record(JSON.parse(await readFile(path, "utf8")), "case");
    const arguments_ = record(data.constructor, "constructor");
    const constructorArguments = new Map<string, number>();
    for (const [name, value] of Object.entries(arguments_)) {
        if (typeof value !== "number" || !Number.isSafeInteger(value)) {
            throw new Error(`constructor.${name}には整数を指定してください。`);
        }
        constructorArguments.set(name, value);
    }
    const maximumIndex = 2 ** 31 - 1;
    if (typeof data.batch !== "number" || !Number.isInteger(data.batch)
        || data.batch <= 0 || data.batch > maximumIndex) {
        throw new Error("batchにはi32に収まる正の整数を指定してください。");
    }
    const inputs = record(data.inputs, "inputs");
    if (Object.keys(inputs).length === 0) {
        throw new Error("inputsには1個以上の入力を指定してください。");
    }
    if (!Object.hasOwn(data, "target")) {
        throw new Error("targetに教師値を指定してください。");
    }
    return {
        sourcePath: resolve(dirname(path), text(data.source, "source")),
        className: text(data.class, "class"),
        constructorArguments,
        batchSize: data.batch,
        inputs,
        parameters: record(data.parameters, "parameters"),
        outputName: text(data.output, "output"),
        target: data.target
    };
}

/**
 * @brief 余分なデータや不足を黙って無視せず、解析結果とフィールド名を照合する。
 * @param values 入力またはパラメーターの名前と外部データ。
 * @param names 解析した層から得た、必要な配列フィールド名。
 * @param label エラーへ表示する入力区分名。
 */
export function checkTensorFields(values: Record<string, unknown>, names: readonly string[], label: string): void {
    for (const name of names) {
        if (!Object.hasOwn(values, name)) {
            throw new Error(`${label}.${name}の値がありません。`);
        }
    }
    for (const name of Object.keys(values)) {
        if (!names.includes(name)) {
            throw new Error(`${label}.${name}は解析した層に存在しません。`);
        }
    }
}

/**
 * @brief 外部の入れ子配列を固定形状と照合し、行優先のfloat32値へ変換する。
 * @details スカラーのshape=[]は数値1個を受け取る。float32で非有限になる値もここで拒否する。
 * @param value 数値または固定形状の入れ子配列。
 * @param shape 必要な各軸長。空配列はスカラー。
 * @param label エラーへ表示する配列名。
 * @return 行優先に平坦化し、float32へ丸めた有限の値。
 */
export function flattenTensorValues(value: unknown, shape: readonly number[], label: string): number[] {
    const values: number[] = [];
    /**
     * @brief 入れ子配列の形状と値を検査し、float32値を行優先で追加する。
     * @param item 現在の軸で検査する配列またはスカラー。
     * @param axis 形状を照合する現在の軸番号。
     */
    function append(item: unknown, axis: number): void {
        if (axis === shape.length) {
            if (typeof item !== "number" || !Number.isFinite(Math.fround(item))) {
                throw new Error(`${label}の各要素には有限のfloat32値を指定してください。`);
            }
            values.push(Math.fround(item));
            return;
        }
        if (!Array.isArray(item) || item.length !== shape[axis]) {
            throw new Error(`${label}の形状が一致しません。必要な形状: [${shape.join(", ")}]`);
        }
        for (const child of item) {
            append(child, axis + 1);
        }
    }
    append(value, 0);
    return values;
}
