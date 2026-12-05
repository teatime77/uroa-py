/**
 * @file dl-vm.ts
 * @brief PC用のVMコード生成・保存・ビルド・実行をつなぐ。
 */
import { spawn } from "node:child_process";
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { basename, join, posix, resolve, sep } from "node:path";
import { analyzeTrainingBatch, createSquaredErrorLoss, parseLayerSource, TensorSimplifier } from "../diagram/ts/python/tensor/tensor-compiler";
import { TensorVariable } from "../diagram/ts/python/tensor/tensor-ir";
import { parsePython } from "../diagram/ts/python/parser";
import { ClassDefinition, Fn } from "../diagram/ts/python/syntax";
import { readDeviceApi } from "../diagram/ts/python/semantic";
import type { DeviceApi } from "../diagram/ts/python/semantic";
import { createTensorVmLayer, TensorVmCompiler } from "../diagram/ts/python/tensor/tensor-vm";
import type { TensorVmAnalysis, TensorVmCppArtifact } from "../diagram/ts/python/tensor/tensor-vm";
import { readDeepLearningCase } from "./dl-case";
import type { DeepLearningCase } from "./dl-case";
import { getMsvcEnvironment } from "./dl-msvc";
import { toWslPath } from "./dl-wsl";

/**
 * @brief データセット学習へ接続するときのVM生成条件。
 */
export interface TensorVmGenerationOptions {
    /**
     * @brief 末尾の不完全バッチを損失・勾配から除くため、サンプルごとの損失係数を加える。
     */
    readonly sampleWeights?: boolean;
    /**
     * @brief モデルの確保だけでVMを終了し、PCホストが同じVM配列で計算を繰り返す。
     */
    readonly initializationOnly?: boolean;
}

/**
 * @brief 終了時にモデルから取り出すfloat32配列のフィールド。
 * @details platforms/pc/include/tensor_program.hのTensorResultFieldと対応する。
 */
export interface TensorVmResultField {
    /**
     * @brief 解析で解決したモデル本体のValueスロット番号。バイトオフセットではない。
     */
    readonly fieldIndex: number;
    /**
     * @brief JSONへ出す元の出力名または微分対象名。勾配名は対象ごとに一意。
     */
    readonly name: string;
    /**
     * @brief 行優先の論理形状。空配列は要素数1のスカラー。
     */
    readonly shape: readonly number[];
}

/**
 * @brief 同じ制御コードの解析から解決する、1モデルの結果の配置。
 */
export interface TensorVmResultLayout {
    /**
     * @brief モデル参照を保持する大域スロット番号。
     */
    readonly modelGlobalSlot: number;
    /**
     * @brief モデル本体の非0の型ID。
     */
    readonly modelClassId: number;
    /**
     * @brief モデル本体にあるValueスロットの総数。
     */
    readonly modelFieldCount: number;
    /**
     * @brief バッチ先頭軸を含む、指定された層出力。
     */
    readonly output: TensorVmResultField;
    /**
     * @brief バッチ平均損失の長さ1の配列。shapeは空配列。
     */
    readonly loss: TensorVmResultField;
    /**
     * @brief 自動微分で生成した入力・共有パラメーターの勾配。
     */
    readonly gradients: readonly TensorVmResultField[];
}

/**
 * @brief 同じ数式・型解析から生成し、一緒に保存・実行する成果物。
 */
export interface DeepLearningVmProgram {
    /**
     * @brief 層・固定形状・入力名を選択した実行条件。数値データの転送はまだ行わない。
     */
    readonly case: DeepLearningCase;
    /**
     * @brief np.zerosで配列確保後、forward・loss・backwardを1バッチ実行するVM用Python。
     */
    readonly controlSource: string;
    /**
     * @brief controlSourceの解析結果。診断がある場合は生成を中止する。
     */
    readonly analysis: TensorVmAnalysis;
    /**
     * @brief 既存のTensorVmCompilerが生成したC++カーネルと登録集合。
     */
    readonly cpp: TensorVmCppArtifact;
    /**
     * @brief cppの集合ハッシュを持つversion 8のバイトコード。
     */
    readonly bytecode: Uint8Array;
    /**
     * @brief 同じ解析から解決したモデルと結果の配置。
     */
    readonly results: TensorVmResultLayout;
    /**
     * @brief sampleWeightsを指定した場合の、バッチ内の損失係数配列。
     */
    readonly sampleWeights?: TensorVmResultField;
}

