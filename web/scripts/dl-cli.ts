/**
 * @file dl-cli.ts
 * @brief Python層定義の数式解析・生成・CPU実行をNode.jsのコマンドラインへ接続する。
 */
import { spawn } from "node:child_process";
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { basename, dirname, join, resolve, sep } from "node:path";
import { fileURLToPath } from "node:url";
import {
    analyzeTrainingBatch, compileTrainingBatch, createSquaredErrorLoss, formatTensorMath, parseLayerSource, TensorSimplifier
} from "../diagram/ts/python/tensor-compiler";
import type { TensorCompilation } from "../diagram/ts/python/tensor-compiler";
import { IndexVariable, TensorVariable } from "../diagram/ts/python/tensor-ir";
import { TensorDerivationRecorder, TensorDerivationRenderer } from "../diagram/ts/python/tensor-derivation";
import { readDeepLearningCase } from "./dl-case";
import { generateCppMain } from "./dl-cpp";

/**
 * @brief scripts/のTSとtmp/の配布mjsが共にweb直下の子ディレクトリーにある配置を使う。
 */
const project = resolve(dirname(fileURLToPath(import.meta.url)), "../..");

/**
 * @brief CLIの操作と、ファイル・コンパイラーの指定。
 */
interface Options {
    command: "analyze" | "generate" | "run";
    casePath: string;
    output: string;
    compiler: string;
}

/**
 * @brief analyze|generate|run case.json [--out directory] [--cxx executable]を読む。
 * @details case.jsonと--outは現在のディレクトリーから解決し、省略時はweb/tmp/dl/<caseの親名>へ出す。
 * C++コンパイラーの既定はWindowsでcl.exe、他のOSでg++。analyze/generateでは起動しない。
 * @param args 実行ファイル名とスクリプト名を除いたCLI引数。
 * @return 操作、case.json、出力先、C++コンパイラーの指定。
 */
