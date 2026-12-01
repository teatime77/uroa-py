/**
 * @file uroa_transport.cpp
 * @brief 接続世代と窓口を照合し、一件の公開をtickで完了通知する。
 * @details 通信タスクの受信はRpcの所有待ち列へ渡す。VMと機器には触れない。
 */
#include "uroa_transport.h"
#include <Arduino.h>
#include <uroa_protocol.h>
#include <uroa_ble.h>
#include <uroa_wifi.h>
#include <algorithm>

using uroa::RpcCode;

/**
 * @copydoc ControlTransport::ControlTransport
 */
ControlTransport::ControlTransport() {
}

/**
 * @copydoc ControlTransport::begin
 */
RpcCode ControlTransport::begin(const TransportConfig &config, const TransportCallbacks &callbacks) {
    if (accepting_.load() || operationId_ != 0) {
        return RpcCode::Busy;
    }
    config_ = config;
    callbacks_ = callbacks;
    ready_ = false;
    stopping_ = false;
    if (config_.ble != nullptr) {
        config_.ble->receiveFrame = [this](uint16_t channel, const uint8_t *data, size_t length, uint32_t generation) {
            ControlSession session;
            session.source = ControlSource::Ble;
            session.generation = generation;
            if (accepting_.load() && callbacks_.received != nullptr && canUse(channel, session)) {
                uroa::RpcByteView bytes;
                bytes.data = data;
                bytes.length = length;
                callbacks_.received(callbacks_.context, channel, bytes, session);
            }
            else {
                Serial.printf("Transport BLE drop: ch=%u len=%u gen=%lu acc=%d conn=%d curGen=%lu wifi=%d bleUnavail=%d\n",
                    unsigned(channel), unsigned(length), static_cast<unsigned long>(generation),
                    int(accepting_.load()), int(config_.ble->connected.load()),
                    static_cast<unsigned long>(config_.ble->generation.load()),
                    int(config_.wifi != nullptr && config_.wifi->connected.load()),
                    int(config_.wifi != nullptr && config_.wifi->bleUnavailable()));
            }
        };
    }
    if (config_.wifi != nullptr) {
        config_.wifi->receiveFrame = [this](uint16_t channel, const uint8_t *data, size_t length, uint32_t generation) {
            ControlSession session;
            session.source = ControlSource::Wifi;
            session.generation = generation;
            if (accepting_.load() && callbacks_.received != nullptr && canUse(channel, session)) {
                uroa::RpcByteView bytes;
                bytes.data = data;
                bytes.length = length;
                callbacks_.received(callbacks_.context, channel, bytes, session);
            }
        };
    }
    accepting_.store(true);
    return RpcCode::Ok;
}

/**
 * @copydoc ControlTransport::currentSession
 */
ControlSession ControlTransport::currentSession() const {
    ControlSession session;
    if (config_.wifi != nullptr && config_.wifi->connected.load()) {
        session.source = ControlSource::Wifi;
        session.generation = config_.wifi->generation.load();
    }
    else if (config_.ble != nullptr) {
        session.generation = config_.ble->generation.load();
    }
    return session;
}

/**
 * @copydoc ControlTransport::isCurrent
 */
bool ControlTransport::isCurrent(const ControlSession &session) const {
    if (!accepting_.load()) {
        return false;
    }
    if (session.source == ControlSource::Wifi) {
        return config_.wifi != nullptr && config_.wifi->connected.load() &&
            session.generation == config_.wifi->generation.load();
    }
    return config_.ble != nullptr && config_.ble->connected.load() &&
        session.generation == config_.ble->generation.load() &&
        (config_.wifi == nullptr || (!config_.wifi->connected.load() && !config_.wifi->bleUnavailable()));
}

/**
 * @copydoc ControlTransport::canUse
 */
bool ControlTransport::canUse(uint16_t channel, const ControlSession &session) const {
    uroa::ProtocolChannel info;
    if (uroa::Protocol::channelInfo(channel, info) != RpcCode::Ok) {
        return false;
    }
    if (info.requiresControl) {
        return isCurrent(session);
    }
    // 設定窓口の暗号化・MITM認証はBLE driverが確認する。
    return accepting_.load() && session.source == ControlSource::Ble && config_.ble != nullptr &&
        config_.ble->connected.load() && session.generation == config_.ble->generation.load() &&
        (config_.wifi == nullptr || !config_.wifi->bleUnavailable());
}