/**
 * @brief case.jsonの条件から、順伝播式の解析・バッチ化・微分・簡約とVM用生成を行う。
 * @details 既存の数式処理とTensorVmCompilerを使う。case_.inputsは入力名だけを使い、
 * 入力・重み・教師値の転送と結果取得は後続作業とする。配列はVMのnp.zerosで確保する。
 * 逆伝播は順伝播式から生成する。ファイル保存・ビルド・実行は行わない。
 * @param case_ 読込み済みの実行条件。sourcePathから層のPython定義を読む。
 * @param api CPU用解析で使用する、正本から読込み済みのdevice API。
 * @param options サンプル別の損失係数と、初期化だけを行う制御コードの指定。
 * @return C++・バイトコード・結果配置を一組にした生成結果。
 */
export async function generateDeepLearningVmProgram(case_: DeepLearningCase,
    api: DeviceApi, options: TensorVmGenerationOptions = {}): Promise<DeepLearningVmProgram> {
    const source = await readFile(case_.sourcePath, "utf8");
    const layer = parseLayerSource(source, case_.className, case_.constructorArguments,
        Object.keys(case_.inputs), [case_.outputName]);
    const names = new Set([...layer.forward.inputs, ...layer.forward.equations.map(equation => equation.output)]
        .map(tensor => tensor.name));
    let targetName = "target";
    while (names.has(targetName)) {
        targetName += "_";
    }
    const target = new TensorVariable(targetName, layer.outputs[0].shape, -1);
    names.add(targetName);
    let weightName = "sampleWeight";
    while (names.has(weightName)) {
        weightName += "_";
    }
    const weight = new TensorVariable(weightName, [], -1);
    const loss = createSquaredErrorLoss(layer.outputs[0], target);
    // 最終バッチの有効な行にB/N、空き行に0を渡すと、既存のバッチ平均が実件数Nの平均になる。
    const sampleLoss = options.sampleWeights ? {
        ...loss, inputs: [...loss.inputs, weight], equations: loss.equations.map(equation => ({
            ...equation, value: {
                kind: "binary" as const, operator: "*" as const, left: equation.value,
                right: { kind: "load" as const, tensor: weight, indices: [], charPos: -1 }, charPos: -1
            }
        }))
    } : loss;
    const training = analyzeTrainingBatch(layer, sampleLoss, case_.batchSize);
    const simplified = new TensorSimplifier().simplifyDerivative(training.differentiated);
    const mapping = createTensorVmLayer({ ...training, simplified });
    const original = parsePython(source);
    const definition = original.block.statements.find(statement => statement instanceof ClassDefinition
        && statement.name === case_.className) as ClassDefinition;
    const init = definition.block.statements.find(statement => statement instanceof Fn
        && statement.name === "__init__") as Fn;
    const arguments_ = init.args.slice(1).map(parameter => {
        const value = case_.constructorArguments.get(parameter.name);
        if (value === undefined) {
            throw new Error(`コンストラクターの整数引数がありません: ${parameter.name}`);
        }
        return value.toString();
    });
    let modelName = "__dl_model";
    while (source.includes(modelName)) {
        modelName += "_";
    }
    const control = `${source}\n\n${modelName} = ${case_.className}(${arguments_.join(", ")})\n`
        + (options.initializationOnly ? "" : `${modelName}.forward()\n${modelName}.loss()\n${modelName}.backward()\n`);
    const compiler = new TensorVmCompiler();
    const module = compiler.createModule(parsePython(control), mapping);
    const analysis = await compiler.analyze(module, mapping, api);
    if (analysis.python.diagnostics.length !== 0) {
        throw new Error(analysis.python.diagnostics.map(diagnostic => diagnostic.message).join("\n"));
    }
    const cpp = await compiler.generateCpp(mapping);
    const bytecode = compiler.generateBytecode(analysis, cpp);
    const model = analysis.python.globals.get(modelName)!;
    const owner = analysis.python.api.classes.find(item => model.type?.kind === "object" && item.id === model.type.classId)!;
    /**
     * @brief 数式変数をモデル本体のフィールド位置へ対応付ける。
     * @param tensor 同じ生成で割り当てた配列の数式変数。
     * @param name 出力結果へ使う元の名前。
     * @return フィールド位置・名前・論理形状。
     */
    const field = (tensor: TensorVariable, name = tensor.name): TensorVmResultField => {
        const array = mapping.arrays.find(item => item.tensor === tensor)!;
        const definition = owner.fields.find(item => item.name === array.fieldName)!;
        return { fieldIndex: definition.id - 1, name, shape: tensor.shape };
    };
    const output = training.batch.bindings.find(binding => binding.original === layer.outputs[0])!.batched;
    const results: TensorVmResultLayout = {
        modelGlobalSlot: model.slot, modelClassId: owner.id, modelFieldCount: owner.fields.length,
        output: field(output), loss: field(mapping.lossValue!.tensor),
        gradients: simplified.gradients.map(gradient => field(gradient.gradient,
            training.batch.bindings.find(binding => binding.batched === gradient.input)?.original.name ?? gradient.input.name))
    };
    const sampleWeights = options.sampleWeights
        ? field(mapping.arrays.find(array => array.tensor.name === weightName)!.tensor) : undefined;
    return { case: case_, controlSource: module.source!, analysis, cpp, bytecode, results, sampleWeights };
}

