/**
 * @file uroa_rpc.cpp
 * @brief 有限待ち列・要求照合・所有権・共通期限を実装する。
 * @details I/O受付はenqueueだけ、配送はtickだけで行う。配置とACK条件は生成コードに置く。
 */
#include "uroa_rpc.h"
#include <uroa_transport.h>
#include <uroa_protocol.h>
#include <protocol_codec.generated.h>
#include <cstring>
#include <new>
#include <utility>

namespace uroa {
    /**
     * @brief 経路と世代の両方を照合する。
     * @param first 接続。
     * @param second 照合対象。
     * @return 同じ接続ならtrue。
     */
    static bool sameSession(const ControlSession &first, const ControlSession &second) {
        return first.source == second.source && first.generation == second.generation;
    }

    /**
     * @copydoc Rpc::Rpc
     */
    Rpc::Rpc() {
    }

    Rpc::~Rpc() = default;

    /**
     * @copydoc Rpc::begin
     */
    RpcCode Rpc::begin(ControlTransport &transport, const RpcBindings &bindings) {
        if (transport_ != nullptr) {
            return RpcCode::Busy;
        }
        transport_ = &transport;
        bindings_ = bindings;
        return RpcCode::Ok;
    }

    /**
     * @copydoc Rpc::enqueue
     */
    RpcCode Rpc::enqueue(uint16_t channel, RpcByteView bytes, const ControlSession &session) {
        if (transport_ == nullptr || !transport_->canUse(channel, session)) {
            return RpcCode::Unavailable;
        }
        ProtocolChannel info;
        if ((bytes.length > 0 && bytes.data == nullptr) || Protocol::channelInfo(channel, info) != RpcCode::Ok ||
            bytes.length > info.maximum) {
            return RpcCode::InvalidArgument;
        }
        const bool urgent = bindings_.urgentStop != nullptr && bindings_.urgentStop(channel, bytes);
        std::lock_guard<std::mutex> guard(inputMutex_);
        size_t &count = urgent ? urgentCount_ : incomingCount_;
        const size_t maximum = urgent ? urgent_.size() : incoming_.size();
        if (count == maximum) {
            return RpcCode::Busy;
        }
        Frame &frame = urgent ? urgent_[count] : incoming_[count];
        frame.payload.data.reset(new (std::nothrow) uint8_t[bytes.length == 0 ? 1 : bytes.length]);
        if (!frame.payload.data) {
            return RpcCode::Busy;
        }
        if (bytes.length > 0) {
            memcpy(frame.payload.data.get(), bytes.data, bytes.length);
        }
        frame.payload.length = bytes.length;
        frame.channel = channel;
        frame.session = session;
        count++;
        return RpcCode::Ok;
    }

    /**
     * @copydoc Rpc::sent
     */
    void Rpc::sent(uint32_t operationId, RpcCode code, const ControlSession &session) {
        if (operationId != io_ || io_ == 0 ||
            !sameSession(ioCall_ != nullptr ? ioCall_->frame.session : ioFrame_.session, session)) {
            return;
        }
        Call *call = ioCall_;
        io_ = 0;
        ioCall_ = nullptr;
        ioFrame_ = Frame();
        if (call != nullptr) {
            call->io = 0;
            if (!call->done && (code != RpcCode::Ok || (!call->remote && (!call->expectsResult || call->reply == 0)))) {
                finish(*call, code);
            }
            if (call->done) {
                *call = Call();
            }
        }
    }

