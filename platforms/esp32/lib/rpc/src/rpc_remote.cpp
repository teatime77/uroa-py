/**
 * @file rpc_remote.cpp
 * @brief ESP32発のRemote要求と引数のRead配送を共通RPCへ接続する。
 * @details Worker受付で通知要求を完了し、Future要求は実行結果まで保持する。
 * 大きい引数はByteSender、結果は共通分割受信を使う。VM参照は保持しない。
 */
#include "uroa_rpc.h"
#include <uroa_transport.h>
#include <uroa_protocol.h>
#include <protocol_codec.generated.h>
#include <new>
#include <utility>

namespace uroa {
    /**
     * @copydoc Rpc::requestRemote
     */
    RpcRequest Rpc::requestRemote(const RpcMethod &method, RpcOwnedBytes &payload, uint32_t run) {
        RpcRequest result;
        if (transport_ == nullptr || !transport_->isCurrent(transport_->currentSession())) {
            result.code = RpcCode::Unavailable;
            return result;
        }
        if (run == 0 || method.argumentCount > RpcLimits::Arguments || payload.length > RpcLimits::RemoteBodyBytes ||
            (payload.length > 0 && !payload.data)) {
            result.code = RpcCode::InvalidArgument;
            return result;
        }
        Call *slot = nullptr;
        size_t remoteCount = 0;
        size_t count = completedCount_;
        for (auto &call : calls_) {
            if (call.used) {
                count++;
                if (call.remote && !call.done) {
                    remoteCount++;
                }
            }
            else if (slot == nullptr) {
                slot = &call;
            }
        }
        if (slot == nullptr || count >= RpcLimits::PendingCalls || remoteCount >= RpcLimits::RemoteRequests) {
            result.code = RpcCode::Busy;
            return result;
        }
        RpcOwnedBytes frame;
        frame.data.reset(new (std::nothrow) uint8_t[RemoteEvent4Layout::ByteLength]);
        if (!frame.data) {
            result.code = RpcCode::Busy;
            return result;
        }
        result.id = ++nextId_;
        if (result.id == 0) {
            result.id = ++nextId_;
        }
        ProtocolNotification notification;
        notification.kind = ProtocolNotificationKind::Remote;
        notification.data.remote = {};
        auto &event = notification.data.remote;
        event.kind = RemoteKind::Request;
        event.nonce = run;
        event.id = result.id;
        event.object = method.object;
        event.method = method.method;
        event.argc = method.argumentCount;
        event.flags = method.expectsResult ? 1 : 0;
        event.total = payload.length;
        event.code = RpcCode::Ok;
        ProtocolBuffer output(frame.data.get(), RemoteEvent4Layout::ByteLength);
        result.code =
            Protocol::encodeNotification(static_cast<uint16_t>(ProtocolChannelId::RemoteEvent), notification, output);
        if (result.code != RpcCode::Ok) {
            result.id = 0;
            return result;
        }
        frame.length = output.length;
        slot->used = true;
        slot->remote = true;
        slot->expectsResult = method.expectsResult;
        slot->id = result.id;
        slot->run = run;
        slot->frame.channel = static_cast<uint16_t>(ProtocolChannelId::RemoteEvent);
        slot->frame.session = transport_->currentSession();
        slot->frame.payload.data = std::move(frame.data);
        slot->frame.payload.length = frame.length;
        slot->arguments.data = std::move(payload.data);
        slot->arguments.length = payload.length;
        payload.length = 0;
        return result;
    }

    /**
     * @copydoc Rpc::receiveRemote
     */
    bool Rpc::receiveRemote(Frame &frame) {
        if (frame.channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
            return false;
        }
        const RpcByteView bytes(frame.payload.data.get(), frame.payload.length);
        ProtocolRequest packet;
        if (Protocol::decodeRequest(frame.channel, bytes, packet) != RpcCode::Ok) {
            return false;
        }
        const RpcContext request = context(frame);
        if (packet.kind == ProtocolRequestKind::End) {
            cancel(request.run);
            if (bindings_.dispatch != nullptr) {
                const RpcCode code = bindings_.dispatch(bindings_.context, *this, request, bytes);
                if (code != RpcCode::Ok) {
                    RpcTransferOutcome outcome;
                    outcome.code = code;
                    transferReceipt(request, outcome, 0, true);
                }
            }
            return true;
        }
        if (packet.kind != ProtocolRequestKind::Acknowledge && packet.kind != ProtocolRequestKind::RemoteSelect) {
            return false;
        }
        const uint32_t id =
            packet.kind == ProtocolRequestKind::Acknowledge ? packet.data.acknowledge.id : packet.data.remoteSelect.id;
        Call *target = nullptr;
        for (auto &call : calls_) {
            if (call.used && call.remote && !call.done && call.id == id && call.run == request.run &&
                call.frame.session.source == request.source && call.frame.session.generation == request.generation) {
                target = &call;
                break;
            }
        }
        RpcTransferOutcome outcome;
        size_t received = 0;
        if (target == nullptr || !target->started) {
            outcome.code = RpcCode::Unavailable;
        }
        else if (packet.kind == ProtocolRequestKind::RemoteSelect) {
            const auto &selection = packet.data.remoteSelect;
            const ControlSession session = target->frame.session;
            if (target->accepted || selection.offset != target->windowEnd ||
                selection.length >
                    transport_->maxPayload(static_cast<uint16_t>(ProtocolChannelId::RemoteData), session)) {
                outcome.code = RpcCode::InvalidArgument;
            }
            else {
                RpcByteView selected;
                outcome.code = target->sender.select(selection.offset, selection.length, selected);
                if (outcome.code == RpcCode::Ok) {
                    outcome.code = publish(static_cast<uint16_t>(ProtocolChannelId::RemoteData), selected, session);
                }
                if (outcome.code == RpcCode::Ok) {
                    // 次の選択位置は直前のReadを終えたことを表す。選択しただけでは末尾まで進めない。
                    target->sender.progress(selection.offset, now_);
                    if (bindings_.progress != nullptr) {
                        bindings_.progress(
                            bindings_.context, target->id, target->sender.confirmed, target->arguments.length);
                    }
                    target->windowEnd = selection.offset + selection.length;
                    received = target->sender.confirmed;
                }
            }
        }
        else {
            const bool transferred = target->sender.active;
            if (transferred && target->windowEnd != target->sender.total) {
                outcome.code = RpcCode::InvalidArgument;
            }
            else {
                received = target->arguments.length;
                if (bindings_.progress != nullptr) {
                    bindings_.progress(bindings_.context, target->id, received, received);
                }
                if (transferred) {
                    target->sender.progress(target->sender.total, now_);
                    target->sender.finish();
                }
                target->accepted = true;
                target->arguments.data.reset();
                target->arguments.length = 0;
                if (!target->expectsResult) {
                    finish(*target, RpcCode::Ok);
                }
                else if (transferred) {
                    // 最後の本体の受付確認で初めて結果待ちへ移る。受付ACKで既存の結果期限を延長しない。
                    target->deadline.waitResult(now_);
                }
            }
        }
        transferReceipt(
            request, outcome, received, packet.kind == ProtocolRequestKind::Acknowledge && outcome.code == RpcCode::Ok);
        return true;
    }

    /**
     * @copydoc Rpc::acknowledge
     */
    RpcCode Rpc::acknowledge(const RpcContext &request) {
        if (request.channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
            return RpcCode::Unsupported;
        }
        RpcTransferOutcome outcome;
        return transferReceipt(request, outcome, 0, true);
    }
}