/**
 * @brief 生成集合とバイトコードをPCホストへ渡すmain.cppを生成する。
 * @details tensor_model_vm.hをincludeし、program.binを読み、runTensorProgramを呼ぶ。
 * 解析に使ったAPIのABIハッシュとprintのID・シグネチャを使う登録表を生成する。
 * 制御コードのprintは標準エラーへ送る。数値結果の出力は行わず、失敗時は非0で終了する。
 * @param program 同じ生成呼出しが返したコードと解析結果。
 * @return platforms/pcのホストと共有VM・tensorをリンクするC++エントリーのソース。
 */
export function generateDeepLearningVmMain(program: DeepLearningVmProgram): string {
    const api = program.analysis.python.api;
    const print = api.functions.find(fn => fn.name === "print");
    if (!print || print.parameters.length !== 1 || print.parameters[0].type.kind !== "str"
        || print.returnType.kind !== "none") {
        throw new Error("PCホストに対応するprint(str)のAPI定義がありません。");
    }
    const hash = [...Buffer.from(api.abiHash, "hex")].join(", ");
    return `/**
 * @file main.cpp
 * @brief 同じ生成のCPU集合とバイトコードを共有VMで実行する。
 */
#include "tensor_model_vm.h"
#include "tensor_program.h"
#include "bytecode_format.h"
#include <exception>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
    const uint8_t ApiHash[] = {${hash}}; ///< 解析時のAPIのABI指紋。

    /**
     * @brief 制御コードのprintを標準エラーへ同期出力する。
     * @param call 借用した文字列引数と戻り値領域。
     * @return 型・出力が正常ならNone。
     */
    BytecodeVM::Error print(BytecodeVM::NativeCall &call) {
        if (call.argumentSlots != 1 || call.resultSlots != 1) {
            return BytecodeVM::Error::Operand;
        }
        const char *text = nullptr;
        size_t length = 0;
        if (!call.vm.stringBytes(call.arguments[0], text, length)) {
            return BytecodeVM::Error::Type;
        }
        std::cerr.write(text, std::streamsize(length));
        std::cerr << '\\n' << std::flush;
        call.results[0].type = BytecodeVM::Type::None;
        return std::cerr ? BytecodeVM::Error::None : BytecodeVM::Error::NativeFailure;
    }
}

/**
 * @brief バイトコードを読み、順伝播・損失・逆伝播の終了状態を返す。
 * @param argc 実行ファイル名を含む引数数。
 * @param argv 省略可能なバイトコードのパス。既定はprogram.bin。
 * @return 正常終了は0、読込み・VM実行の失敗は1、引数不正は2。
 */
int main(int argc, char **argv) {
    if (argc > 2) {
        std::cerr << "Usage: program.exe [program.bin]\\n";
        return 2;
    }
    try {
        std::ifstream input(argc == 2 ? argv[1] : "program.bin", std::ios::binary | std::ios::ate);
        const auto length = input.tellg();
        if (!input || length < 0 || length > std::streamoff(BytecodeFormat::MaxLength)) {
            std::cerr << "Invalid bytecode file length\\n";
            return 1;
        }
        std::vector<uint8_t> image(static_cast<size_t>(length));
        input.seekg(0);
        input.read(reinterpret_cast<char *>(image.data()), std::streamsize(image.size()));
        if (!input) {
            std::cerr << "Cannot read bytecode file\\n";
            return 1;
        }
        const BytecodeVM::NativeEntry entry{${print.nativeId}, 1, 1, print};
        const BytecodeVM::NativeApi api{ApiHash, &entry, 1, nullptr, nullptr};
        uint32_t errorPc = 0;
        const auto error = uroa::pc::runTensorProgram(image.data(), image.size(), api,
            ${program.cpp.kernelSetName}, errorPc);
        if (error != BytecodeVM::Error::None) {
            std::cerr << "VM error " << unsigned(error) << " at " << errorPc << '\\n';
            return 1;
        }
        return 0;
    }
    catch (const std::exception &error) {
        std::cerr << error.what() << '\\n';
        return 1;
    }
}
`;
}