    /**
     * @copydoc Rpc::tick
     */
    void Rpc::tick(uint32_t now) {
        now_ = now;
        if (transport_ == nullptr) {
            return;
        }
        transport_->tick(now);
        tickTransfers();
        for (auto &call : calls_) {
            if (call.used && !call.done && call.started &&
                (call.selected != nullptr                   ? call.selected->expired(now)
                        : call.remote && call.sender.active ? call.sender.expired(now)
                                                            : call.deadline.expired(now))) {
                finish(call, RpcCode::DeadlineExceeded);
            }
        }
        for (size_t work = 0; work < RpcLimits::RemoteRequests; work++) {
            Frame frame;
            {
                std::lock_guard<std::mutex> guard(inputMutex_);
                const bool urgent = urgentCount_ > 0;
                if (urgent) {
                    for (size_t index = 0; index < incomingCount_; ++index) {
                        incoming_[index] = Frame();
                    }
                    incomingCount_ = 0;
                }
                size_t &count = urgent ? urgentCount_ : incomingCount_;
                if (count == 0) {
                    break;
                }
                Frame *queue = urgent ? urgent_.data() : incoming_.data();
                frame = std::move(queue[0]);
                for (size_t index = 1; index < count; index++) {
                    queue[index - 1] = std::move(queue[index]);
                }
                count--;
            }
            if (transport_->canUse(frame.channel, frame.session)) {
                receive(frame);
            }
        }
        if (io_ != 0) {
            return;
        }
        if (outgoingCount_ > 0) {
            Frame &frame = outgoing_[0];
            RpcByteView bytes;
            bytes.data = frame.payload.data.get();
            bytes.length = frame.payload.length;
            const TransportOperation operation = transport_->send(frame.channel, bytes, frame.session);
            if (operation.code == RpcCode::Busy) {
                return;
            }
            if (operation.code == RpcCode::Ok) {
                io_ = operation.id;
                ioFrame_ = std::move(frame);
            }
            for (size_t index = 1; index < outgoingCount_; index++) {
                outgoing_[index - 1] = std::move(outgoing_[index]);
            }
            outgoingCount_--;
            return;
        }
        // 配列の空きの位置によらず、最も古い未送信要求を一件だけ選ぶ。
        Call *next = nullptr;
        for (auto &call : calls_) {
            if (!call.used || call.done) {
                continue;
            }
            if (call.remote && call.accepted) {
                continue;
            }
            if (call.started) {
                return;
            }
            if (next == nullptr || call.id < next->id) {
                next = &call;
            }
        }
        if (next == nullptr) {
            return;
        }
        RpcByteView bytes;
        bytes.data = next->frame.payload.data.get();
        bytes.length = next->frame.payload.length;
        const TransportOperation operation = transport_->send(next->frame.channel, bytes, next->frame.session);
        if (operation.code == RpcCode::Busy) {
            return;
        }
        if (operation.code != RpcCode::Ok) {
            finish(*next, operation.code);
            return;
        }
        next->started = true;
        if (next->remote) {
            publishedRemote_ = next->id;
        }
        next->io = operation.id;
        if (next->remote && next->arguments.length > 0) {
            next->sender.begin(
                RpcByteView(next->arguments.data.get(), next->arguments.length), RpcLimits::RemoteBodyBytes, now);
        }
        else {
            next->deadline.waitResult(now);
        }
        io_ = operation.id;
        ioCall_ = next;
        if (next->expectsResult && next->reply != 0) {
            transport_->watch(next->reply, true, next->frame.session);
        }
    }

    /**
     * @copydoc Rpc::request
     */
    RpcRequest Rpc::request(const RpcMethod &method, RpcOwnedBytes &&payload, uint32_t run) {
        if (method.object != 0) {
            return requestRemote(method, payload, run);
        }
        RpcRequest result;
        if (transport_ == nullptr || !transport_->isCurrent(transport_->currentSession())) {
            result.code = RpcCode::Unavailable;
            return result;
        }
        if (payload.length > 0 && !payload.data) {
            result.code = RpcCode::InvalidArgument;
            return result;
        }
        Call *slot = nullptr;
        size_t count = completedCount_;
        for (auto &call : calls_) {
            if (call.used) {
                count++;
            }
            else if (slot == nullptr) {
                slot = &call;
            }
        }
        if (slot == nullptr || count >= RpcLimits::PendingCalls) {
            result.code = RpcCode::Busy;
            return result;
        }
        const uint16_t channel = protocol_codec::methodChannel(method.service, method.method);
        const ControlSession session = transport_->currentSession();
        const size_t maximum = transport_->maxPayload(channel, session);
        if (channel == 0 || maximum == 0) {
            result.code = RpcCode::Unsupported;
            return result;
        }
        if (payload.length > maximum) {
            result.code = RpcCode::InvalidArgument;
            return result;
        }
        result.id = ++nextId_;
        if (result.id == 0) {
            result.id = ++nextId_;
        }
        protocol_codec::assignRequestId(channel, payload.data.get(), payload.length, result.id);
        slot->used = true;
        slot->id = result.id;
        slot->run = run;
        slot->reply = protocol_codec::replyChannel(channel);
        slot->expectsResult = method.expectsResult;
        slot->frame.channel = channel;
        slot->frame.session = session;
        slot->frame.payload.data = std::move(payload.data);
        slot->frame.payload.length = payload.length;
        payload.length = 0;
        return result;
    }

    /**
     * @copydoc Rpc::takeResult
     */
    bool Rpc::takeResult(RpcCompletion &completion) {
        if (completedCount_ == 0) {
            return false;
        }
        completion = std::move(completed_[0]);
        for (size_t index = 1; index < completedCount_; index++) {
            completed_[index - 1] = std::move(completed_[index]);
        }
        completedCount_--;
        return true;
    }

