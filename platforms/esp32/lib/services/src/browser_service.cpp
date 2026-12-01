/**
 * @file browser_service.cpp
 * @brief Browser公開表の意味検証とVMへの接続。
 */
#include "browser_service.h"
#include <uroa_protocol.h>
#include <protocol_codec.generated.h>
#include <new>

/**
 * @copydoc BrowserService::BrowserService
 */
BrowserService::BrowserService(
    BytecodeVM &vm, const BytecodeVM::NativeApi &base, ControlTransport &transport, uroa::Rpc &rpc)
    : vm_(vm), base_(base), transport_(transport), rpc_(rpc) {
}

/**
 * @copydoc BrowserService::configure
 */
uroa::RpcCode BrowserService::configure(const uroa::RpcContext &request, uroa::RpcOwnedBytes &&body) {
    using namespace uroa;
    RegistryHeader4 header;
    if (body.length < RegistryHeader4Layout::ByteLength ||
        /**
         * @copydoc protocol_codec::decodeRegistryHeader4
         */
        protocol_codec::decodeRegistryHeader4(
            RpcByteView(body.data.get(), RegistryHeader4Layout::ByteLength), header) != RpcCode::Ok ||
        header.count == 0) {
        return RpcCode::InvalidArgument;
    }
    size_t offset = RegistryHeader4Layout::ByteLength;
    const uint16_t last = base_.count ? base_.entries[base_.count - 1].id : 0;
    for (size_t index = 0; index < header.count; ++index) {
        auto &record = records_[index];
        if (offset > body.length || body.length - offset < RegistryRecord4Layout::ByteLength ||
            /**
             * @copydoc protocol_codec::decodeRegistryRecord4
             */
            protocol_codec::decodeRegistryRecord4(
                RpcByteView(body.data.get() + offset, RegistryRecord4Layout::ByteLength), record) != RpcCode::Ok) {
            return RpcCode::InvalidArgument;
        }
        offset += RegistryRecord4Layout::ByteLength;
        if (uint32_t(last) + index + 1 > UINT16_MAX || record.native != last + index + 1 || record.classId == 0 ||
            record.argc > 1 || record.flags != 0 || record.result != ValueTag::None || record.dtype != DataType::None) {
            return RpcCode::Unsupported;
        }
        if (record.method == 0 && record.argc != 0) {
            return RpcCode::InvalidArgument;
        }
        if (record.method != 0) {
            bool found = false;
            for (size_t previous = 0; previous < index; ++previous) {
                found = found ||
                    (records_[previous].method == 0 && records_[previous].object == record.object &&
                        records_[previous].classId == record.classId);
            }
            if (!found) {
                return RpcCode::InvalidArgument;
            }
        }
        for (size_t arg = 0; arg < record.argc; ++arg) {
            RegistryArgument4 argument;
            if (offset > body.length || body.length - offset < RegistryArgument4Layout::ByteLength ||
                /**
                 * @copydoc protocol_codec::decodeRegistryArgument4
                 */
                protocol_codec::decodeRegistryArgument4(
                    RpcByteView(body.data.get() + offset, RegistryArgument4Layout::ByteLength), argument) !=
                    RpcCode::Ok ||
                argument.type != ValueTag::Integer || argument.dtype != DataType::None) {
                return RpcCode::Unsupported;
            }
            offset += RegistryArgument4Layout::ByteLength;
        }
    }
    if (offset != body.length) {
        return RpcCode::InvalidArgument;
    }
    entries_.reset(new (std::nothrow) BytecodeVM::NativeEntry[base_.count + header.count]);
    if (!entries_) {
        return RpcCode::Busy;
    }
    for (size_t index = 0; index < base_.count; ++index) {
        entries_[index] = base_.entries[index];
        entries_[index].invoke = invoke;
    }
    for (size_t index = 0; index < header.count; ++index) {
        const auto &binding = records_[index];
        entries_[base_.count + index] = {binding.native, uint16_t(binding.method ? 1 + binding.argc : 0), 1, invoke};
    }
    api_ = {base_.abiHash, entries_.get(), base_.count + header.count, this, reset};
    session_ = ControlSession(request.source, request.generation);
    run = request.run;
    count_ = header.count;
    failed_ = false;
    used_ = false;
    return RpcCode::Ok;
}

/**
 * @copydoc BrowserService::bindProgram
 */
