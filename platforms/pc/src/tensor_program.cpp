/**
 * @file tensor_program.cpp
 * @brief PC用の共有VMとCPUカーネル接続の寿命を管理し、同期実行する。
 */
#include "tensor_program.h"
#include <memory>
#include <new>
#include <stdexcept>

namespace uroa::pc {
    /**
     * @brief 生成集合を登録したVMで実行し、接続の破棄前に必ずVMを停止・登録解除する。
     * @param image 呼出し終了まで不変のバイトコード。
     * @param length 全バイト数。
     * @param api 同じ解析のABIに一致するAPI表。
     * @param kernels 同じ生成のCPUカーネル集合。
     * @param errorPc 実行失敗時の命令位置。開始前の失敗と正常終了は0。
     * @return 正常なHaltedならNone。開始・実行・確保の失敗は対応するVMエラー。
     */
    BytecodeVM::Error runTensorProgram(const uint8_t *image, size_t length, const BytecodeVM::NativeApi &api,
        const tensor::VmTensorKernelSet &kernels, uint32_t &errorPc) {
        constexpr uint32_t TickBudget = 128; ///< 1回のtickで進める最大命令数。
        BytecodeVM vm;
        std::unique_ptr<tensor::VmTensorRuntime> runtime;
        BytecodeVM::Error result = BytecodeVM::Error::NativeFailure;
        bool started = false;
        errorPc = 0;
        try {
            runtime = std::make_unique<tensor::VmTensorRuntime>(vm, kernels);
            if (!vm.bindNativeApi(&api) || !vm.bindTensorRuntime(runtime.get())) {
                result = BytecodeVM::Error::Operand;
            }
            else if (!vm.startTensor(image, length)) {
                result = vm.error;
            }
            else {
                started = true;
                while (vm.state == BytecodeVM::State::Running) {
                    vm.tick(TickBudget);
                }
                if (vm.state == BytecodeVM::State::Halted) {
                    result = BytecodeVM::Error::None;
                }
                else {
                    result = vm.error == BytecodeVM::Error::None ? BytecodeVM::Error::NativeFailure : vm.error;
                }
            }
        }
        catch (const std::bad_alloc &) {
            result = BytecodeVM::Error::Memory;
        }
        catch (const std::invalid_argument &) {
            result = BytecodeVM::Error::Operand;
        }
        catch (...) {
            result = BytecodeVM::Error::NativeFailure;
        }
        if (started && result != BytecodeVM::Error::None) {
            errorPc = vm.errorPc;
        }
        vm.stop();
        vm.bindTensorRuntime(nullptr);
        return result;
    }
}