function readOptions(args: string[]): Options {
    const command = args[0];
    if ((command !== "analyze" && command !== "generate" && command !== "run") || !args[1] || args[1].startsWith("--")) {
        throw new Error("使い方: dl-cli.mjs analyze|generate|run case.json [--out directory] [--cxx executable]");
    }
    const casePath = resolve(args[1]);
    let output = resolve(project, "web/tmp/dl", basename(dirname(casePath)));
    let compiler = process.platform === "win32" ? "cl.exe" : "g++";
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
 * @brief 数式IRをJSONへ保存する。変数と添字はインスタンスごとのIDで参照し、同名の別添字を区別する。
 * @details 簡約前後の式と導出記録を、そのままIDで参照するJSONへ変換する。実データの計算結果は含めない。
 * @param analysis 微分・簡約・導出記録まで完了した解析結果。
 * @return 変数と添字をIDで参照する、改行付きのJSON文字列。
 */
function analysisJson(analysis: TensorCompilation): string {
    const tensors = new Map<TensorVariable, string>();
    const indices = new Map<IndexVariable, string>();
    const program = JSON.parse(JSON.stringify({
        className: analysis.layer.name, batchSize: analysis.batch.batchSize,
        bindings: analysis.batch.bindings, forward: analysis.batch.forward, loss: analysis.loss,
        differentiated: analysis.differentiated, simplified: analysis.simplified, derivation: analysis.derivation
    }, (_key, value: unknown) => {
        if (value instanceof TensorVariable) {
            if (!tensors.has(value)) {
                tensors.set(value, `t${tensors.size}`);
            }
            return tensors.get(value);
        }
        if (value instanceof IndexVariable) {
            if (!indices.has(value)) {
                indices.set(value, `i${indices.size}`);
            }
            return indices.get(value);
        }
        return value;
    }));
    return JSON.stringify({
        tensors: [...tensors].map(([tensor, id]) => ({ id, name: tensor.name, shape: tensor.shape, charPos: tensor.charPos })),
        indices: [...indices].map(([index, id]) => ({ id, name: index.name, extent: index.extent })), program
    }, null, 2) + "\n";
}

/**
 * @brief シェルを介さず、実行ファイルと引数列を渡して子プロセスを実行する。
 * @details コンパイラーの出力は標準エラーへ流し、計算の標準出力だけをJSONとして回収する。
 * 非0終了・起動失敗では例外を送出し、後続の実行や結果保存へ進まない。
 * @param command 起動する実行ファイル名またはパス。
 * @param args シェルを介さず渡す個別の引数。
 * @param capture 標準出力を文字列として回収する場合はtrue。falseでは標準エラーへ転送する。
 * @return 正常終了時の回収した標準出力。captureがfalseの場合は空文字列。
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
 * @brief WindowsネイティブのMSVC、またはg++互換のコンパイラーへC++17のビルド引数を渡す。
 * @details cl/cl.exeはDeveloper PowerShell for VSの環境を使う。WSLやシェルは起動しない。
 * MSVCのobj・デバッグ情報・実行ファイルは出力先へ置き、ソースのある作業ディレクトリーを汚さない。
 * --cxxは実行ファイル名またはパス1個とし、コンパイラーフラグやシェルコマンドは受け付けない。
 * @param compiler MSVCまたはg++互換コンパイラーの実行ファイル名・パス。
 * @param output ソースとビルド成果物の出力ディレクトリー。
 * @param executable 生成する実行ファイルのパス。
 * @return 指定したコンパイラーへ渡すC++17のデバッグ用ビルド引数。
 */
function cppCompilerArguments(compiler: string, output: string, executable: string): string[] {
    const include = resolve(project, "runtime/tensor/include");
    const sources = [
        join(output, "model.cpp"), join(output, "main.cpp"),
        resolve(project, "runtime/tensor/src/tensor.cpp")
    ];
    if (/^cl(?:\.exe)?$/i.test(basename(compiler))) {
        return [
            "/nologo", "/std:c++17", "/EHsc", "/Od", "/Zi", "/W4", "/utf-8",
            `/I${include}`, `/I${output}`, ...sources,
            `/Fe${executable}`, `/Fo${output}${sep}`, `/Fd${join(output, "compile.pdb")}`,
            "/link", "/DEBUG", `/PDB:${join(output, "program.pdb")}`
        ];
    }
    return [
        "-std=c++17", "-O0", "-g", "-Wall", "-Wextra",
        "-I", include, "-I", output, ...sources, "-o", executable
    ];
}

/**
 * @brief JSONとPythonを読み、共通の解析・微分・簡約・生成へ渡して成果物を保存する。
 * @details スキーマはdl-case.ts、C++のデータ設定・JSON出力はdl-cpp.ts、計算はtensor-compiler.tsが所有する。
 * 初期CLIは出力1個の二乗誤差で、順伝播→損失→逆伝播を1バッチ実行する。重み更新・VMは含めない。
 * 毎回result.jsonを除去し、runでは前回のprogramも除去する。生成・ビルド失敗時に古い結果を使わない。
 * analyzeは簡約前後のIRと導出をanalysis.jsonへ、数式をforward.tex・loss.tex・backward-before.tex・
 * backward-after.texへ、導出過程をderivation.tex・derivation.htmlへ保存する。
 * HTMLはMathMLで直接表示でき、外部ライブラリーをダウンロードしない。コード生成・数値計算はしない。
 * JSON・LaTeX・HTMLの本文はコンソールへ出さず、進行状況と保存先を標準エラーへ表示する。
 * generate/runはC++生成の未実装エラーで止まる。解析用ファイルの保存にはanalyzeを使う。
 * @param args 実行ファイル名とスクリプト名を除いたCLI引数。
 */
async function main(args: string[]): Promise<void> {
    if (args.length === 1 && (args[0] === "--help" || args[0] === "-h")) {
        console.log("使い方: dl-cli.mjs analyze|generate|run case.json [--out directory] [--cxx executable]");
        console.log("analyzeは簡約前後のIR、LaTeX、導出HTMLを保存します。generate/runは未実装のC++生成で停止します。");
        console.log("C++実行時の既定コンパイラー: Windowsはcl.exe（Developer PowerShell for VS）、他のOSはg++。");
        return;
    }
    const options = readOptions(args);
    if (options.command === "analyze") {
        for (const name of ["analysis.json", "forward.tex", "loss.tex", "backward-before.tex", "backward-after.tex", "derivation.tex", "derivation.html"]) {
            await rm(join(options.output, name), { force: true });
        }
    }
    const resultPath = join(options.output, "result.json");
    const executable = join(options.output, process.platform === "win32" ? "program.exe" : "program");
    if (options.command !== "analyze") {
        await rm(resultPath, { force: true });
    }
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
    if (options.command === "analyze") {
        console.error("[解析] バッチ化・平均損失・自動微分・簡約・数式整形");
        const recorder = new TensorDerivationRecorder();
        const analysis = analyzeTrainingBatch(layer, loss, data.batchSize, recorder);
        const simplified = new TensorSimplifier().simplifyDerivative(analysis.differentiated, recorder);
        const derivation = recorder.createReport(layer.name, analysis.differentiated.forward, simplified.backward);
        const renderer = new TensorDerivationRenderer();
        const json = analysisJson({ ...analysis, simplified, derivation });
        const files: readonly (readonly [string, string])[] = [
            ["analysis.json", json], ["forward.tex", formatTensorMath(analysis.batch.forward)],
            ["loss.tex", formatTensorMath(analysis.loss!)],
            ["backward-before.tex", formatTensorMath(analysis.differentiated.backward)],
            ["backward-after.tex", formatTensorMath(simplified.backward)],
            ["derivation.tex", renderer.toLatex(derivation)], ["derivation.html", renderer.toHtml(derivation)]
        ];
        await mkdir(options.output, { recursive: true });
        for (const [name, content] of files) {
            await writeFile(join(options.output, name), content, "utf8");
        }
        console.error(`[保存] ${options.output}（IR・LaTeX・導出HTML）`);
        return;
    }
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
    await runProcess(options.compiler, cppCompilerArguments(options.compiler, options.output, executable), false);
    console.error("[実行] 順伝播・損失・逆伝播");
    const output = await runProcess(executable, [], true);
    const result = JSON.stringify(JSON.parse(output), null, 2) + "\n";
    await writeFile(resultPath, result, "utf8");
    process.stdout.write(result);
}

/**
 * @brief 共通処理の未実装例外もここで1回だけ標準エラーへ出し、非0で終了する。
 */
main(process.argv.slice(2)).catch((error: unknown) => {
    console.error(`エラー: ${error instanceof Error ? error.message : String(error)}`);
    process.exitCode = 1;
});
