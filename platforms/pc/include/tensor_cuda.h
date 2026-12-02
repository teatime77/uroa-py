/**
 * @file tensor_cuda.h
 * @brief WSLのCUDAストリーム・GPU配列・生成カーネルをVM所有の配列へ接続する宣言。
 */
#pragma once

#include "tensor_vm.h"
#include <cuda_runtime_api.h>
#include <string>
#include <vector>

namespace uroa::pc {
    /**
     * @brief CUDA Runtimeから取得するGPUの基本情報。
     */
    struct CudaDeviceInfo {
        int index; ///< CUDA Runtimeのデバイス番号。
        std::string name; ///< デバイス名。
        int major; ///< Compute Capabilityのメジャー番号。
        int minor; ///< Compute Capabilityのマイナー番号。
        size_t totalBytes; ///< デバイスのグローバルメモリー容量。空き容量ではない。
    };

    /**
     * @brief 使用可能なCUDAデバイスの基本情報を取得する。
     * @param devices 成功時に置き換えるデバイス一覧。GPUが0台なら空にする。
     * @return 成功時cudaSuccess。ドライバー・CUDA Runtimeの失敗はそのエラー。
     */
    cudaError_t queryCudaDevices(std::vector<CudaDeviceInfo> &devices);

    /**
     * @brief GPU配列を結び付ける、初期化済みモデルのVMフィールド。
     */
    struct CudaTensorArray {
        uint32_t fieldIndex; ///< モデル本体内のValueスロット番号。
        uint32_t elements; ///< 固定のfloat32要素数。1以上。スカラーも1。
    };

    /**
     * @brief 生成したCUDA起動関数へ一時的に貸し出すGPU配列。
     */
    struct CudaTensorBuffer {
        float *data; ///< デバイス上のポインター。CPUから直接参照しない。
        uint32_t elements; ///< 要素数。所有権はCudaTensorRuntimeにある。
    };

    /**
     * @brief 起動関数の配列引数と入出力区分。
     */
    struct CudaTensorArgument {
        uint32_t arrayId; ///< CudaTensorKernelSet.arraysの0始まりの番号。
        tensor::VmTensorAccess access; ///< Inputは読取り専用、Outputは全要素を上書きする。
    };

    /**
     * @brief 同じストリームへ、1個の数式関数に属するGPUカーネルを依存順に投入する。
     * @param buffers 登録済みの引数順に並べたGPU配列の借用記述子。
     * @param count buffersの件数。VM側のlaunchにあったn=1は含めない。
     * @param stream このモデルが所有するCUDAストリーム。
     * @return 投入時のCUDAエラー。非同期実行中のエラーはsynchronizeで確認する。
     */
    using CudaTensorLaunch = cudaError_t (*)(const CudaTensorBuffer *buffers, uint16_t count, cudaStream_t stream);

    /**
     * @brief 既存CPU版と同じIDを持つ、生成CUDA起動関数の登録。
     */
    struct CudaTensorKernel {
        uint16_t id; ///< 同じ生成元の順伝播・損失・逆伝播の非0のID。
        const CudaTensorArgument *arguments; ///< count個の不変の配列引数。
        uint16_t count; ///< 配列引数数。
        CudaTensorLaunch launch; ///< デバイスポインターからGPUを起動する生成関数。
    };

    /**
     * @brief GPU上でSGD更新する共有パラメーターと自動生成した勾配。
     */
    struct CudaTensorParameter {
        uint32_t valueId; ///< 更新するGPU配列番号。
        uint32_t gradientId; ///< 同じ形状の勾配のGPU配列番号。
    };

    /**
     * @brief CPUでのVM初期化とCUDA計算を、一組の生成結果へ結び付ける不変の表。
     * @details tensor-cuda.tsのCudaTensorArtifactが生成する。CPUの既存登録表はVM初期化と
     * 比較用に残す。CUDA用の別ハッシュ・別バイトコード形式は追加しない。
     */
    struct CudaTensorKernelSet {
        const tensor::VmTensorKernelSet *cpuKernels; ///< 同じ生成元のCPU集合。初期化時のstartTensorに使う。
        const CudaTensorArray *arrays; ///< arrayCount個のVMフィールドとGPU配列の対応。
        uint32_t arrayCount; ///< GPU配列数。
        const CudaTensorKernel *kernels; ///< count個のID昇順・重複なしの登録表。
        uint16_t count; ///< 順伝播・損失・逆伝播の数。
        const CudaTensorParameter *parameters; ///< parameterCount個の共有パラメーターと勾配の対。
        uint16_t parameterCount; ///< GPU上でSGD更新する共有パラメーター数。
    };

