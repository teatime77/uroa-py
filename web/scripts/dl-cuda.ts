/**
 * @file dl-cuda.ts
 * @brief CUDA用MNISTの生成・WSL内nvccビルド・実行を接続する。
 */
import type { CudaTensorArtifact } from "../diagram/ts/python/tensor/tensor-cuda";
import type { DeepLearningVmExecutable, DeepLearningVmProject } from "./dl-vm";
import type { MnistOptions } from "./mnist";
import { generateMnistMain, generateMnistProject, readMnistOptions } from "./mnist";
import { CudaKernelGenerator } from "../diagram/ts/python/tensor/tensor-cuda";
import { DeepLearningVmRunner } from "./dl-vm";
import { readMnistDataset } from "./mnist-data";
import { toWslPath } from "./dl-wsl";
import { execFile, spawn } from "node:child_process";
import { rm, writeFile } from "node:fs/promises";
import { join, posix } from "node:path";
import { promisify } from "node:util";

/**
 * @brief バージョンとドライバーの問合せをシェルなしで実行する。
 */
const execute = promisify(execFile);

/**
 * @brief CPUでのVM初期化とCUDAでの反復計算を一組にする保存済みプロジェクト。
 */
export interface DeepLearningCudaProject {
    /**
     * @brief 初期化専用のCPU生成結果とprogram.bin。wsl=trueとし、CUDA専用の保存先を使う。
     */
    readonly base: DeepLearningVmProject;
    /**
     * @brief base.program.cppと同じ生成元のCUDAソースと配列順。
     */
    readonly cuda: CudaTensorArtifact;
    /**
     * @brief 既存MNISTと共用する保存先・epoch・学習率・乱数種・使用件数。wslはtrueとする。
     */
    readonly options: MnistOptions;
}

/**
 * @brief 同じMNIST条件・配列配置から、CUDA用PCホストを呼ぶmain_cuda.cppを生成する。
 * @details データ保存先は既存のtoWslPathで変換して埋め込み、runMnistCudaProgramを呼ぶ。
 * CPUのmain.cppを保存したまま別の入口を生成する。結果の計算式や逆伝播は手書きしない。
 * @param project 初期化専用かつsampleWeights付きのMNIST生成結果と、同じ生成元のCUDAソース。
 * @param deviceIndex 非負のCUDAデバイス番号。既定は0。
 * @return MNISTの学習・テスト推論の条件と配置を接続するC++ソース。
 */
export async function generateMnistCudaMain(project: DeepLearningCudaProject, deviceIndex = 0): Promise<string> {
    if (!Number.isInteger(deviceIndex) || deviceIndex < 0 || project.cuda.cpu !== project.base.program.cpp
        || !project.base.wsl || !project.base.program.sampleWeights) {
        throw new Error("CUDA用MNISTには同じ生成の初期化専用コードと損失係数を指定してください。");
    }
    const options = { ...project.options, dataDirectory: await toWslPath(project.options.dataDirectory) };
    return generateMnistMain(project.base.program, options, { kernelSetName: project.cuda.kernelSetName, deviceIndex });
}

/**
 * @brief 現在のmnistコマンドと同じデータ・学習条件を使うCUDA用のCLI入口。
 * @details 既存の引数に加えて--nvcc executableと--device indexを読み、CUDA用の別保存先を使う。
 * 入力層を初期化専用・sampleWeights付きで生成し、CudaKernelGeneratorへ同じCPU生成物を渡す。
 * CPU用ソース・バイトコードに加えtensor_model_cuda.h/.cuとmain_cuda.cppを保存する。
 * --generate-onlyでは保存までで終了し、nvccとGPUの起動は行わない。
 * mnist-cudaコマンドから呼ぶ。現在のmnist --wslの動作は変更しない。
 * @param repositoryRoot uroa-pyのルートの絶対パス。
 * @param args CUDA用コマンド名を除いた引数。データ・出力先はWindows側のパス。
 */
