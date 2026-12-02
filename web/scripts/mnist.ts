/**
 * @file mnist.ts
 * @brief MNISTの読込み・VMコード生成・PCホストの学習と推論をCLIへ接続する。
 */
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { join, resolve } from "node:path";
import { readDeviceApi } from "../diagram/ts/python/semantic";
import type { TensorVariable } from "../diagram/ts/python/tensor/tensor-ir";
import type { TensorVmKernel } from "../diagram/ts/python/tensor/tensor-vm";
import { DeepLearningVmRunner, generateDeepLearningVmProgram } from "./dl-vm";
import type { DeepLearningVmProgram, DeepLearningVmProject, TensorVmResultField } from "./dl-vm";
import { readMnistDataset } from "./mnist-data";
import { toWslPath } from "./dl-wsl";

/**
 * @brief MNISTのデータ保存先・固定バッチ・学習条件。
 */
export interface MnistOptions {
    /**
     * @brief IDXまたはgzipの保存先の絶対パス。
     */
    dataDirectory: string;
    /**
     * @brief 生成物と結果の保存先の絶対パス。
     */
    outputDirectory: string;
    /**
     * @brief 学習用データを反復する回数。
     */
    epochs: number;
    /**
     * @brief 1～8の固定バッチ件数。共通VMの128KiBのヒープで扱う。
     */
    batchSize: number;
    /**
     * @brief 正の有限なfloat32のSGD学習率。
     */
    learningRate: number;
    /**
     * @brief 重み初期化と学習用シャッフルのuint32乱数種。
     */
    seed: number;
    /**
     * @brief 学習用の先頭から使う件数。0は全件。
     */
    trainingLimit: number;
    /**
     * @brief テスト用の先頭から使う件数。0は全件。
     */
    testLimit: number;
    /**
     * @brief Windows上で直接起動するC++コンパイラー。
     */
    compiler: string;
    /**
     * @brief コード生成までで終了し、ビルドと学習を行わない。
     */
    generateOnly: boolean;
    /**
     * @brief 不足ファイルのダウンロードを許すか。
     */
    download: boolean;
    /**
     * @brief Windows版Node.jsから既定のWSLのg++とLinux実行ファイルを使う。
     */
    wsl: boolean;
}

/**
 * @brief 値を整数範囲と照合する。
 * @param text コマンドラインの値。
 * @param name 診断へ表示するオプション名。
 * @param minimum 下限。
 * @param maximum 上限。
 * @return 検査済みの整数。
 */
function integer(text: string, name: string, minimum: number, maximum: number): number {
    const value = Number(text);
    if (!Number.isInteger(value) || value < minimum || value > maximum) {
        throw new Error(`${name}には${minimum}～${maximum}の整数を指定してください。`);
    }
    return value;
}

/**
 * @brief MNIST専用のCLI指定を読み、正の学習率と固定バッチの上限を検査する。
 * @param root uroa-pyのルート。
 * @param args mnistの後に続く引数。
 * @return 絶対パスと検査済みの学習条件。
 */
export function readMnistOptions(root: string, args: string[]): MnistOptions {
    const options: MnistOptions = {
        dataDirectory: join(root, "web/tmp/mnist"), outputDirectory: join(root, "web/tmp/dl/mnist"),
        epochs: 5, batchSize: 8, learningRate: 0.5, seed: 1, trainingLimit: 0, testLimit: 0,
        compiler: process.platform === "win32" ? "cl.exe" : "g++", generateOnly: false, download: true, wsl: false
    };
    for (let index = 0; index < args.length; ++index) {
        const name = args[index];
        if (name === "--wsl") {
            options.wsl = true;
            continue;
        }
        if (name === "--generate-only") {
            options.generateOnly = true;
            continue;
        }
        if (name === "--no-download") {
            options.download = false;
            continue;
        }
        const value = args[++index];
        if (!value || value.startsWith("--")) {
            throw new Error(`${name}の値がありません。`);
        }
        switch (name) {
            case "--data":
                options.dataDirectory = resolve(value);
                break;
            case "--out":
                options.outputDirectory = resolve(value);
                break;
            case "--epochs":
                options.epochs = integer(value, name, 1, 10000);
                break;
            case "--batch":
                options.batchSize = integer(value, name, 1, 8);
                break;
            case "--rate":
                options.learningRate = Math.fround(Number(value));
                if (!Number.isFinite(options.learningRate) || options.learningRate <= 0) {
                    throw new Error("--rateには正の有限なfloat32値を指定してください。");
                }
                break;
            case "--seed":
                options.seed = integer(value, name, 0, 0xffffffff);
                break;
            case "--train-limit":
                options.trainingLimit = integer(value, name, 0, 60000);
                break;
            case "--test-limit":
                options.testLimit = integer(value, name, 0, 10000);
                break;
            case "--cxx":
                options.compiler = value;
                break;
            default:
                throw new Error(`不明なMNISTオプション: ${name}`);
        }
    }
    if (options.wsl) {
        if (process.platform !== "win32") {
            throw new Error("--wslはWindows側のCLI用です。WSL内のNode.jsでは--wslを外してください。");
        }
        if (!args.includes("--cxx")) {
            options.compiler = "g++";
        }
        if (/(^|[\\/])cl(?:\.exe)?$/i.test(options.compiler)) {
            throw new Error("--wslではWSL内のg++を使います。--cxxにはLinux用コンパイラーを指定してください。");
        }
    }
    return options;
}