    /**
     * @brief 初期化済みVMへGPU配列を対応付け、単一ストリームで計算と転送を行う。
     * @details VMはモデルを大域値に保持したHaltedの状態とし、このオブジェクトの破棄まで
     * 再開・GC・stop・配列参照の差替えを行わない。VMと登録集合はこのオブジェクトより長く保持する。
     * GPU配列・ストリームはこのクラスだけが所有する。重み・保存値・勾配はGPUに保持する。
     * CPU側を変更した配列はupload、CPUで参照する結果はdownloadを明示する。
     * 自動のdirty状態管理や呼出しごとの全配列転送は行わない。ホストの数値ポインターは保存しない。
     */
    class CudaTensorRuntime {
        public:
        /**
         * @brief VMの固定配列を検査し、GPU配列・ストリーム・最大引数数の記述領域を一度だけ確保する。
         * @param vm モデルが大域値に根を持つ、初期化終了後のVM。
         * @param kernels 同じ生成のCPU集合・CUDA集合・配列対応。
         * @param modelGlobalSlot モデル参照を持つ大域スロット。
         * @param modelClassId モデル本体の型ID。
         * @param modelFieldCount モデル本体のValue数。
         * @param deviceIndex CUDAデバイス番号。既定は0。
         * @details 配列はVMのfloat32・rank=1・固定長と照合する。ID・引数・更新対もここで検査する。
         * 不正な配置はstd::invalid_argument、ホスト領域の確保失敗はstd::bad_alloc、CUDA失敗はstd::runtime_errorとし、
         * 構築途中のGPU領域も解放する。GPUの内容はまだ初期化せず、必要な入力をuploadしてから計算する。
         */
        CudaTensorRuntime(BytecodeVM &vm, const CudaTensorKernelSet &kernels, uint32_t modelGlobalSlot,
            uint16_t modelClassId, uint32_t modelFieldCount, int deviceIndex = 0);

        /**
         * @brief 残るGPU処理の終了を待ち、GPU配列とストリームを解放する。例外は送出しない。
         */
        ~CudaTensorRuntime() noexcept;

        /**
         * @brief GPU領域の二重解放を防ぐためコピーを禁止する。
         * @param other コピー元。
         */
        CudaTensorRuntime(const CudaTensorRuntime &other) = delete;

        /**
         * @brief 所有するGPU領域のコピー代入を禁止する。
         * @param other コピー元。
         * @return 代入先。コピー代入は禁止。
         */
        CudaTensorRuntime &operator=(const CudaTensorRuntime &other) = delete;

        BytecodeVM &vm; ///< 借用するVM。外部は参照先や状態を変更しない。
        const CudaTensorKernelSet &kernels; ///< 借用する不変の生成集合。
        int deviceIndex; ///< 所有するCUDAデバイス番号。外部から変更しない。
        cudaStream_t stream; ///< 所有する単一ストリーム。外部から解放・差替えを行わない。

        /**
         * @brief 指定したVM配列の現在値をGPUへ転送し、その転送完了まで待つ。
         * @param arrayId 登録配列の0始まりの番号。
         * @return 転送・先行GPU処理の成否。不正な配列番号はcudaErrorInvalidValue。
         * @details 同じストリームの先行処理と順序付ける。戻った後はVMの数値領域を保持しない。
         * 重み・バイアスは初期化時、画像・教師値・損失係数はバッチごとに転送する。
         */
        cudaError_t upload(uint32_t arrayId);

        /**
         * @brief GPU配列を対応するVM配列へ戻し、CPUから参照できるまで待つ。
         * @param arrayId 取得する登録配列番号。
         * @return 同期・転送の成否。不正な配列番号はcudaErrorInvalidValue。
         * @details 損失・推論出力・比較する勾配など、必要な配列だけを取得する。
         */
        cudaError_t download(uint32_t arrayId);

        /**
         * @brief 登録IDのGPU計算をストリームへ投入する。ホストとの自動転送は行わない。
         * @param id 同じ生成集合の非0のカーネルID。
         * @return 投入時の成否。未登録IDはcudaErrorInvalidValue。実行中のエラーは同期時に確認する。
         */
        cudaError_t launch(uint16_t id);

        /**
         * @brief 登録された共有パラメーターをGPU上でvalue -= learningRate * gradientにより更新する。
         * @param learningRate 正の有限なfloat32学習率。損失で平均済みの勾配へそのまま掛ける。
         * @return 投入時の成否。不正な学習率はcudaErrorInvalidValue。
         * @details 同じストリームの逆伝播の後に投入し、CPUへ重み・勾配を戻さず更新する。
         */
        cudaError_t updateSgd(float learningRate);

        /**
         * @brief このモデルのストリームの完了を待ち、非同期実行中のCUDAエラーを確認する。
         * @return 同期の成否。SGDで非有限の勾配・更新値を検出した場合はcudaErrorInvalidValue。
         * @details 数値失敗を検出したモデルは再利用せず破棄する。
         */
        cudaError_t synchronize();

        private:
        /**
         * @brief 構築失敗時と破棄時に、確保済みのGPU領域・ストリームを解放する。例外は送出しない。
         */
        void release() noexcept;

        const BytecodeVM::Value *fields_; ///< 大域モデルに根を持つフィールド列。VMを再開・解放しない間だけ借用。
        std::vector<CudaTensorBuffer> buffers_; ///< GPU配列番号順の所有領域。破棄時にcudaFreeする。
        std::vector<CudaTensorBuffer> arguments_; ///< 最大引数数の起動用記述領域。起動中の再確保はしない。
        int *numericError_; ///< SGDの非有限値を記録するGPU上の整数。構築時0、数値失敗後は1を維持する。
    };
}
