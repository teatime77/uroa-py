/**
 * @file tensor_vm.cpp
 * @brief VM所有のfloat32配列を生成CPUカーネルへ同期的に貸し出す。
 */
#include "tensor_vm.h"
#include <algorithm>
#include <climits>
#include <stdexcept>

namespace uroa::tensor {
    namespace {
        /**
         * @brief IDの昇順に登録したカーネルを検索する。
         * @param set 検査済みの登録集合。
         * @param id 検索する非0 ID。
         * @return 登録済みの要素、未登録ならnull。
         */
        const VmTensorKernel *findKernel(const VmTensorKernelSet &set, uint16_t id) {
            size_t first = 0;
            size_t last = set.count;
            while (first < last) {
                const size_t middle = first + (last - first) / 2;
                if (set.kernels[middle].id < id) {
                    first = middle + 1;
                }
                else {
                    last = middle;
                }
            }
            return first < set.count && set.kernels[first].id == id ? set.kernels + first : nullptr;
        }
    }

    /**
     * @brief 登録表を検査し、引数用の記述領域を事前確保する。
     * @param vm 登録先のVM。
     * @param kernels 生成した不変の登録集合。
     */
    VmTensorRuntime::VmTensorRuntime(BytecodeVM &vm, const VmTensorKernelSet &kernels) : vm(vm), kernels(kernels) {
        if (!kernels.hash || !kernels.kernels || kernels.count == 0) {
            throw std::invalid_argument("Invalid tensor kernel set");
        }
        uint16_t previous = 0;
        size_t maximum = 0;
        for (uint16_t index = 0; index < kernels.count; ++index) {
            const VmTensorKernel &kernel = kernels.kernels[index];
            if (kernel.id <= previous || !kernel.invoke || (kernel.count && !kernel.arguments) ||
                uint32_t(kernel.count) + 1 > BytecodeVM::MaxStack) {
                throw std::invalid_argument("Invalid tensor kernel signature");
            }
            for (uint16_t argument = 0; argument < kernel.count; ++argument) {
                const VmTensorArgument &value = kernel.arguments[argument];
                if (value.elements == 0 || value.elements > INT32_MAX ||
                    (value.access != VmTensorAccess::Input && value.access != VmTensorAccess::Output)) {
                    throw std::invalid_argument("Invalid tensor kernel argument");
                }
            }
            previous = kernel.id;
            maximum = std::max(maximum, size_t(kernel.count));
        }
        buffers_.resize(maximum);
    }

    /**
     * @brief 登録したカーネルの引数数を取得する。
     * @param id 検索するカーネルID。
     * @return nを除く引数数。未登録ならUINT16_MAX。
     */
    uint16_t VmTensorRuntime::argumentCount(uint16_t id) const {
        const VmTensorKernel *kernel = findKernel(kernels, id);
        return kernel ? kernel->count : UINT16_MAX;
    }

    /**
     * @brief 配列の形状と共有を検査し、CPUカーネルを同期実行する。
     * @param id 登録したカーネルID。
     * @param arguments nと配列引数の順のVM値。
     * @param count nを含む値の個数。
     * @return 成功時None、検査・実行失敗時はVMのエラー。
     */
    BytecodeVM::Error VmTensorRuntime::invoke(uint16_t id, const BytecodeVM::Value *arguments, uint16_t count) {
        using Error = BytecodeVM::Error;
        const VmTensorKernel *kernel = findKernel(kernels, id);
        if (!kernel) {
            return Error::NativeUnavailable;
        }
        if (!arguments || uint32_t(kernel->count) + 1 != count ||
            arguments[0].type != BytecodeVM::Type::Integer || arguments[0].integer != 1) {
            return Error::Operand;
        }
        Error result = Error::None;
        for (uint16_t index = 0; index < kernel->count; ++index) {
            const BytecodeVM::Array *array = nullptr;
            if (!vm.arrayData(arguments[index + 1], array) || array->dtype != BytecodeVM::Array::Float32 ||
                array->rank != 1 || array->elements != kernel->arguments[index].elements) {
                result = Error::ArrayShape;
                break;
            }
            const bool output = kernel->arguments[index].access == VmTensorAccess::Output;
            for (uint16_t previous = 0; previous < index; ++previous) {
                if ((output || kernel->arguments[previous].access == VmTensorAccess::Output) &&
                    arguments[index + 1].reference == arguments[previous + 1].reference) {
                    result = Error::Operand;
                    break;
                }
            }
            if (result != Error::None) {
                break;
            }
            const float *data = reinterpret_cast<const float *>(array + 1);
            buffers_[index] = {data, output ? const_cast<float *>(data) : nullptr, array->elements};
        }
        if (result == Error::None) {
            try {
                result = kernel->invoke(buffers_.data(), kernel->count);
                if (result == Error::NativePending) {
                    result = Error::NativeFailure;
                }
            }
            catch (...) {
                result = Error::NativeFailure;
            }
        }
        for (VmTensorBuffer &buffer : buffers_) {
            buffer = {};
        }
        return result;
    }
}

/**
 * @brief 停止中のVMへCPU用の数値カーネル接続を登録・解除する。
 * @param runtime このVMに対する接続。nullで解除する。
 * @return 状態と登録先が正しく、ほかのカーネル表と競合しなければtrue。
 * @details この定義だけがVMとtensorライブラリーを接続する。通常VMはtensorへのリンクを要求しない。
 */
bool BytecodeVM::bindTensorRuntime(uroa::tensor::VmTensorRuntime *runtime) {
    if (state == State::Running || state == State::Paused || (runtime && &runtime->vm != this)) {
        return false;
    }
#ifdef __EMSCRIPTEN__
    if (runtime && kernelApi_) {
        return false;
    }
#endif
    tensorRuntime_ = runtime;
    tensorHash_ = runtime ? runtime->kernels.hash : nullptr;
    tensorArgumentCount_ = runtime ? +[](uroa::tensor::VmTensorRuntime *owner, uint16_t id) {
        return owner->argumentCount(id);
    } : nullptr;
    tensorInvoke_ = runtime ? +[](uroa::tensor::VmTensorRuntime *owner, uint16_t id, const Value *values, uint16_t count) {
        return owner->invoke(id, values, count);
    } : nullptr;
    return true;
}
