/**
 * @file byte_receiver.cpp
 * @brief 連続したチャンクを最終領域へ一度コピーし、完全受信後に所有を渡す。
 */
#include "byte_receiver.h"
#include <cstring>
#include <new>
#include <utility>

namespace uroa {
    /**
     * @copydoc ByteReceiver::ByteReceiver
     */
    ByteReceiver::ByteReceiver() {
    }

    ByteReceiver::~ByteReceiver() = default;

    /**
     * @copydoc ByteReceiver::begin
     */
    RpcCode ByteReceiver::begin(size_t length, size_t maximum, uint32_t now, uint8_t *storage) {
        if (receiving || sealed) {
            return RpcCode::Busy;
        }
        if (length > maximum) {
            return RpcCode::InvalidArgument;
        }
        if (storage == nullptr) {
            owned_.reset(new (std::nothrow) uint8_t[length == 0 ? 1 : length]);
            if (!owned_) {
                return RpcCode::Busy;
            }
            storage = owned_.get();
        }
        storage_ = storage;
        data = storage;
        total = length;
        received = 0;
        receiving = true;
        unknown_ = false;
        sealed = false;
        deadline_.beginTransfer(now);
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteReceiver::append
     */
    RpcCode ByteReceiver::append(size_t offset, RpcByteView bytes, uint32_t now) {
        if (!receiving || offset != received || bytes.length > total - received ||
            (bytes.length > 0 && bytes.data == nullptr)) {
            return RpcCode::InvalidArgument;
        }
        if (bytes.length > 0) {
            memmove(storage_ + offset, bytes.data, bytes.length);
            received += bytes.length;
            deadline_.progress(received, now);
        }
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteReceiver::beginUnknown
     */
    RpcCode ByteReceiver::beginUnknown(size_t maximum, uint32_t now, uint8_t *storage) {
        const RpcCode code = begin(maximum, maximum, now, storage);
        if (code == RpcCode::Ok) {
            unknown_ = true;
        }
        return code;
    }

    /**
     * @copydoc ByteReceiver::commit
     */
    RpcCode ByteReceiver::commit() {
        if (receiving && unknown_) {
            total = received;
        }
        if (!receiving || received != total) {
            return RpcCode::InvalidArgument;
        }
        receiving = false;
        sealed = true;
        deadline_.cancel();
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteReceiver::release
     */
    RpcCode ByteReceiver::release(RpcOwnedBytes &bytes) {
        if (!sealed || !owned_) {
            return RpcCode::InvalidArgument;
        }
        bytes.data = std::move(owned_);
        bytes.length = total;
        cancel();
        return RpcCode::Ok;
    }

    /**
     * @copydoc ByteReceiver::expired
     */
    bool ByteReceiver::expired(uint32_t now) const {
        return receiving && deadline_.expired(now);
    }

    /**
     * @copydoc ByteReceiver::cancel
     */
    void ByteReceiver::cancel() {
        owned_.reset();
        storage_ = nullptr;
        data = nullptr;
        total = 0;
        received = 0;
        receiving = false;
        sealed = false;
        unknown_ = false;
        deadline_.cancel();
    }
}
