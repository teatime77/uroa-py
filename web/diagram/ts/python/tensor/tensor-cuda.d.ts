/**
 * @file tensor-cuda.d.ts
 * @brief 同じ簡約済み数式と配列配置からCUDAカーネルを生成するAPIの宣言。
 */
import type { TensorVmAnalysis, TensorVmArray, TensorVmCppArtifact } from "./tensor-vm";

/**
 * @brief GPU配列番号と、同じ生成結果のVM配列の対応。
 */
export interface CudaTensorArray {
    /**
     * @brief arrays内の0始まりの連続番号。C++のCudaTensorArgument.arrayIdと対応する。
     */
    readonly id: number;
    /**
     * @brief 元の論理形状・float32要素数・VMフィールド名。
     */
    readonly array: TensorVmArray;
    /**
     * @brief 同じPython型解析で解決した、モデル本体のValueフィールド番号。
     */
    readonly fieldIndex: number;
}

/**
 * @brief CPUの比較用カーネルと、同じ数式・配列・ID順から生成するCUDAソース。
 * @details platforms/pc/include/tensor_cuda.hのCudaTensorKernelSetへ変換する。
 * CPUの集合とバイトコードの既存ハッシュは変更しない。CUDA用の別バイトコード形式も作らない。
 * VMの初期化はcpuの集合で既存のstartTensorを使い、Halted後の計算はCudaTensorRuntimeが担当する。
 * これらを一組で所有し、別の生成結果の配列・登録表・バイトコードを混ぜない。
 */
export interface CudaTensorArtifact {
    /**
     * @brief 生成元。CPUの比較・VM配列の初期化にそのまま使う。
     */
    readonly cpu: TensorVmCppArtifact;
    /**
     * @brief VMフィールドへ結び付けるGPU配列の順序。全カーネル・SGDが共用する。
     */
    readonly arrays: readonly CudaTensorArray[];
    /**
     * @brief 生成するCudaTensorKernelSetの完全修飾C++名。
     */
    readonly kernelSetName: string;
    /**
     * @brief tensor_model_cuda.hとして保存する登録集合の宣言。
     */
    readonly header: string;
    /**
     * @brief tensor_model_cuda.cuとして保存するGPU計算本体・起動関数・登録表。
     */
    readonly source: string;
}

/**
 * @brief 既存のバッチ化・微分・簡約済みIRを、float32のCUDAソースへ変換する。
 */
export declare class CudaKernelGenerator {
    /**
     * @brief 順伝播・損失・逆伝播を、同じID・引数順のCUDA呼出しへ変換する。
     * @details 各TensorEquationの出力要素をGPUスレッドへ割り当て、添字を行優先へ平坦化する。
     * 式は依存順に別カーネルとして同じストリームへ投入する。総和は各出力スレッド内で直列に計算し、
     * 共有重みの勾配も出力ごとの総和として生成する。浮動小数点atomicAddによる集約は行わない。
     * selectの未選択側を評価せず、sigmoidの正負分岐とexp・tanh・reluの意味をCPU版と合わせる。
     * 起動関数はデバイスポインターだけをGPUへ渡し、ホスト側の配列記述子を保持させない。
     * 配列表・共有パラメーターと勾配の対・CPU初期化用集合への参照も同じIRから生成する。
     * 融合・並列総和・cuBLAS・NVRTCは初期対象に含めず、nvccによる事前コンパイルを使う。
     * @param cpu 同じTensorVmLayerから生成済みのCPU比較用ソースと集合情報。
     * @param analysis 同じ層の初期化専用Pythonの解析結果。診断がなく、analysis.layerがcpu.layerと同一であること。
     * @return 同じ生成元を保持するCUDAソースとGPU配列の対応。保存・ビルド・実行は行わない。
     */
    generate(cpu: TensorVmCppArtifact, analysis: TensorVmAnalysis): CudaTensorArtifact;
}