    /**
     * @copydoc Rpc::requestSelected
     */
    RpcRequest Rpc::requestSelected(const RpcMethod &method, RpcOwnedBytes &&payload, uint32_t run,
        ByteReceiver &receiver, uint16_t channel, size_t position, size_t length) {
        RpcRequest result;
        if (!receiver.receiving || length == 0 || position != receiver.received || length > receiver.total - position) {
            result.code = RpcCode::InvalidArgument;
            return result;
        }
        result = request(method, std::move(payload), run);
        if (result.code == RpcCode::Ok) {
            for (auto &call : calls_) {
                if (call.used && call.id == result.id) {
                    call.selected = &receiver;
                    call.selectedChannel = channel;
                    call.selectedPosition = position;
                    call.selectedLength = length;
                    break;
                }
            }
        }
        return result;
    }

    /**
     * @copydoc Rpc::reply
     */
    RpcCode Rpc::reply(const RpcContext &request, RpcReply &&result) {
        ControlSession session;
        session.source = request.source;
        session.generation = request.generation;
        const uint16_t channel = protocol_codec::replyChannel(request.channel);
        if (channel == 0) {
            return RpcCode::InvalidArgument;
        }
        return queueOwned(channel, result.payload, session);
    }

    /**
     * @copydoc Rpc::publish
     */
    RpcCode Rpc::publish(uint16_t channel, RpcByteView bytes, const ControlSession &session) {
        if (bytes.length > 0 && bytes.data == nullptr) {
            return RpcCode::InvalidArgument;
        }
        RpcOwnedBytes payload;
        payload.data.reset(new (std::nothrow) uint8_t[bytes.length == 0 ? 1 : bytes.length]);
        if (!payload.data) {
            return RpcCode::Busy;
        }
        if (bytes.length > 0) {
            memcpy(payload.data.get(), bytes.data, bytes.length);
        }
        payload.length = bytes.length;
        return queueOwned(channel, payload, session);
    }

    /**
     * @copydoc Rpc::subscribe
     */
    RpcSubscription Rpc::subscribe(uint16_t channel, const RpcListener &listener) {
        RpcSubscription result;
        if (transport_ == nullptr || !transport_->canUse(channel, transport_->currentSession())) {
            result.code = RpcCode::Unavailable;
            return result;
        }
        for (auto &subscription : listeners_) {
            if (subscription.id == 0) {
                result.code = transport_->watch(channel, true, transport_->currentSession());
                if (result.code != RpcCode::Ok) {
                    return result;
                }
                result.id = ++nextId_;
                subscription.id = result.id;
                subscription.channel = channel;
                subscription.listener = listener;
                subscription.session = transport_->currentSession();
                return result;
            }
        }
        result.code = RpcCode::Busy;
        return result;
    }

    /**
     * @copydoc Rpc::unsubscribe
     */
    RpcCode Rpc::unsubscribe(uint32_t id) {
        for (auto &subscription : listeners_) {
            if (subscription.id != id || id == 0) {
                continue;
            }
            const uint16_t channel = subscription.channel;
            const ControlSession session = subscription.session;
            subscription = Subscription();
            bool watched = false;
            for (const auto &other : listeners_) {
                watched = watched || (other.id != 0 && other.channel == channel);
            }
            if (!watched) {
                transport_->watch(channel, false, session);
            }
            return RpcCode::Ok;
        }
        return RpcCode::InvalidArgument;
    }

    /**
     * @copydoc Rpc::cancel
     */
    void Rpc::cancel(uint32_t run, RpcCode reason) {
        for (auto &upload : uploads_) {
            if (upload.used && upload.context.run == run) {
                upload = Upload();
            }
        }
        for (auto &call : calls_) {
            if (call.used && !call.done && call.run == run) {
                finish(call, reason);
            }
        }
    }

    /**
     * @copydoc Rpc::cancelRequest
     */
    void Rpc::cancelRequest(uint32_t id, RpcCode reason) {
        for (auto &call : calls_) {
            if (call.used && !call.done && call.id == id) {
                finish(call, reason);
                return;
            }
        }
    }

    /**
     * @copydoc Rpc::invalidate
     */
    void Rpc::invalidate(const ControlSession &session) {
        for (auto &call : calls_) {
            if (call.used && !call.done && sameSession(call.frame.session, session)) {
                finish(call, RpcCode::Unavailable);
            }
        }
        for (auto &subscription : listeners_) {
            if (subscription.id != 0 && sameSession(subscription.session, session)) {
                unsubscribe(subscription.id);
            }
        }
        // 受信と公開待ちは各取り出し時に現接続へ再照合する。古いフレームはそこで解放する。
    }