/**
 * @brief PCに保存した生成物。各パスは絶対パス。
 */
export interface DeepLearningVmProject {
    /**
     * @brief Windowsから既定のWSLを使ってビルド・実行する場合はtrue。省略時は同じOSで行う。
     */
    readonly wsl?: boolean;
    /**
     * @brief 保存したコードと結果配置の生成元。
     */
    readonly program: DeepLearningVmProgram;
    /**
     * @brief control.py・tensor_model_vm.h/.cpp・main.cpp・program.binを保存するディレクトリー。
     */
    readonly directory: string;
}

/**
 * @brief 共有C++ VMと生成集合をリンクした実行ファイル。
 */
export interface DeepLearningVmExecutable {
    /**
     * @brief このビルドが使用した生成物。
     */
    readonly project: DeepLearningVmProject;
    /**
     * @brief Windows側または同じOS側で参照する実行ファイルの絶対パス。WSL/Linux版はprogram。
     */
    readonly path: string;
}

/**
 * @brief JSONへ保存する有限のfloat32配列。スカラーはshape=[]・valuesの長さ1。
 */
export interface DeepLearningTensorResult {
    /**
     * @brief バッチ軸を含む論理形状。
     */
    readonly shape: readonly number[];
    /**
     * @brief 行優先で平坦化した全要素。表示用の省略はしない。
     */
    readonly values: readonly number[];
}

/**
 * @brief 後続の結果取得用のoutput・loss・gradients形式。現在のrunはこの型を返さない。
 */
export interface DeepLearningVmResult {
    /**
     * @brief 指定された層出力。
     */
    readonly output: DeepLearningTensorResult;
    /**
     * @brief 有限のバッチ平均損失。
     */
    readonly loss: number;
    /**
     * @brief 微分対象名をキーにした勾配。
     */
    readonly gradients: Readonly<Record<string, DeepLearningTensorResult>>;
}

/**
 * @brief CLIから生成・ビルド・実行を明示的に呼ぶ。project.wsl指定時はC++処理をWSLで行う。
 */
export class DeepLearningVmRunner {
    /**
     * @brief 共有ソースとdevice APIを探すuroa-pyの絶対パス。
     */
    readonly repositoryRoot: string;
    /**
     * @brief 共有ソースとdevice APIを探す基準を指定する。
     * @param repositoryRoot uroa-pyのルートの絶対パス。
     */
    constructor(repositoryRoot: string) {
        this.repositoryRoot = resolve(repositoryRoot);
    }

