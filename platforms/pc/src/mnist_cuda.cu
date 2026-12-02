/**
 * @file mnist_cuda.cu
 * @brief MNISTの共通ループへGPU上のバッチ計算を接続する。
 */
#include "mnist_cuda.h"
#include "mnist_compute.h"
#include <iostream>
#include <filesystem>
#include <memory>
#include <stdexcept>

namespace uroa::pc {
    namespace {
        /**
         * @brief CUDA失敗を共通学習ループへ伝える。
         * @param error CUDA Runtimeの結果。
         */
        void requireCuda(cudaError_t error) {
            if (error != cudaSuccess) {
                throw std::runtime_error(cudaGetErrorString(error));
            }
        }

        /**
         * @brief 入力だけを転送し、重み・中間値・勾配をGPUに保持してバッチを計算する。
         */
        class CudaMnistCompute final : public MnistBatchCompute {
            public:
            /**
             * @brief GPU領域を確保し、共通ループが初期化した重み・バイアスを一度だけ転送する。
             * @param vm 初期化終了後のVM。
             * @param kernels 同じ生成結果のCUDA集合。
             * @param layout モデル配置。
             * @param deviceIndex 使用するGPU番号。
             */
            CudaMnistCompute(BytecodeVM &vm, const CudaTensorKernelSet &kernels, const MnistModelLayout &layout,
                int deviceIndex)
                : runtime_(vm, kernels, layout.modelGlobalSlot, layout.modelClassId,
                      layout.modelFieldCount, deviceIndex),
                  forward_(layout.forward.id), lossCall_(layout.lossCall.id), backward_(layout.backward.id) {
                input_ = arrayId(layout.input.fieldIndex);
                target_ = arrayId(layout.target.fieldIndex);
                weights_ = arrayId(layout.sampleWeights.fieldIndex);
                output_ = arrayId(layout.output.fieldIndex);
                lossId_ = arrayId(layout.loss.fieldIndex);
                const BytecodeVM::Value *fields = nullptr;
                if (!vm.heapFields(vm.globals[layout.modelGlobalSlot], layout.modelClassId,
                    layout.modelFieldCount, fields)) {
                    throw std::runtime_error("CUDA MNIST model layout mismatch");
                }
                const BytecodeVM::Array *array = nullptr;
                if (!vm.arrayData(fields[layout.loss.fieldIndex], array) || array->elements != 1) {
                    throw std::runtime_error("CUDA MNIST loss must be scalar");
                }
                loss_ = reinterpret_cast<const float *>(array + 1);
                for (uint16_t index = 0; index < kernels.parameterCount; ++index) {
                    requireCuda(runtime_.upload(kernels.parameters[index].valueId));
                }
            }

            /**
             * @brief GPUで学習し、更新前の平均損失だけをCPUへ戻す。
             * @param learningRate 学習率。
             * @return バッチ平均損失。
             */
            float trainBatch(float learningRate) override {
                requireCuda(runtime_.upload(input_));
                requireCuda(runtime_.upload(target_));
                requireCuda(runtime_.upload(weights_));
                requireCuda(runtime_.launch(forward_));
                requireCuda(runtime_.launch(lossCall_));
                requireCuda(runtime_.launch(backward_));
                requireCuda(runtime_.updateSgd(learningRate));
                const cudaError_t completed = runtime_.download(lossId_);
                if (completed == cudaErrorInvalidValue) {
                    throw std::runtime_error("CUDA SGD produced a non-finite gradient or parameter");
                }
                requireCuda(completed);
                return loss_[0];
            }

            /**
             * @brief 重みを更新せず、GPUの順伝播と予測値の取得だけを行う。
             */
            void predictBatch() override {
                requireCuda(runtime_.upload(input_));
                requireCuda(runtime_.launch(forward_));
                requireCuda(runtime_.download(output_));
            }

            private:
            CudaTensorRuntime runtime_; ///< VMより先に解放するGPU領域。
            uint32_t input_; ///< 入力画像のGPU配列番号。
            uint32_t target_; ///< 教師値のGPU配列番号。
            uint32_t weights_; ///< 損失係数のGPU配列番号。
            uint32_t output_; ///< 推論出力のGPU配列番号。
            uint32_t lossId_; ///< 平均損失のGPU配列番号。
            const float *loss_; ///< HaltedのVMが所有する長さ1の損失。GPU接続の破棄まで有効。
            uint16_t forward_; ///< 順伝播ID。
            uint16_t lossCall_; ///< 損失ID。
            uint16_t backward_; ///< 逆伝播ID。

            /**
             * @brief VMフィールド番号を同じ集合のGPU配列番号へ変換する。
             * @param fieldIndex モデル内のフィールド番号。
             * @return 対応するGPU配列番号。
             */
            uint32_t arrayId(uint32_t fieldIndex) const {
                for (uint32_t id = 0; id < runtime_.kernels.arrayCount; ++id) {
                    if (runtime_.kernels.arrays[id].fieldIndex == fieldIndex) {
                        return id;
                    }
                }
                throw std::runtime_error("CUDA MNIST tensor binding is missing");
            }
        };
    }

    /**
     * @brief 既存のMNIST条件を使ってCUDA学習・推論を実行する。
     * @param api 初期化コードに一致するAPI。
     * @param kernels 同じ生成元のCPU・CUDA集合。
     * @param layout 配列配置。
     * @param options データと学習条件。
     * @param deviceIndex CUDAデバイス番号。
     * @return 正常終了は0、CUDA環境・学習・保存の失敗は1。
     */
    int runMnistCudaProgram(const BytecodeVM::NativeApi &api, const CudaTensorKernelSet &kernels,
        const MnistModelLayout &layout, const MnistTrainingOptions &options, int deviceIndex) {
        try {
            std::filesystem::remove("result.json");
            std::vector<CudaDeviceInfo> devices;
            requireCuda(queryCudaDevices(devices));
            if (!kernels.cpuKernels || deviceIndex < 0 || size_t(deviceIndex) >= devices.size()) {
                throw std::runtime_error("The requested CUDA device is not available");
            }
            std::cerr << "CUDA device " << deviceIndex << ": " << devices[deviceIndex].name << '\n';
            return runMnistTraining(api, *kernels.cpuKernels, layout, options,
                [&kernels, deviceIndex](BytecodeVM &vm, const MnistModelLayout &model)
                    -> std::unique_ptr<MnistBatchCompute> {
                    return std::make_unique<CudaMnistCompute>(vm, kernels, model, deviceIndex);
                });
        }
        catch (const std::exception &error) {
            std::cerr << "CUDA MNIST error: " << error.what() << '\n';
            return 1;
        }
    }
}