export async function runMnistCudaCommand(repositoryRoot: string, args: string[]): Promise<void> {
    let nvcc = "/usr/local/cuda/bin/nvcc";
    let deviceIndex = 0;
    const common: string[] = [];
    for (let index = 0; index < args.length; ++index) {
        const name = args[index];
        if (name !== "--nvcc" && name !== "--device") {
            common.push(name);
            continue;
        }
        const value = args[++index];
        if (!value || value.startsWith("--")) {
            throw new Error(`${name}の値がありません。`);
        }
        if (name === "--nvcc") {
            nvcc = value;
        }
        else {
            deviceIndex = Number(value);
            if (!Number.isInteger(deviceIndex) || deviceIndex < 0 || deviceIndex > 0x7fffffff) {
                throw new Error("--deviceには非負のGPU番号を指定してください。");
            }
        }
    }
    if (!common.includes("--wsl")) {
        common.push("--wsl");
    }
    if (!common.includes("--out")) {
        common.push("--out", join(repositoryRoot, "web/tmp/dl/mnist-cuda"));
    }
    const options = readMnistOptions(repositoryRoot, common);
    await rm(join(options.outputDirectory, "result.json"), { force: true });
    await rm(join(options.outputDirectory, "program-cuda"), { force: true });
    const runner = new WslCudaRunner(repositoryRoot);
    if (!options.generateOnly) {
        await runner.checkEnvironment(nvcc);
    }
    const data = await readMnistDataset(options.dataDirectory, options.download);
    const trainingCount = options.trainingLimit || data.training.count;
    const testCount = options.testLimit || data.test.count;
    if (trainingCount > data.training.count || testCount > data.test.count) {
        throw new Error("指定したMNIST件数がデータの件数を超えています。");
    }
    console.error(`[分割] 学習 ${trainingCount}件 / テスト ${testCount}件（CUDA）`);
    for (const name of ["tensor_model_cuda.h", "tensor_model_cuda.cu", "main_cuda.cpp"]) {
        await rm(join(options.outputDirectory, name), { force: true });
    }
    const base = await generateMnistProject(repositoryRoot, options);
    const cuda = new CudaKernelGenerator().generate(base.program.cpp, base.program.analysis);
    const project: DeepLearningCudaProject = { base, cuda, options };
    await writeFile(join(base.directory, "tensor_model_cuda.h"), cuda.header, "utf8");
    await writeFile(join(base.directory, "tensor_model_cuda.cu"), cuda.source, "utf8");
    await writeFile(join(base.directory, "main_cuda.cpp"), await generateMnistCudaMain(project, deviceIndex), "utf8");
    console.error(`[保存] ${base.directory}（CUDA生成ソース）`);
    if (options.generateOnly) {
        return;
    }
    const executable = await runner.build(project, nvcc);
    await runner.run(executable);
    console.error(`[結果] ${join(base.directory, "result.json")}`);
}

/**
 * @brief PowerShellのNode.jsから既定のWSLのCUDA Toolkitでビルド・実行する。
 */
export class WslCudaRunner {
    /**
     * @brief 共有VM・PCホストのソースを探すuroa-pyの絶対パス。
     */
    readonly repositoryRoot: string;

    /**
     * @brief ビルド時のソース参照元を指定する。
     * @param repositoryRoot uroa-pyのルートの絶対パス。
     */
    constructor(repositoryRoot: string) {
        this.repositoryRoot = repositoryRoot;
    }

    /**
     * @brief WSL・nvccとNVIDIAドライバーの利用可否を調べ、必要な設定を診断する。
     * @details WSL 2とWSL内のCUDA Toolkitを前提とする。パッケージ導入やドライバー変更は行わない。
     * nvcc --versionとnvidia-smiの成功はGPU計算の成功を保証せず、デバイスの使用可否は実行時に確認する。
     * @param nvcc WSL内のCUDAコンパイラー。省略時は/usr/local/cuda/bin/nvcc。
     * @see https://docs.nvidia.com/cuda/wsl-user-guide/index.html
     */
    async checkEnvironment(nvcc = "/usr/local/cuda/bin/nvcc"): Promise<void> {
        if (process.platform !== "win32") {
            throw new Error("CUDA用CLIはWindows版Node.jsから起動してください。");
        }
        try {
            const kernel = await execute("wsl.exe", ["--exec", "uname", "-r"], { encoding: "utf8", windowsHide: true });
            if (!kernel.stdout.toLowerCase().includes("wsl2")) {
                throw new Error("CUDAにはWSL 2が必要です。");
            }
            await execute("wsl.exe", ["--exec", nvcc, "--version"], { windowsHide: true });
            await execute("wsl.exe", ["--exec", "/usr/lib/wsl/lib/nvidia-smi"], { windowsHide: true });
        }
        catch (error) {
            throw new Error("WSLのCUDA環境を確認できませんでした。CUDAの導入手順と--nvccの指定を確認してください。"
                + ` (${error instanceof Error ? error.message : String(error)})`);
        }
    }