    /**
     * @brief 実行条件を読み、VM用プログラムとmain.cppを生成して保存する。
     * @details 解析・微分・簡約は既存処理を使い、ビルドと実行は行わない。データ転送は未実装。
     * 生成開始時に出力先の古いprogram.exe・result.jsonを除く。進捗と保存先だけを表示し、
     * analysis.jsonを含む解析結果の本文はコンソールへ出力しない。
     * @param casePath case.jsonのパス。
     * @param outputDirectory 生成ファイルの保存先。
     * @return 保存した生成物。
     */
    async generate(casePath: string, outputDirectory: string): Promise<DeepLearningVmProject> {
        const directory = resolve(outputDirectory);
        await rm(join(directory, "program.exe"), { force: true });
        await rm(join(directory, "program"), { force: true });
        await rm(join(directory, "result.json"), { force: true });
        // 途中で失敗した場合に、前回の生成物を新しい組として使わせない。
        for (const name of ["control.py", "tensor_model_vm.h", "tensor_model_vm.cpp", "main.cpp", "program.bin"]) {
            await rm(join(directory, name), { force: true });
        }
        const case_ = await readDeepLearningCase(casePath);
        const apiPath = join(this.repositoryRoot, "web/public/diagram/device/device-api.json");
        const api = readDeviceApi(JSON.parse(await readFile(apiPath, "utf8")));
        console.error(`[生成] ${case_.sourcePath}: ${case_.className}（VM・CPUカーネル）`);
        const program = await generateDeepLearningVmProgram(case_, api);
        const main = generateDeepLearningVmMain(program);
        await mkdir(directory, { recursive: true });
        await writeFile(join(directory, "control.py"), program.controlSource, "utf8");
        await writeFile(join(directory, "tensor_model_vm.h"), program.cpp.header, "utf8");
        await writeFile(join(directory, "tensor_model_vm.cpp"), program.cpp.source, "utf8");
        await writeFile(join(directory, "main.cpp"), main, "utf8");
        await writeFile(join(directory, "program.bin"), program.bytecode);
        console.error(`[保存] ${directory}（学習データ設定・結果出力は未接続）`);
        return { program, directory };
    }

    /**
     * @brief 生成C++・PCホスト・共有VM・tensorをC++17のデバッグ設定でビルドする。
     * @details 既存ビルド処理と同じくspawnのshell:falseを使い、パスは別々の引数で渡す。
     * ビルド前に古い実行ファイルを除き、失敗時は例外を返す。実行は行わない。
     * WindowsのMSVCはdl-msvc.tsで開発環境を自動検出し、子プロセスだけへ適用する。
     * project.wslがtrueなら入力・出力パスを変換してWSLのg++を起動し、Linux版programを作る。
     * @param project 同じ生成呼出しが保存したプログラム。
     * @param compiler 実行先OSのコンパイラー。省略時はWindowsでcl.exe、WSL/Linuxでg++。
     * @return ビルドが成功した実行ファイル。
     */
    async build(project: DeepLearningVmProject,
        compiler = process.platform === "win32" && !project.wsl ? "cl.exe" : "g++"): Promise<DeepLearningVmExecutable> {
        const binaryName = process.platform === "win32" && !project.wsl ? "program.exe" : "program";
        const path = join(project.directory, binaryName);
        await rm(path, { force: true });
        const root = project.wsl ? await toWslPath(this.repositoryRoot) : this.repositoryRoot;
        const directory = project.wsl ? await toWslPath(project.directory) : project.directory;
        const buildJoin = project.wsl ? posix.join : join;
        const binary = buildJoin(directory, binaryName);
        const includes = [directory, ...["platforms/pc/include", "runtime/vm/include", "runtime/tensor/include",
            "runtime/protocol/include"].map(include => buildJoin(root, include))];
        const sources = [buildJoin(directory, "main.cpp"), buildJoin(directory, "tensor_model_vm.cpp"),
            ...["platforms/pc/src/tensor_program.cpp", "platforms/pc/src/mnist.cpp", "runtime/tensor/src/tensor_vm.cpp",
                "runtime/vm/src/bytecode_vm.cpp", "runtime/vm/src/bytecode_format.cpp",
                "runtime/vm/src/bytecode_validation.cpp", "runtime/vm/src/bytecode_heap.cpp", "runtime/vm/src/server_values.cpp",
                "runtime/vm/src/numpy_native.cpp", "runtime/protocol/src/uroa_wire.generated.cpp"]
                .map(source => buildJoin(root, source))];
        const args = /^cl(?:\.exe)?$/i.test(basename(compiler)) ? [
            "/nologo", "/std:c++17", "/EHsc", "/Od", "/Zi", "/W4", "/utf-8",
            ...includes.map(include => `/I${include}`), ...sources,
            `/Fe${path}`, `/Fo${project.directory}${sep}`, `/Fd${join(project.directory, "compile.pdb")}`,
            "/link", "/DEBUG", `/PDB:${join(project.directory, "program.pdb")}`
        ] : ["-std=c++17", "-O0", "-g", "-Wall", "-Wextra",
            ...includes.flatMap(include => ["-I", include]), ...sources, "-o", binary];
        console.error(`[ビルド] ${project.wsl ? "WSL " : ""}${compiler}`);
        try {
            if (project.wsl) {
                await runVmProcess("wsl.exe", ["--cd", directory, "--exec", compiler, ...args], project.directory);
                return { project, path };
            }
            const command = compiler.includes("/") || compiler.includes("\\") ? resolve(compiler) : compiler;
            const environment = process.platform === "win32" && /^cl(?:\.exe)?$/i.test(basename(compiler))
                ? await getMsvcEnvironment() : process.env;
            await runVmProcess(command, args, project.directory, environment);
        }
        catch (error) {
            await rm(path, { force: true });
            throw error;
        }
        return { project, path };
    }

