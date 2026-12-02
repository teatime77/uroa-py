/** Python層定義の生成・CPU実行をNode.jsのコマンドラインへ接続する。 */
import { spawn } from "node:child_process";
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { basename, dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import {
    compileTrainingBatch, createSquaredErrorLoss, formatTensorMath, parseLayerSource
} from "../diagram/ts/python/tensor-compiler";
import { TensorVariable } from "../diagram/ts/python/tensor-ir";
import { readDeepLearningCase } from "./dl-case";
import { generateCppMain } from "./dl-cpp";

/** scripts/のTSとtmp/の配布mjsが共にweb直下の子ディレクトリーにある配置を使う。 */
const project = resolve(dirname(fileURLToPath(import.meta.url)), "../..");

/** CLIの操作と、ファイル・コンパイラーの指定。 */
interface Options {
    command: "generate" | "run";
    casePath: string;
    output: string;
    compiler: string;
}

/**
 * generate|run case.json [--out directory] [--cxx executable]を読む。
 * case.jsonと--outは現在のディレクトリーから解決し、省略時はweb/tmp/dl/<caseの親名>へ出す。
 */
function readOptions(args: string[]): Options {
    const command = args[0];
    if ((command !== "generate" && command !== "run") || !args[1] || args[1].startsWith("--")) {
        throw new Error("使い方: dl-cli.mjs generate|run case.json [--out directory] [--cxx executable]");
    }
    const casePath = resolve(args[1]);
    let output = resolve(project, "web/tmp/dl", basename(dirname(casePath)));
    let compiler = "g++";
    for (let index = 2; index < args.length; index += 2) {
        const option = args[index];
        const value = args[index + 1];
        if (!value || value.startsWith("--")) {
            throw new Error(`${option}の値がありません。`);
        }
        if (option === "--out") {
            output = resolve(value);
        }
        else if (option === "--cxx") {
            compiler = value;
        }
        else {
            throw new Error(`不明なオプション: ${option}`);
        }
    }
    return { command, casePath, output, compiler };
}

/**
 * シェルを介さず、実行ファイルと引数列を渡して子プロセスを実行する。
 * コンパイラーの出力は標準エラーへ流し、計算の標準出力だけをJSONとして回収する。
 * 非0終了・起動失敗では例外を送出し、後続の実行や結果保存へ進まない。
 */
function runProcess(command: string, args: string[], capture: boolean): Promise<string> {
    return new Promise((resolve_, reject) => {
        const child = spawn(command, args, { stdio: ["ignore", "pipe", "inherit"], shell: false });
        let output = "";
        if (capture) {
            child.stdout.setEncoding("utf8");
            child.stdout.on("data", (text: string) => {
                output += text;
            });
        }
        else {
            child.stdout.pipe(process.stderr);
        }
        child.once("error", reject);
        child.once("close", (code, signal) => {
            if (code !== 0) {
                reject(new Error(`${command}が失敗しました: ${signal ?? code}`));
                return;
            }
            resolve_(output);
        });
    });
}

/**
 * JSONとPythonを読み、共通の解析・微分・簡約・生成へ渡して成果物を保存する。
 * スキーマはdl-case.ts、C++のデータ設定・JSON出力はdl-cpp.ts、計算はtensor-compiler.tsが所有する。
 * 初期CLIは出力1個の二乗誤差で、順伝播→損失→逆伝播を1バッチ実行する。重み更新・VMは含めない。
 * 毎回result.jsonを除去し、runでは前回のprogramも除去する。生成・ビルド失敗時に古い結果を使わない。
 * 数式処理は現在未実装のため、解析入口の例外で止まり、模擬のソースや結果は作らない。
 */
async function main(args: string[]): Promise<void> {
    if (args.length === 1 && (args[0] === "--help" || args[0] === "-h")) {
        console.log("使い方: dl-cli.mjs generate|run case.json [--out directory] [--cxx executable]");
        console.log("現在、順伝播式の解析・自動微分・C++生成は未実装エラーで停止します。");
        return;
    }
    const options = readOptions(args);
    const resultPath = join(options.output, "result.json");
    const executable = join(options.output, process.platform === "win32" ? "program.exe" : "program");
    await rm(resultPath, { force: true });
    if (options.command === "run") {
        await rm(executable, { force: true });
    }
    const data = await readDeepLearningCase(options.casePath);
    const source = await readFile(data.sourcePath, "utf8");
    console.error(`[解析] ${data.sourcePath}: ${data.className}`);
    const layer = parseLayerSource(source, data.className, data.constructorArguments,
        Object.keys(data.inputs), [data.outputName]);
    if (layer.outputs.length !== 1) {
        throw new Error("初期CLIは層の出力1個だけを扱います。");
    }
    const target = new TensorVariable("target", layer.outputs[0].shape, -1);
    const loss = createSquaredErrorLoss(layer.outputs[0], target);
    console.error("[生成] バッチ化・自動微分・数式簡約・C++生成");
    const artifact = compileTrainingBatch(layer, loss, data.batchSize);
    const mainSource = generateCppMain(artifact, data);
    const forwardMath = formatTensorMath(artifact.compilation.batch.forward);
    const backwardBefore = formatTensorMath(artifact.compilation.differentiated.backward);
    const backwardAfter = formatTensorMath(artifact.compilation.simplified.backward);
    await mkdir(options.output, { recursive: true });
    await writeFile(join(options.output, "model.h"), artifact.header, "utf8");
    await writeFile(join(options.output, "model.cpp"), artifact.source, "utf8");
    await writeFile(join(options.output, "main.cpp"), mainSource, "utf8");
    await writeFile(join(options.output, "forward.tex"), forwardMath, "utf8");
    await writeFile(join(options.output, "backward-before.tex"), backwardBefore, "utf8");
    await writeFile(join(options.output, "backward-after.tex"), backwardAfter, "utf8");
    console.error(`[保存] ${options.output}`);
    if (options.command === "generate") {
        return;
    }
    console.error(`[ビルド] ${options.compiler}`);
    await runProcess(options.compiler, [
        "-std=c++17", "-O0", "-g", "-Wall", "-Wextra",
        "-I", resolve(project, "runtime/tensor/include"), "-I", options.output,
        join(options.output, "model.cpp"), join(options.output, "main.cpp"),
        resolve(project, "runtime/tensor/src/tensor.cpp"), "-o", executable
    ], false);
    console.error("[実行] 順伝播・損失・逆伝播");
    const output = await runProcess(executable, [], true);
    const result = JSON.stringify(JSON.parse(output), null, 2) + "\n";
    await writeFile(resultPath, result, "utf8");
    process.stdout.write(result);
}

/** 共通処理の未実装例外もここで1回だけ標準エラーへ出し、非0で終了する。 */
main(process.argv.slice(2)).catch((error: unknown) => {
    console.error(`エラー: ${error instanceof Error ? error.message : String(error)}`);
    process.exitCode = 1;
});
