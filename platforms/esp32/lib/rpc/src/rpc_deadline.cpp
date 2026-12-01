/**
 * @file rpc_deadline.cpp
 * @brief 両端共通の結果待ちと転送無進捗を計測する。
 * @details uint32_tの差を取りmillisの周回を扱う。デバッグ停止中も実時間で進む。
 */
#include "rpc_deadline.h"

namespace uroa {
    /**
     * @copydoc RpcDeadline::RpcDeadline
     */
    RpcDeadline::RpcDeadline() {
    }

    /**
     * @copydoc RpcDeadline::waitResult
     */
    void RpcDeadline::waitResult(uint32_t now) {
        mode_ = Mode::Result;
        started_ = now;
        received_ = 0;
    }

    /**
     * @copydoc RpcDeadline::beginTransfer
     */
    void RpcDeadline::beginTransfer(uint32_t now) {
        mode_ = Mode::Transfer;
        started_ = now;
        received_ = 0;
    }

    /**
     * @copydoc RpcDeadline::progress
     */
    void RpcDeadline::progress(size_t received, uint32_t now) {
        if (mode_ == Mode::Transfer && received > received_) {
            received_ = received;
            started_ = now;
        }
    }

    /**
     * @copydoc RpcDeadline::expired
     */
    bool RpcDeadline::expired(uint32_t now) const {
        return mode_ != Mode::None &&
            static_cast<uint32_t>(now - started_) >=
            (mode_ == Mode::Result ? RpcLimits::ResultTimeoutMs : RpcLimits::TransferIdleTimeoutMs);
    }

    /**
     * @copydoc RpcDeadline::cancel
     */
    void RpcDeadline::cancel() {
        mode_ = Mode::None;
    }
}