/**
 * @brief 型解析のフィールド番号と生成済みの呼出し順をmain.cppの定数へ変換する。
 * @details 逆伝播式は生成済みカーネルにだけ存在し、この関数はホストとの配置を接続する。
 * @param program サンプル別損失係数付き・初期化専用のVM生成結果。
 * @param options ソースへ埋め込む学習条件。
 * @param cuda CUDA用の集合名とGPU番号。省略時は既存CPU入口。
 * @return PCホストのMNIST入口を呼ぶmain.cpp。
 */
export function generateMnistMain(program: DeepLearningVmProgram, options: MnistOptions,
    cuda?: {
        /**
         * @brief 使用する生成集合のC++名。
         */
        kernelSetName: string;
        /**
         * @brief 使用するGPU番号。
         */
        deviceIndex: number;
    }): string {
    const results = program.results;
    const mapping = program.analysis.layer;
    const compilation = mapping.compilation;
    const layer = compilation.layer;
    const owner = program.analysis.python.api.classes.find(item => item.id === results.modelClassId)!;
    /**
     * @brief 数式の配列を、モデル本体のフィールドへ対応付ける。
     * @param tensor 同じ生成で使用した配列。
     * @return フィールド位置と論理形状。
     */
    const binding = (tensor: TensorVariable): TensorVmResultField => {
        const array = mapping.arrays.find(item => item.tensor === tensor)!;
        return { fieldIndex: owner.fields.find(item => item.name === array.fieldName)!.id - 1,
            name: tensor.name, shape: tensor.shape };
    };
    /**
     * @brief 元の層の配列をバッチ化後の配列へ対応付ける。
     * @param tensor 層定義の配列。
     * @return 同じ数式のバッチ化後の配列。
     */
    const batched = (tensor: TensorVariable): TensorVariable => compilation.batch.bindings
        .find(item => item.original === tensor)!.batched;
    /**
     * @brief 配列の配置をC++集成体の初期値へ変換する。
     * @param field 名前・形状・フィールド番号。
     * @return TensorResultFieldの初期値。
     */
    const fieldSource = (field: TensorVmResultField): string =>
        `{${field.fieldIndex}, ${JSON.stringify(field.name)}, {${field.shape.join(", ")}}}`;
    /**
     * @brief カーネルのIDと引数順をC++の定数へ変換する。
     * @param kernel 同じ生成の呼出し情報。
     * @return MnistKernelCallの初期値。
     */
    const callSource = (kernel: TensorVmKernel): string =>
        `{${kernel.id}, {${kernel.arguments.map(argument => binding(argument.array.tensor).fieldIndex).join(", ")}}}`;
    const layerVariables = new Set(compilation.batch.bindings.map(item => item.batched));
    const target = compilation.loss!.inputs.find(tensor => !layerVariables.has(tensor) && tensor.shape.length === 2)!;
    const parameters = layer.parameters.map(parameter => {
        const value = batched(parameter);
        const gradient = compilation.simplified.gradients.find(item => item.input === value)!.gradient;
        return `{${fieldSource(binding(value))}, ${fieldSource(binding(gradient))}}`;
    });
    const hash = [...Buffer.from(program.analysis.python.api.abiHash, "hex")].join(", ");
    return `/**
 * @file ${cuda ? "main_cuda.cpp" : "main.cpp"}
 * @brief 自動生成した全結合層とMNISTのPC学習入口を接続する。
 */
#include "${cuda ? "tensor_model_cuda.h" : "tensor_model_vm.h"}"
#include "${cuda ? "mnist_cuda.h" : "mnist.h"}"

namespace {
    const uint8_t ApiHash[] = {${hash}}; ///< 同じ解析で使用したABI指紋。
}

/**
 * @brief MNISTの学習・テスト推論・結果保存を行う。
 * @return 正常終了は0、失敗は1。
 */
int main() {
    const BytecodeVM::NativeApi api{ApiHash, nullptr, 0, nullptr, nullptr};
    const uroa::pc::MnistModelLayout layout{
        ${results.modelGlobalSlot}, ${results.modelClassId}, ${results.modelFieldCount}, ${options.batchSize},
        ${fieldSource(binding(batched(layer.inputs[0])))},
        ${fieldSource(results.output)},
        ${fieldSource(binding(target))},
        ${fieldSource(program.sampleWeights!)},
        ${fieldSource(results.loss)},
        ${callSource(mapping.forward)},
        ${callSource(mapping.loss!)},
        ${callSource(mapping.backward)},
        {${parameters.join(",\n            ")}}
    };
    const uroa::pc::MnistTrainingOptions options{
        ${JSON.stringify(options.dataDirectory)}, ${options.epochs}, ${options.learningRate.toExponential()}f,
        ${options.seed}u, ${options.trainingLimit}, ${options.testLimit}
    };
    return uroa::pc::${cuda ? "runMnistCudaProgram" : "runMnistProgram"}(api, ${cuda ? cuda.kernelSetName : program.cpp.kernelSetName}, layout, options${cuda ? ", " + cuda.deviceIndex : ""});
}
`;
}