    /**
     * @brief ビルド済みプログラムで順伝播・損失・逆伝播を1バッチ実行する。
     * @details project.directoryを作業ディレクトリーとし、古いresult.jsonを実行前に除く。
     * 子プロセスの出力は診断用として標準エラーへ送る。非0終了・起動失敗は例外とする。
     * このメソッドは終了状態だけを確認する。MNISTの数値結果はPCプログラム自身がresult.jsonへ保存する。
     * @param executable ビルドが成功した実行ファイルと、その生成物。
     */
    async run(executable: DeepLearningVmExecutable): Promise<void> {
        await rm(join(executable.project.directory, "result.json"), { force: true });
        console.error(`[実行] ${executable.project.wsl ? "WSLの" : ""}生成したPCプログラム`);
        if (executable.project.wsl) {
            const directory = await toWslPath(executable.project.directory);
            await runVmProcess("wsl.exe", ["--cd", directory, "--exec", posix.join(directory, basename(executable.path)),
                posix.join(directory, "program.bin")], executable.project.directory);
        }
        else {
            await runVmProcess(executable.path, [join(executable.project.directory, "program.bin")],
                executable.project.directory);
        }
        console.error("[終了] VMの実行が正常終了しました。");
    }
}

/**
 * @brief シェルを介さず、生成先を作業ディレクトリーとしてプロセスを起動する。
 * @param command 実行ファイル名またはパス。
 * @param args 引用符を追加せず、個別に渡す引数。
 * @param directory オブジェクトファイルと生成物を置く作業ディレクトリー。
 * @param environment この子プロセスだけに適用する環境。省略時は親を引き継ぐ。
 */
function runVmProcess(command: string, args: string[], directory: string,
    environment: NodeJS.ProcessEnv = process.env): Promise<void> {
    return new Promise((resolve_, reject) => {
        const child = spawn(command, args, {
            cwd: directory, env: environment, shell: false, windowsHide: true, stdio: ["ignore", "pipe", "inherit"]
        });
        child.stdout.pipe(process.stderr);
        child.once("error", error => {
            if ((error as NodeJS.ErrnoException).code === "ENOENT") {
                reject(new Error(`実行ファイルが見つかりません: ${command}。インストール先・PATH・--cxxの指定を確認してください。`));
                return;
            }
            reject(error);
        });
        child.once("close", (code, signal) => {
            if (code !== 0) {
                reject(new Error(`${command}が失敗しました: ${signal ?? code}`));
                return;
            }
            resolve_();
        });
    });
}
