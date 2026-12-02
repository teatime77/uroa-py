/**
 * @file tensor_cuda.cu
 * @brief VMへ対応付けたGPU配列と単一CUDAストリームの寿命・転送・起動を管理する。
 */
#include "tensor_cuda.h"
#include <cuda_runtime.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace uroa::pc {
    namespace {
        constexpr uint32_t ThreadsPerBlock = 256; ///< SGD更新のブロック内スレッド数。

        /**
         * @brief CUDA失敗を構築時の例外へ変換する。
         * @param error CUDA Runtimeの結果。
         */
        void requireCuda(cudaError_t error) {
            if (error != cudaSuccess) {
                throw std::runtime_error(cudaGetErrorString(error));
            }
        }

        /**
         * @brief GPU上のパラメーター1要素をSGDで更新する。
         * @param value 更新先のデバイス配列。
         * @param gradient 平均済み勾配のデバイス配列。
         * @param count 要素数。
         * @param rate 学習率。
         * @param numericError 非有限値を記録するGPU上の整数。
         */
        __global__ void updateParameter(float *value, const float *gradient, uint32_t count, float rate,
            int *numericError) {
            const uint32_t index = blockIdx.x * blockDim.x + threadIdx.x;
            if (index < count) {
                const float next = value[index] - rate * gradient[index];
                if (!isfinite(gradient[index]) || !isfinite(next)) {
                    atomicExch(numericError, 1);
                }
                else {
                    value[index] = next;
                }
            }
        }
    }

    /**
     * @brief CUDA Runtimeで利用可能なデバイスの基本情報を取得する。
     * @param devices 成功時に置き換える一覧。
     * @return 取得時のCUDAエラー。
     */
    cudaError_t queryCudaDevices(std::vector<CudaDeviceInfo> &devices) {
        int count = 0;
        cudaError_t error = cudaGetDeviceCount(&count);
        if (error == cudaErrorNoDevice) {
            devices.clear();
            return cudaSuccess;
        }
        if (error != cudaSuccess) {
            return error;
        }
        std::vector<CudaDeviceInfo> result;
        for (int index = 0; index < count; ++index) {
            cudaDeviceProp properties{};
            error = cudaGetDeviceProperties(&properties, index);
            if (error != cudaSuccess) {
                return error;
            }
            result.push_back({index, properties.name, properties.major, properties.minor, properties.totalGlobalMem});
        }
        devices = std::move(result);
        return cudaSuccess;
    }

    /**
     * @brief 初期化済みVMの配置と生成表を検査し、GPU領域を一度だけ確保する。
     * @param vm モデルの大域参照を保持するHalted状態のVM。
     * @param kernels 同じ生成元のCPU・GPU登録集合。
     * @param modelGlobalSlot モデルの大域位置。
     * @param modelClassId モデル本体の型ID。
     * @param modelFieldCount 本体フィールド数。
     * @param deviceIndex 使用するCUDAデバイス番号。
     */
    CudaTensorRuntime::CudaTensorRuntime(BytecodeVM &vm, const CudaTensorKernelSet &kernels,
        uint32_t modelGlobalSlot, uint16_t modelClassId, uint32_t modelFieldCount, int deviceIndex)
        : vm(vm), kernels(kernels), deviceIndex(deviceIndex), stream(nullptr), fields_(nullptr),
          numericError_(nullptr) {
        if (vm.state != BytecodeVM::State::Halted || modelGlobalSlot >= vm.globalCount || !kernels.cpuKernels ||
            !kernels.arrays || kernels.arrayCount == 0 || !kernels.kernels || kernels.count == 0 ||
            (kernels.parameterCount && !kernels.parameters) ||
            !vm.heapFields(vm.globals[modelGlobalSlot], modelClassId, modelFieldCount, fields_)) {
            throw std::invalid_argument("Invalid CUDA model layout");
        }
        uint16_t previous = 0;
        size_t maximumArguments = 0;
        for (uint16_t index = 0; index < kernels.count; ++index) {
            const auto &kernel = kernels.kernels[index];
            if (kernel.id <= previous || !kernel.launch || !kernel.arguments || kernel.count == 0) {
                throw std::invalid_argument("Invalid CUDA kernel table");
            }
            previous = kernel.id;
            maximumArguments = std::max(maximumArguments, size_t(kernel.count));
            for (uint16_t argument = 0; argument < kernel.count; ++argument) {
                const auto &binding = kernel.arguments[argument];
                if (binding.arrayId >= kernels.arrayCount ||
                    (binding.access != tensor::VmTensorAccess::Input &&
                        binding.access != tensor::VmTensorAccess::Output)) {
                    throw std::invalid_argument("Invalid CUDA kernel argument");
                }
                for (uint16_t other = 0; other < argument; ++other) {
                    const auto &left = kernel.arguments[other];
                    if (left.arrayId == binding.arrayId && (left.access == tensor::VmTensorAccess::Output ||
                        binding.access == tensor::VmTensorAccess::Output)) {
                        throw std::invalid_argument("Aliased CUDA output argument");
                    }
                }
            }
        }
        for (uint32_t id = 0; id < kernels.arrayCount; ++id) {
            const auto &binding = kernels.arrays[id];
            const BytecodeVM::Array *array = nullptr;
            if (binding.fieldIndex >= modelFieldCount || binding.elements == 0 ||
                binding.elements > INT32_MAX || !vm.arrayData(fields_[binding.fieldIndex], array) ||
                array->dtype != BytecodeVM::Array::Float32 || array->rank != 1 || array->elements != binding.elements) {
                throw std::invalid_argument("Invalid CUDA tensor field");
            }
            for (uint32_t other = 0; other < id; ++other) {
                if (fields_[kernels.arrays[other].fieldIndex].reference == fields_[binding.fieldIndex].reference) {
                    throw std::invalid_argument("Aliased CUDA tensor storage");
                }
            }
        }
        for (uint16_t index = 0; index < kernels.parameterCount; ++index) {
            const auto &parameter = kernels.parameters[index];
            if (parameter.valueId >= kernels.arrayCount || parameter.gradientId >= kernels.arrayCount ||
                parameter.valueId == parameter.gradientId ||
                kernels.arrays[parameter.valueId].elements != kernels.arrays[parameter.gradientId].elements) {
                throw std::invalid_argument("Invalid CUDA SGD pair");
            }
        }
        buffers_.resize(kernels.arrayCount, {nullptr, 0});
        arguments_.resize(maximumArguments);
        try {
            requireCuda(cudaSetDevice(deviceIndex));
            requireCuda(cudaStreamCreateWithFlags(&stream, cudaStreamNonBlocking));
            requireCuda(cudaMalloc(reinterpret_cast<void **>(&numericError_), sizeof(int)));
            requireCuda(cudaMemsetAsync(numericError_, 0, sizeof(int), stream));
            for (uint32_t id = 0; id < kernels.arrayCount; ++id) {
                buffers_[id].elements = kernels.arrays[id].elements;
                requireCuda(cudaMalloc(reinterpret_cast<void **>(&buffers_[id].data),
                    size_t(buffers_[id].elements) * sizeof(float)));
            }
        }
        catch (...) {
            release();
            throw;
        }
    }

    /**
     * @brief 残るGPU処理の完了後にすべてのGPU領域を解放する。
     */
    CudaTensorRuntime::~CudaTensorRuntime() noexcept {
        release();
    }

    /**
     * @brief 構築失敗と通常破棄で共用する、例外を送出しない解放処理。
     */
    void CudaTensorRuntime::release() noexcept {
        if (cudaSetDevice(deviceIndex) != cudaSuccess) {
            return;
        }
        if (stream) {
            cudaStreamSynchronize(stream);
        }
        for (auto &buffer : buffers_) {
            if (buffer.data) {
                cudaFree(buffer.data);
                buffer.data = nullptr;
            }
        }
        if (numericError_) {
            cudaFree(numericError_);
            numericError_ = nullptr;
        }
        if (stream) {
            cudaStreamDestroy(stream);
            stream = nullptr;
        }
    }

    /**
     * @brief 指定したVM配列をGPUへコピーし、ホスト領域の借用を終了してから戻る。
     * @param arrayId GPU配列番号。
     * @return 同期・転送の成否。
     */
    cudaError_t CudaTensorRuntime::upload(uint32_t arrayId) {
        if (arrayId >= buffers_.size()) {
            return cudaErrorInvalidValue;
        }
        const BytecodeVM::Array *array = nullptr;
        if (!vm.arrayData(fields_[kernels.arrays[arrayId].fieldIndex], array)) {
            return cudaErrorInvalidValue;
        }
        const cudaError_t error = synchronize();
        if (error != cudaSuccess) {
            return error;
        }
        return cudaMemcpy(buffers_[arrayId].data, array + 1, size_t(array->elements) * sizeof(float),
            cudaMemcpyHostToDevice);
    }

    /**
     * @brief 指定したGPU配列をVMへコピーし、CPUから利用可能にする。
     * @param arrayId GPU配列番号。
     * @return 同期・転送の成否。
     */
    cudaError_t CudaTensorRuntime::download(uint32_t arrayId) {
        if (arrayId >= buffers_.size()) {
            return cudaErrorInvalidValue;
        }
        const BytecodeVM::Array *array = nullptr;
        if (!vm.arrayData(fields_[kernels.arrays[arrayId].fieldIndex], array)) {
            return cudaErrorInvalidValue;
        }
        const cudaError_t error = synchronize();
        if (error != cudaSuccess) {
            return error;
        }
        return cudaMemcpy(const_cast<BytecodeVM::Array *>(array) + 1, buffers_[arrayId].data,
            size_t(array->elements) * sizeof(float), cudaMemcpyDeviceToHost);
    }

    /**
     * @brief 生成した数式関数を単一ストリームへ投入する。
     * @param id 登録済みカーネルID。
     * @return 投入時のCUDAエラー。
     */
    cudaError_t CudaTensorRuntime::launch(uint16_t id) {
        const cudaError_t error = cudaSetDevice(deviceIndex);
        if (error != cudaSuccess) {
            return error;
        }
        for (uint16_t index = 0; index < kernels.count; ++index) {
            const auto &kernel = kernels.kernels[index];
            if (kernel.id == id) {
                for (uint16_t argument = 0; argument < kernel.count; ++argument) {
                    arguments_[argument] = buffers_[kernel.arguments[argument].arrayId];
                }
                return kernel.launch(arguments_.data(), kernel.count, stream);
            }
        }
        return cudaErrorInvalidValue;
    }

    /**
     * @brief GPU上に保持した全共有パラメーターをSGDで更新する。
     * @param learningRate 正の有限な学習率。
     * @return 投入時のCUDAエラー。
     */
    cudaError_t CudaTensorRuntime::updateSgd(float learningRate) {
        if (!std::isfinite(learningRate) || learningRate <= 0.0f) {
            return cudaErrorInvalidValue;
        }
        cudaError_t error = cudaSetDevice(deviceIndex);
        if (error != cudaSuccess) {
            return error;
        }
        for (uint16_t index = 0; index < kernels.parameterCount; ++index) {
            const auto &parameter = kernels.parameters[index];
            const auto &value = buffers_[parameter.valueId];
            updateParameter<<<(value.elements + ThreadsPerBlock - 1) / ThreadsPerBlock, ThreadsPerBlock, 0, stream>>>(
                value.data, buffers_[parameter.gradientId].data, value.elements, learningRate, numericError_);
            error = cudaGetLastError();
            if (error != cudaSuccess) {
                return error;
            }
        }
        return cudaSuccess;
    }

    /**
     * @brief このデバイスのストリームだけの完了を待つ。
     * @return 非同期実行の成否。
     */
    cudaError_t CudaTensorRuntime::synchronize() {
        cudaError_t error = cudaSetDevice(deviceIndex);
        if (error != cudaSuccess) {
            return error;
        }
        error = cudaStreamSynchronize(stream);
        if (error != cudaSuccess) {
            return error;
        }
        int numericError = 0;
        error = cudaMemcpy(&numericError, numericError_, sizeof(int), cudaMemcpyDeviceToHost);
        if (error != cudaSuccess) {
            return error;
        }
        return numericError ? cudaErrorInvalidValue : cudaSuccess;
    }
}
