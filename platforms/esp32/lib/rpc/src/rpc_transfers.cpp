/**
 * @file rpc_transfers.cpp
 * @brief 種類と段階は生成表に任せ、任意のuint8列を共通の受信器で完成させる。
 * @details 機能側は完成した本体の意味検証と採用を行う。途中の進捗・ACK・期限はRpcが所有する。
 */
#include "uroa_rpc.h"
#include <uroa_transport.h>
#include <uroa_protocol.h>
#include <protocol_codec.generated.h>
#include <new>
#include <utility>

namespace uroa {
    /**
     * @copydoc Rpc::transferReceipt
     */
    RpcCode Rpc::transferReceipt(
        const RpcContext &request, const RpcTransferOutcome &outcome, size_t received, bool ready) {
        TransferReceipt receipt;
        receipt.channel = request.channel;
        receipt.id = request.id;
        receipt.operation = request.operation;
        receipt.nonce = request.run;
        receipt.received = received;
        receipt.revision = outcome.revision != 0 ? outcome.revision : request.revision;
        receipt.code = outcome.code;
        receipt.deviceCode = outcome.deviceCode;
        receipt.state = outcome.state;
        receipt.ready = ready;
        ControlSession session;
        session.source = request.source;
        session.generation = request.generation;
        receipt.window = transport_->maxPayload(request.channel, session);
        uint8_t bytes[512];
        ProtocolBuffer output(bytes, sizeof bytes);
        const RpcCode code = protocol_codec::encodeTransferReceipt(receipt, output);
        return code == RpcCode::Ok
            ? publish(protocol_codec::replyChannel(request.channel), RpcByteView(bytes, output.length), session)
            : code;
    }

    /**
     * @copydoc Rpc::receiveTransfer
     */
    bool Rpc::receiveTransfer(Frame &frame) {
        ProtocolTransfer packet;
        RpcByteView bytes(frame.payload.data.get(), frame.payload.length);
        if (Protocol::decodeTransfer(frame.channel, bytes, packet) != RpcCode::Ok) {
            return false;
        }
        TransferPlan plan;
        if (!protocol_codec::transferPlan(packet, plan)) {
            return false;
        }
        RpcContext request = context(frame);
        request.transfer = static_cast<uint16_t>(plan.group);
        request.transferKey = plan.key;
        request.revision = plan.revision;
        Upload *slot = nullptr;
        Upload *free = nullptr;
        bool channelBusy = false;
        for (auto &upload : uploads_) {
            channelBusy = channelBusy ||
                (upload.used && upload.context.channel == request.channel &&
                    upload.context.transfer != static_cast<uint16_t>(TransferGroup::RemoteResult) &&
                    plan.group != TransferGroup::RemoteResult);
            if (upload.used && upload.context.transfer == request.transfer && upload.context.transferKey == plan.key &&
                upload.context.run == request.run && upload.context.source == request.source &&
                upload.context.generation == request.generation) {
                slot = &upload;
            }
            if (!upload.used && free == nullptr) {
                free = &upload;
            }
        }
        RpcTransferOutcome outcome;
        size_t committedLength = 0;
        bool alreadyReceiving = slot != nullptr;
        if (plan.phase == TransferPhase::Begin && plan.unknownLength && slot != nullptr) {
            // 既存設定のRESETは、直前の未完了本体を破棄して開始する。
            *slot = Upload();
            free = slot;
            slot = nullptr;
            alreadyReceiving = false;
            channelBusy = false;
        }
        if (plan.phase == TransferPhase::Begin) {
            if (slot != nullptr || free == nullptr || channelBusy) {
                outcome.code = RpcCode::Busy;
            }
            else {
                slot = free;
                if (plan.group == TransferGroup::RemoteResult) {
                    bool found = false;
                    for (const auto &call : calls_) {
                        found = found ||
                            (call.used && call.remote && call.id == plan.key && call.run == request.run &&
                                call.frame.session.source == request.source &&
                                call.frame.session.generation == request.generation);
                    }
                    if (!found) {
                        outcome.code = RpcCode::Unavailable;
                    }
                }
                else if (bindings_.preparing != nullptr) {
                    outcome = bindings_.preparing(bindings_.context, *this, request, packet.position);
                }
                if (outcome.code == RpcCode::Ok) {
                    slot->receiver.reset(new (std::nothrow) ByteReceiver());
                    outcome.code = !slot->receiver ? RpcCode::Busy
                        : plan.unknownLength       ? slot->receiver->beginUnknown(plan.maximum, now_)
                                                   : slot->receiver->begin(packet.position, plan.maximum, now_);
                }
                if (outcome.code == RpcCode::Ok) {
                    slot->used = true;
                    slot->context = request;
                    slot->resultCode = plan.code;
                    slot->outcome.code = outcome.code;
                    slot->outcome.deviceCode = outcome.deviceCode;
                    slot->outcome.revision = outcome.revision;
                    slot->outcome.state = outcome.state;
                    // 実行結果の本体転送が始まったら結果待ちを終了する。
                    if (plan.group == TransferGroup::RemoteResult) {
                        for (auto &call : calls_) {
                            if (call.used && call.remote && call.id == plan.key && call.run == request.run) {
                                call.deadline.cancel();
                            }
                        }
                    }
                }
                else {
                    *slot = Upload();
                    slot = nullptr;
                }
            }
        }
        else if (slot == nullptr) {
            outcome.code = RpcCode::InvalidArgument;
        }
        else if (plan.phase == TransferPhase::Data) {
            outcome.code = slot->receiver->append(
                plan.implicitPosition ? slot->receiver->received : packet.position, packet.body, now_);
        }
        else if (plan.phase == TransferPhase::Abort) {
            *slot = Upload();
            slot = nullptr;
        }
        else if (plan.phase == TransferPhase::Commit) {
            committedLength = slot->receiver->received;
            outcome.code = slot->receiver->commit();
            if (outcome.code == RpcCode::Ok) {
                RpcOwnedBytes body;
                slot->receiver->release(body);
                if (plan.group == TransferGroup::RemoteResult) {
                    ProtocolValue value;
                    const RpcCode code = slot->resultCode == RpcCode::Ok
                        ? Protocol::decodeValue(RpcByteView(body.data.get(), body.length), value)
                        : RpcCode::Ok;
                    for (auto &call : calls_) {
                        if (call.used && call.remote && call.id == plan.key && call.run == request.run) {
                            finish(call, code == RpcCode::Ok ? slot->resultCode : code, &body);
                            break;
                        }
                    }
                    outcome.code = code;
                }
                else if (bindings_.committed != nullptr) {
                    outcome = bindings_.committed(bindings_.context, *this, request, std::move(body));
                }
                else {
                    outcome.code = RpcCode::Unsupported;
                }
            }
        }
        const size_t received = plan.phase == TransferPhase::Commit ? committedLength
            : slot != nullptr                                       ? slot->receiver->received
                                                                    : 0;
        if (slot != nullptr && plan.phase != TransferPhase::Commit) {
            outcome.revision = slot->outcome.revision;
            outcome.state = slot->outcome.state;
        }
        if (plan.finalReplyOnly && plan.phase != TransferPhase::Commit) {
            // 既存Wi-Fi設定のBEGIN/DATAはGATTの受付応答だけ。JSONはCOMMIT後に返す。
        }
        else if (outcome.response.data) {
            ControlSession session;
            session.source = request.source;
            session.generation = request.generation;
            queueOwned(protocol_codec::replyChannel(request.channel), outcome.response, session);
        }
        else {
            transferReceipt(
                request, outcome, received, plan.phase == TransferPhase::Commit && outcome.code == RpcCode::Ok);
        }
        if (slot != nullptr &&
            ((outcome.code != RpcCode::Ok && !(plan.phase == TransferPhase::Begin && alreadyReceiving)) ||
                plan.phase == TransferPhase::Commit)) {
            *slot = Upload();
        }
        return true;
    }