bool BrowserService::bindProgram(ControlSession session) {
    if (run == 0) {
        return vm_.bindNativeApi(&base_);
    }
    if (used_ || failed_ || session.source != session_.source || session.generation != session_.generation ||
        !transport_.isCurrent(session_) || !vm_.bindNativeApi(&api_)) {
        return false;
    }
    used_ = true;
    return true;
}

/**
 * @copydoc BrowserService::stop
 */
void BrowserService::stop() {
    vm_.stop();
    if (run != 0) {
        rpc_.cancel(run);
    }
    vm_.bindNativeApi(&base_);
    entries_.reset();
    run = 0;
    count_ = 0;
    used_ = false;
    failed_ = false;
}

/**
 * @copydoc BrowserService::completed
 */
void BrowserService::completed(const uroa::RpcCompletion &completion) {
    if (completion.run == run && completion.code != uroa::RpcCode::Ok) {
        failed_ = true;
        vm_.stop();
        uroa::ProtocolNotification notification;
        notification.kind = uroa::ProtocolNotificationKind::Remote;
        notification.data.remote = {};
        notification.data.remote.kind = uroa::RemoteKind::Fault;
        notification.data.remote.nonce = run;
        notification.data.remote.code = completion.code;
        uint8_t bytes[uroa::RemoteEvent4Layout::ByteLength];
        uroa::ProtocolBuffer output(bytes, sizeof bytes);
        const auto channel = static_cast<uint16_t>(uroa::ProtocolChannelId::RemoteEvent);
        if (uroa::Protocol::encodeNotification(channel, notification, output) == uroa::RpcCode::Ok) {
            rpc_.publish(channel, {bytes, output.length}, session_);
        }
    }
}

/**
 * @copydoc BrowserService::reset
 */
void BrowserService::reset(void *context) {
    auto &self = *static_cast<BrowserService *>(context);
    if (self.base_.reset) {
        self.base_.reset(self.base_.context);
    }
}

/**
 * @copydoc BrowserService::invoke
 */
BytecodeVM::Error BrowserService::invoke(BytecodeVM::NativeCall &call) {
    using namespace uroa;
    auto &self = *static_cast<BrowserService *>(call.context);
    for (size_t index = 0; index < self.base_.count; ++index) {
        const auto &entry = self.base_.entries[index];
        if (entry.id == call.nativeId) {
            call.context = self.base_.context;
            return entry.invoke(call);
        }
    }
    if (!self.used_ || self.failed_ || !self.transport_.isCurrent(self.session_)) {
        return BytecodeVM::Error::NativeUnavailable;
    }
    for (size_t index = 0; index < self.count_; ++index) {
        const auto &binding = self.records_[index];
        if (binding.native != call.nativeId) {
            continue;
        }
        if (binding.method == 0) {
            call.results[0].type = BytecodeVM::Type::Object;
            call.results[0].classId = binding.classId;
            call.results[0].address = binding.object;
            return BytecodeVM::Error::None;
        }
        if (call.arguments[0].type != BytecodeVM::Type::Object || call.arguments[0].classId != binding.classId ||
            call.arguments[0].address != binding.object ||
            (binding.argc && call.arguments[1].type != BytecodeVM::Type::Integer)) {
            return BytecodeVM::Error::Type;
        }
        RpcMethod method;
        method.object = binding.object;
        method.method = binding.method;
        method.argumentCount = binding.argc;
        RpcOwnedBytes body;
        if (binding.argc != 0) {
            body.data.reset(new (std::nothrow) uint8_t[IntegerValueLayout::ByteLength]);
            if (!body.data) {
                return BytecodeVM::Error::NativeFailure;
            }
            ProtocolValue value;
            value.kind = ProtocolValueKind::Integer;
            value.data.integer.value = call.arguments[1].integer;
            ProtocolBuffer output(body.data.get(), IntegerValueLayout::ByteLength);
            if (Protocol::encodeValue(value, output) != RpcCode::Ok) {
                return BytecodeVM::Error::NativeFailure;
            }
            body.length = output.length;
        }
        const auto result = self.rpc_.request(method, std::move(body), self.run);
        if (result.code != RpcCode::Ok) {
            return BytecodeVM::Error::NativeFailure;
        }
        call.results[0].type = BytecodeVM::Type::None;
        return BytecodeVM::Error::None;
    }
    return BytecodeVM::Error::NativeUnavailable;
}
