/**
 * @file dl-cuda.d.ts
 * @brief CUDA用MNISTの生成・WSL内nvccビルド・実行を接続するAPIの宣言。
 */
import type { CudaTensorArtifact } from "../diagram/ts/python/tensor/tensor-cuda";
import type { DeepLearningVmExecutable, DeepLearningVmProject } from "./dl-vm";
import type { MnistOptions } from "./mnist";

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
export declare function generateMnistCudaMain(project: DeepLearningCudaProject, deviceIndex?: number): Promise<string>;

/**
 * @brief 現在のmnistコマンドと同じデータ・学習条件を使うCUDA用のCLI入口。
 * @details 既存の引数に加えて--nvcc executableと--device indexを読み、CUDA用の別保存先を使う。
 * 入力層を初期化専用・sampleWeights付きで生成し、CudaKernelGeneratorへ同じCPU生成物を渡す。
 * CPU用ソース・バイトコードに加えtensor_model_cuda.h/.cuとmain_cuda.cppを保存する。
 * --generate-onlyでは保存までで終了し、nvccとGPUの起動は行わない。
 * CLIへの組込みは実装時に行う。現在のmnist --wslの動作は変更しない。
 * @param repositoryRoot uroa-pyのルートの絶対パス。
 * @param args CUDA用コマンド名を除いた引数。データ・出力先はWindows側のパス。
 */
export declare function runMnistCudaCommand(repositoryRoot: string, args: string[]): Promise<void>;

/**
 * @brief PowerShellのNode.jsから既定のWSLのCUDA Toolkitでビルド・実行する。
 */
export declare class WslCudaRunner {
    /**
     * @brief 共有VM・PCホストのソースを探すuroa-pyの絶対パス。
     */
    readonly repositoryRoot: string;

    /**
     * @brief ビルド時のソース参照元を指定する。
     * @param repositoryRoot uroa-pyのルートの絶対パス。
     */
    constructor(repositoryRoot: string);

    /**
     * @brief WSL・nvccとNVIDIAドライバーの利用可否を調べ、必要な設定を診断する。
     * @details WSL 2とWSL内のCUDA Toolkitを前提とする。パッケージ導入やドライバー変更は行わない。
     * nvcc --versionとnvidia-smiの成功はGPU計算の成功を保証せず、デバイスの使用可否は実行時に確認する。
     * @param nvcc WSL内のCUDAコンパイラー。省略時はnvcc。
     * @see https://docs.nvidia.com/cuda/wsl-user-guide/index.html
     */
    checkEnvironment(nvcc?: string): Promise<void>;

    /**
     * @brief 生成した.cuとPC用CUDAホスト・CPU初期化用カーネル・共有VMをWSLでリンクする。
     * @details main_cuda.cppを入口に使い、CPU版のmain.cppはリンクしない。
     * 既存のtoWslPathでパスを変換し、引数を分離してwsl.exe --exec nvccへ渡す。
     * C++17・ホストとデバイスのデバッグ情報を使い、fast-mathは使わない。
     * 成果物はprogram-cudaとし、失敗時は古い実行ファイルを残さない。ビルド後の実行は行わない。
     * @param project 同じ生成で保存済みのCPU・CUDAソースと初期化専用バイトコード。
     * @param nvcc WSL内のコンパイラー。省略時はnvcc。
     * @return wsl=trueのプロジェクトとWindows側から参照するprogram-cudaのパス。
     */
    build(project: DeepLearningCudaProject, nvcc?: string): Promise<DeepLearningVmExecutable>;

    /**
     * @brief ビルド済みCUDAプログラムを既定のWSLで実行する。
     * @details 既存のDeepLearningVmRunner.runと同じ作業ディレクトリー・終了コードの契約を使う。
     * 学習・推論・結果保存はCUDA用のPCホストが担当し、進行・エラーは標準エラーへ送る。
     * @param executable buildが返したwsl=trueのCUDA実行ファイルと生成物。
     */
    run(executable: DeepLearningVmExecutable): Promise<void>;
}