    /**
     * @copydoc Rpc::tickTransfers
     */
    void Rpc::tickTransfers() {
        for (auto &upload : uploads_) {
            if (!upload.used) {
                continue;
            }
            ControlSession session;
            session.source = upload.context.source;
            session.generation = upload.context.generation;
            if (!transport_->canUse(upload.context.channel, session) || upload.receiver->expired(now_)) {
                if (upload.context.transfer == static_cast<uint16_t>(TransferGroup::RemoteResult)) {
                    for (auto &call : calls_) {
                        if (call.used && call.remote && call.id == upload.context.transferKey &&
                            call.run == upload.context.run) {
                            finish(call, RpcCode::DeadlineExceeded);
                        }
                    }
                }
                upload = Upload();
            }
        }
        if (publishedRemote_ != 0) {
            bool pending = false;
            for (const auto &call : calls_) {
                pending = pending || (call.used && call.remote && call.started && !call.done && !call.accepted);
            }
            if (!pending) {
                ProtocolNotification notification;
                notification.kind = ProtocolNotificationKind::Remote;
                notification.data.remote = {};
                notification.data.remote.kind = RemoteKind::Empty;
                notification.data.remote.code = RpcCode::Ok;
                uint8_t bytes[RemoteEvent4Layout::ByteLength];
                ProtocolBuffer output(bytes, sizeof bytes);
                if (Protocol::encodeNotification(
                        static_cast<uint16_t>(ProtocolChannelId::RemoteEvent), notification, output) == RpcCode::Ok &&
                    publish(static_cast<uint16_t>(ProtocolChannelId::RemoteEvent), RpcByteView(bytes, output.length),
                        transport_->currentSession()) == RpcCode::Ok) {
                    publishedRemote_ = 0;
                }
            }
        }
    }
}
