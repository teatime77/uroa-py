/**
 * @file dl-cli.ts
 * @brief Python層定義の数式解析・生成・CPU実行をNode.jsのコマンドラインへ接続する。
 */
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { basename, dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import {
    analyzeTrainingBatch, createSquaredErrorLoss, formatTensorMath, parseLayerSource, TensorSimplifier
} from "../diagram/ts/python/tensor/tensor-compiler";
import type { TensorCompilation } from "../diagram/ts/python/tensor/tensor-compiler";
import { IndexVariable, TensorVariable } from "../diagram/ts/python/tensor/tensor-ir";
import { TensorDerivationRecorder, TensorDerivationRenderer } from "../diagram/ts/python/tensor/tensor-derivation";
import { readDeepLearningCase } from "./dl-case";
import { DeepLearningVmRunner } from "./dl-vm";
import { runMnistCommand } from "./mnist";
import { runMnistCudaCommand } from "./dl-cuda";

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
 * @brief JSONとPythonを読み、共通の解析・微分・簡約・生成へ渡して成果物を保存する。
 * @details スキーマはdl-case.ts、VMコード生成・ビルド・実行はdl-vm.ts、数式処理はtensor-compiler.tsが所有する。
 * generate/runは生成したカーネルを共有VMから1バッチ呼ぶ。学習データ設定・結果出力・重み更新は後続作業。
 * analyzeは簡約前後のIRと導出をanalysis.jsonへ、数式をforward.tex・loss.tex・backward-before.tex・
 * backward-after.texへ、導出過程をderivation.tex・derivation.htmlへ保存する。
 * analyzeのHTMLはMathMLで直接表示でき、外部ライブラリーをダウンロードしない。
 * analyzeはコード生成・数値計算を行わない。
 * JSON・LaTeX・HTMLの本文はコンソールへ出さず、進行状況と保存先を標準エラーへ表示する。
 * generateはコード保存まで、runだけがC++ビルドとVM実行を行う。
 * @param args 実行ファイル名とスクリプト名を除いたCLI引数。
 */
async function main(args: string[]): Promise<void> {
    if (args[0] === "mnist-cuda") {
        await runMnistCudaCommand(project, args.slice(1));
        return;
    }
    if (args[0] === "mnist") {
        await runMnistCommand(project, args.slice(1));
        return;
    }
    if (args.length === 1 && (args[0] === "--help" || args[0] === "-h")) {
        console.log("使い方: dl-cli.mjs analyze|generate|run case.json [--out directory] [--cxx executable]");
        console.log("analyzeは数式と導出を保存します。generateはVM用Python・C++・バイトコードを保存し、runはビルド・実行まで行います。");
        console.log("学習データの設定と数値結果の出力は未接続です。runは初期値0の配列で実行します。");
        console.log("C++実行時の既定コンパイラー: Windowsはcl.exe（導入済みMSVC環境を自動検出）、他のOSはg++。");
        console.log("MNIST: dl-cli.mjs mnist [--wsl] [--data directory] [--epochs 5] [--batch 8] [--rate 0.5] [--generate-only]");
        console.log("CUDA: dl-cli.mjs mnist-cuda [--nvcc /usr/local/cuda/bin/nvcc] [--device 0] [MNISTと同じオプション]");
        return;
    }
    const options = readOptions(args);
    if (options.command !== "analyze") {
        const runner = new DeepLearningVmRunner(project);
        const generated = await runner.generate(options.casePath, options.output);
        if (options.command === "run") {
            const executable = await runner.build(generated, options.compiler);
            await runner.run(executable);
        }
        return;
    }
    for (const name of ["analysis.json", "forward.tex", "loss.tex", "backward-before.tex", "backward-after.tex", "derivation.tex", "derivation.html"]) {
        await rm(join(options.output, name), { force: true });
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

/**
 * @brief 共通処理の未実装例外もここで1回だけ標準エラーへ出し、非0で終了する。
 */
main(process.argv.slice(2)).catch((error: unknown) => {
    console.error(`エラー: ${error instanceof Error ? error.message : String(error)}`);
    process.exitCode = 1;
});
