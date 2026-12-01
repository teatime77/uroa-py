/**
 * @file byte_sender.cpp
 * @brief 所有本体を再コピーせず借用し、受付済みの進捗を管理する。
 */
#include "byte_sender.h"

namespace uroa {
    /**
     * @copydoc ByteSender::ByteSender
     */
    ByteSender::ByteSender() {
    }

    /**
     * @copydoc ByteSender::begin
     */
    RpcCode ByteSender::begin(RpcByteView bytes, size_t maximum, uint32_t now) {
        if (active) {
            return RpcCode::Busy;
        }
        if ((bytes.length > 0 && bytes.data == nullptr) || bytes.length > maximum) {
            return RpcCode::InvalidArgument;
        }
        bytes_ = bytes;
        total = bytes.length;
        confirmed = 0;
        active = true;
        deadline_.beginTransfer(now);
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteSender::select
     */
    RpcCode ByteSender::select(size_t offset, size_t length, RpcByteView &bytes) const {
        if (!active || offset > total || length > total - offset) {
            return RpcCode::InvalidArgument;
        }
        bytes.data = bytes_.data == nullptr ? nullptr : bytes_.data + offset;
        bytes.length = length;
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteSender::progress
     */
    RpcCode ByteSender::progress(size_t received, uint32_t now) {
        if (!active || received < confirmed || received > total) {
            return RpcCode::InvalidArgument;
        }
        deadline_.progress(received, now);
        confirmed = received;
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteSender::finish
     */
    RpcCode ByteSender::finish() {
        if (!active || confirmed != total) {
            return RpcCode::InvalidArgument;
        }
        active = false;
        bytes_ = RpcByteView();
        deadline_.cancel();
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteSender::expired
     */
    bool ByteSender::expired(uint32_t now) const {
        return active && deadline_.expired(now);
    }

    /**
     * @copydoc ByteSender::cancel
     */
    void ByteSender::cancel() {
        active = false;
        total = 0;
        confirmed = 0;
        bytes_ = RpcByteView();
        deadline_.cancel();
    }
}