/**
 * @brief MNIST用の全結合層を微分・簡約し、VMとC++ホストの生成物を保存する。
 * @param root uroa-pyのルート。
 * @param options 読込み済みのデータ保存先と生成条件。
 * @return 共通のPCビルド処理へ渡す生成物。
 */
export async function generateMnistProject(root: string, options: MnistOptions): Promise<DeepLearningVmProject> {
    const directory = options.outputDirectory;
    for (const name of ["program.exe", "program", "result.json", "control.py", "tensor_model_vm.h", "tensor_model_vm.cpp", "main.cpp", "program.bin"]) {
        await rm(join(directory, name), { force: true });
    }
    const api = readDeviceApi(JSON.parse(await readFile(join(root, "web/public/diagram/device/device-api.json"), "utf8")));
    const program = await generateDeepLearningVmProgram({
        sourcePath: join(root, "samples/deep-learning/fc/fully-connected.py"), className: "FullyConnectedLayer",
        constructorArguments: new Map([["input_size", 784], ["output_size", 10]]), batchSize: options.batchSize,
        inputs: { x: null }, parameters: {}, outputName: "y", target: null
    }, api, { sampleWeights: true, initializationOnly: true });
    await mkdir(directory, { recursive: true });
    await writeFile(join(directory, "control.py"), program.controlSource, "utf8");
    await writeFile(join(directory, "tensor_model_vm.h"), program.cpp.header, "utf8");
    await writeFile(join(directory, "tensor_model_vm.cpp"), program.cpp.source, "utf8");
    const runtimeOptions = options.wsl ? { ...options, dataDirectory: await toWslPath(options.dataDirectory) } : options;
    await writeFile(join(directory, "main.cpp"), generateMnistMain(program, runtimeOptions), "utf8");
    await writeFile(join(directory, "program.bin"), program.bytecode);
    console.error(`[保存] ${directory}（MNIST用VM・自動生成CPUカーネル）`);
    return { program, directory, wsl: options.wsl };
}

/**
 * @brief MNISTの公式分割を読み、学習とテスト推論までをPowerShellのCLIから呼ぶ。
 * @details 学習用だけをシャッフルし、テスト用で重みを更新しない。画像を0～1へ正規化し、
 * one-hot教師値との二乗誤差を自動微分する。共有重みをGlorot一様分布、バイアスを0で初期化しSGDで更新する。
 * PCホストはVM配列を保持し、VmTensorRuntime経由で同じ生成集合を繰り返し呼ぶ。
 * --generate-onlyは読込み・生成までで終了する。結果と各画像の予測は生成先のresult.jsonへ保存する。
 * --wslはWindowsのNode.jsとデータを使い、C++ビルド・学習・推論だけを既定のWSLで行う。
 * データ・生成物・結果は同じWindows側の保存先を使い、WSL内への別コピーは作らない。
 * @param root uroa-pyのルートの絶対パス。
 * @param args mnistの後に続くCLI引数。
 */
export async function runMnistCommand(root: string, args: string[]): Promise<void> {
    const options = readMnistOptions(root, args);
    const data = await readMnistDataset(options.dataDirectory, options.download);
    const trainingCount = options.trainingLimit || data.training.count;
    const testCount = options.testLimit || data.test.count;
    if (trainingCount > data.training.count || testCount > data.test.count) {
        throw new Error("指定したMNIST件数がデータの件数を超えています。");
    }
    console.error(`[分割] 学習 ${trainingCount}件 / テスト ${testCount}件（train/t10kを維持）`);
    const project = await generateMnistProject(root, options);
    if (options.generateOnly) {
        return;
    }
    const runner = new DeepLearningVmRunner(root);
    const executable = await runner.build(project, options.compiler);
    await runner.run(executable);
    console.error(`[結果] ${join(project.directory, "result.json")}`);
}