/**
 * @copydoc ControlTransport::maxPayload
 */
size_t ControlTransport::maxPayload(uint16_t channel, const ControlSession &session) const {
    uroa::ProtocolChannel info;
    if (!canUse(channel, session) || uroa::Protocol::channelInfo(channel, info) != RpcCode::Ok) {
        return 0;
    }
    if (session.source == ControlSource::Wifi) {
        return info.maximum;
    }
    const size_t mtu = config_.ble->mtu.load();
    const size_t maximum = std::min(info.maximum, static_cast<size_t>(512));
    if (info.readable && !info.writable && !info.notifiable) {
        return maximum;
    }
    return std::min(maximum, mtu > 3 ? mtu - 3 : 0);
}

/**
 * @copydoc ControlTransport::send
 */
TransportOperation ControlTransport::send(uint16_t channel, uroa::RpcByteView bytes, const ControlSession &session) {
    TransportOperation operation;
    if (!canUse(channel, session)) {
        Serial.printf("Transport send unavailable: ch=%u src=%u gen=%lu\n", unsigned(channel),
            unsigned(session.source), static_cast<unsigned long>(session.generation));
        operation.code = RpcCode::Unavailable;
        return operation;
    }
    if (operationId_ != 0) {
        operation.code = RpcCode::Busy;
        return operation;
    }
    if ((bytes.length > 0 && bytes.data == nullptr) || bytes.length > maxPayload(channel, session)) {
        Serial.printf("Transport send invalid: ch=%u len=%u max=%u\n", unsigned(channel), unsigned(bytes.length),
            unsigned(maxPayload(channel, session)));
        operation.code = RpcCode::InvalidArgument;
        return operation;
    }
    const bool published = session.source == ControlSource::Wifi
        ? config_.wifi->publishChannel(channel, bytes.data, bytes.length, session.generation)
        : config_.ble->publishChannel(channel, bytes.data, bytes.length, session.generation);
    operation.id = ++nextId_;
    if (operation.id == 0) {
        operation.id = ++nextId_;
    }
    operationId_ = operation.id;
    operationSession_ = session;
    operationCode_ = published ? RpcCode::Ok : RpcCode::Unavailable;
    return operation;
}

/**
 * @copydoc ControlTransport::watch
 */
RpcCode ControlTransport::watch(uint16_t channel, bool enabled, const ControlSession &session) {
    // サーバーの受信窓口はdriver開始時に公開済み。Readやポーリングは行わない。
    return !enabled || canUse(channel, session) ? RpcCode::Ok : RpcCode::Unavailable;
}

/**
 * @copydoc ControlTransport::tick
 */
void ControlTransport::tick(uint32_t) {
    if (operationId_ != 0) {
        const uint32_t id = operationId_;
        operationId_ = 0;
        if (callbacks_.sent != nullptr) {
            callbacks_.sent(callbacks_.context, id, operationCode_, operationSession_);
        }
    }
    if (stopping_) {
        stopping_ = false;
        ready_ = false;
        if (callbacks_.changed != nullptr) {
            callbacks_.changed(callbacks_.context, TransportState::Stopped, seen_, RpcCode::Cancelled);
        }
        return;
    }
    if (!accepting_.load()) {
        return;
    }
    const ControlSession session = currentSession();
    const bool ready = isCurrent(session);
    if (ready != ready_ || session.source != seen_.source || session.generation != seen_.generation) {
        if (ready_ && callbacks_.changed != nullptr) {
            callbacks_.changed(callbacks_.context, TransportState::Disconnected, seen_, RpcCode::Unavailable);
        }
        seen_ = session;
        ready_ = ready;
        if (ready && callbacks_.changed != nullptr) {
            callbacks_.changed(callbacks_.context, TransportState::Ready, seen_, RpcCode::Ok);
        }
    }
}

/**
 * @copydoc ControlTransport::stop
 */
void ControlTransport::stop() {
    accepting_.store(false);
    stopping_ = true;
}