    /**
     * @brief 生成した.cuとPC用CUDAホスト・CPU初期化用カーネル・共有VMをWSLでリンクする。
     * @details main_cuda.cppを入口に使い、CPU版のmain.cppはリンクしない。
     * 既存のtoWslPathでパスを変換し、引数を分離してwsl.exe --exec nvccへ渡す。
     * C++17・ホストとデバイスのデバッグ情報を使い、fast-mathは使わない。
     * -arch=nativeで実GPUを対象とする。CUDA 12系で利用する旧GPUの将来の非対応予告だけを
     * -Wno-deprecated-gpu-targetsで抑制し、コードの警告や非対応アーキテクチャのエラーは残す。
     * 成果物はprogram-cudaとし、失敗時は古い実行ファイルを残さない。ビルド後の実行は行わない。
     * @param project 同じ生成で保存済みのCPU・CUDAソースと初期化専用バイトコード。
     * @param nvcc WSL内のコンパイラー。省略時は/usr/local/cuda/bin/nvcc。
     * @return wsl=trueのプロジェクトとWindows側から参照するprogram-cudaのパス。
     */
    async build(project: DeepLearningCudaProject, nvcc = "/usr/local/cuda/bin/nvcc"): Promise<DeepLearningVmExecutable> {
        if (!project.base.wsl || project.cuda.cpu !== project.base.program.cpp) {
            throw new Error("同じ生成結果のWSL用CUDAプロジェクトを指定してください。");
        }
        const root = await toWslPath(this.repositoryRoot);
        const directory = await toWslPath(project.base.directory);
        const path = join(project.base.directory, "program-cuda");
        await rm(path, { force: true });
        const includes = [directory, ...["platforms/pc/include", "runtime/vm/include", "runtime/tensor/include",
            "runtime/protocol/include"].map(item => posix.join(root, item))];
        const sources = ["main_cuda.cpp", "tensor_model_vm.cpp", "tensor_model_cuda.cu"].map(item => posix.join(directory, item));
        sources.push(...["platforms/pc/src/tensor_cuda.cu", "platforms/pc/src/mnist_cuda.cu",
            "platforms/pc/src/mnist.cpp", "runtime/tensor/src/tensor_vm.cpp", "runtime/vm/src/bytecode_vm.cpp",
            "runtime/vm/src/bytecode_format.cpp", "runtime/vm/src/bytecode_validation.cpp",
            "runtime/vm/src/bytecode_heap.cpp", "runtime/vm/src/numpy_native.cpp", "runtime/vm/src/server_values.cpp",
            "runtime/protocol/src/uroa_wire.generated.cpp"].map(item => posix.join(root, item)));
        const args = ["--cd", directory, "--exec", nvcc, "-std=c++17", "-arch=native", "-ccbin", project.options.compiler,
            "-O0", "-g", "-G", "--fmad=false", "-Wno-deprecated-gpu-targets",
            ...includes.flatMap(include => ["-I", include]), ...sources, "-o", posix.join(directory, "program-cuda")];
        console.error(`[ビルド] WSL CUDA ${nvcc}`);
        try {
            await new Promise<void>((resolve_, reject) => {
                const child = spawn("wsl.exe", args, { cwd: project.base.directory, shell: false,
                    windowsHide: true, stdio: ["ignore", "pipe", "inherit"] });
                child.stdout.pipe(process.stderr);
                child.once("error", reject);
                child.once("close", (code, signal) => {
                    if (code !== 0) {
                        reject(new Error(`CUDAビルドが失敗しました: ${signal ?? code}`));
                        return;
                    }
                    resolve_();
                });
            });
        }
        catch (error) {
            await rm(path, { force: true });
            throw error;
        }
        return { project: project.base, path };
    }

    /**
     * @brief ビルド済みCUDAプログラムを既定のWSLで実行する。
     * @details 既存のDeepLearningVmRunner.runと同じ作業ディレクトリー・終了コードの契約を使う。
     * 学習・推論・結果保存はCUDA用のPCホストが担当し、進行・エラーは標準エラーへ送る。
     * @param executable buildが返したwsl=trueのCUDA実行ファイルと生成物。
     */
    async run(executable: DeepLearningVmExecutable): Promise<void> {
        if (!executable.project.wsl) {
            throw new Error("CUDA実行にはWSL用の実行ファイルを指定してください。");
        }
        await new DeepLearningVmRunner(this.repositoryRoot).run(executable);
    }
}