    /**
     * @copydoc Rpc::receive
     */
    void Rpc::receive(Frame &frame) {
        for (auto &call : calls_) {
            if (call.used && !call.done && call.selectedReady && frame.channel == call.selectedChannel &&
                sameSession(frame.session, call.frame.session)) {
                const RpcCode code = frame.payload.length == call.selectedLength
                    ? call.selected->append(
                          call.selectedPosition, RpcByteView(frame.payload.data.get(), frame.payload.length), now_)
                    : RpcCode::InvalidArgument;
                finish(call, code, &call.selectedAck);
                return;
            }
        }
        if (receiveRemote(frame) || receiveTransfer(frame)) {
            return;
        }
        const RpcContext receivedContext = context(frame);
        RpcByteView bytes;
        bytes.data = frame.payload.data.get();
        bytes.length = frame.payload.length;
        bool checked = false;
        for (auto &call : calls_) {
            if (!call.used || call.done || !call.started || call.reply != frame.channel ||
                !sameSession(call.frame.session, frame.session)) {
                continue;
            }
            RpcByteView request;
            request.data = call.frame.payload.data.get();
            request.length = call.frame.payload.length;
            if (protocol_codec::matchReply(call.frame.channel, request, frame.channel, bytes)) {
                const uint16_t code = protocol_codec::deviceCode(frame.channel, bytes);
                if (code == 0 && call.selected != nullptr) {
                    call.selectedAck = std::move(frame.payload);
                    call.selectedReady = true;
                    transport_->watch(call.reply, false, call.frame.session);
                    transport_->watch(call.selectedChannel, true, call.frame.session);
                }
                else {
                    finish(call, code == 0 ? RpcCode::Ok : RpcCode::Device, &frame.payload, code);
                }
                checked = true;
                break;
            }
        }
        bool interested = false;
        for (const auto &subscription : listeners_) {
            interested = interested || (subscription.id != 0 && subscription.channel == frame.channel);
        }
        if (interested) {
            // 通知の全件復号は生成したサービス入口が一度だけ行う。
            const RpcContext request = receivedContext;
            for (const auto &subscription : listeners_) {
                if (subscription.id != 0 && subscription.channel == frame.channel &&
                    sameSession(subscription.session, frame.session) && subscription.listener.receive != nullptr) {
                    subscription.listener.receive(subscription.listener.context, request, bytes);
                }
            }
        }
        else if (!checked && bindings_.dispatch != nullptr) {
            bindings_.dispatch(bindings_.context, *this, context(frame), bytes);
        }
    }

    /**
     * @copydoc Rpc::queueOwned
     */
    RpcCode Rpc::queueOwned(uint16_t channel, RpcOwnedBytes &payload, const ControlSession &session) {
        if (transport_ == nullptr || !transport_->canUse(channel, session)) {
            return RpcCode::Unavailable;
        }
        if (payload.length > transport_->maxPayload(channel, session)) {
            return RpcCode::InvalidArgument;
        }
        if (outgoingCount_ == outgoing_.size()) {
            return RpcCode::Busy;
        }
        Frame &frame = outgoing_[outgoingCount_++];
        frame.channel = channel;
        frame.session = session;
        frame.payload.data = std::move(payload.data);
        frame.payload.length = payload.length;
        payload.length = 0;
        return RpcCode::Ok;
    }

    /**
     * @copydoc Rpc::finish
     */
    void Rpc::finish(Call &call, RpcCode code, RpcOwnedBytes *payload, uint16_t deviceCode) {
        if (call.done) {
            return;
        }
        call.done = true;
        if (call.selected != nullptr) {
            transport_->watch(call.selectedChannel, false, call.frame.session);
        }
        call.deadline.cancel();
        RpcCompletion &result = completed_[completedCount_++];
        result = RpcCompletion();
        result.id = call.id;
        result.run = call.run;
        result.code = code;
        result.deviceCode = deviceCode;
        if (payload != nullptr) {
            result.payload.data = std::move(payload->data);
            result.payload.length = payload->length;
            payload->length = 0;
        }
        if (call.io == 0) {
            call = Call();
        }
    }

    /**
     * @copydoc Rpc::context
     */
    RpcContext Rpc::context(const Frame &frame) const {
        RpcContext request;
        request.source = frame.session.source;
        request.generation = frame.session.generation;
        request.channel = frame.channel;
        RpcByteView bytes;
        bytes.data = frame.payload.data.get();
        bytes.length = frame.payload.length;
        request.run = protocol_codec::frameRun(frame.channel, bytes);
        request.id = protocol_codec::frameId(frame.channel, bytes);
        request.operation = protocol_codec::frameOperation(frame.channel, bytes);
        return request;
    }
}
