/**
 * @file uroa_ble.cpp
 * @brief 生成した窓口のGATT I/Oとペアリングを実装する。
 * @details 書込みはRpcへ渡すだけ。Readコピーの所有と認証はこのdriverが担当する。
 * 通常窓口の接続と、設定窓口に必要な暗号化・MITM認証を区別する。
 */
#include "uroa_ble.h"
#include <protocol_codec.generated.h>
#include <algorithm>
#include <cstring>
#include <new>

namespace uroa {
    /**
     * @copydoc BleTransport::BleTransport
     */
    BleTransport::BleTransport() {
    }

    /**
     * @copydoc BleTransport::begin
     */
    void BleTransport::begin(const Config &config, const Callbacks &callbacks) {
        if (running_) {
            return;
        }
        config_ = config;
        callbacks_ = callbacks;
        start();
    }

    /**
     * @copydoc BleTransport::start
     */
    void BleTransport::start() {
        if (running_) {
            return;
        }
        stopping_.store(false);
        NimBLEDevice::init(config_.name.c_str());
        if (!NimBLEDevice::setMTU(config_.preferredMtu)) {
            Serial.println("BLE preferred MTU setup FAILED");
        }
        NimBLEDevice::setSecurityAuth(true, true, true);
        NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
        NimBLEDevice::setSecurityPasskey(config_.passkey);
        auto server = NimBLEDevice::createServer();
        server->setCallbacks(this, false);
        auto service = server->createService(config_.serviceUuid.c_str());
        for (uint16_t channel = 1; channel < ProtocolChannelLimits::Count; channel++) {
            ProtocolChannel info;
            if (protocol_codec::channelInfo(channel, info) != RpcCode::Ok) {
                continue;
            }
            uint32_t properties = 0;
            if (info.readable) {
                properties |= NIMBLE_PROPERTY::READ;
            }
            if (info.writable) {
                properties |= NIMBLE_PROPERTY::WRITE;
            }
            if (info.notifiable) {
                properties |= NIMBLE_PROPERTY::NOTIFY;
            }
            if (!info.requiresControl) {
                properties |= info.writable ? NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN
                                            : NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN;
            }
            const size_t capacity = std::min<size_t>(info.maximum, 512);
            channels_[channel] = service->createCharacteristic(info.bleUuid, properties, capacity);
            channels_[channel]->setCallbacks(this);
            if (info.readable || info.notifiable) {
                auto &value = published_[channel];
                value.data.reset(new (std::nothrow) uint8_t[capacity]);
                if (!value.data) {
                    Serial.println("BLE Read buffer allocation FAILED");
                    NimBLEDevice::deinit(true);
                    return;
                }
                value.capacity = capacity;
                ProtocolBuffer output(value.data.get(), capacity);
                if (protocol_codec::initialChannelValue(channel, output) == RpcCode::Ok) {
                    value.length = output.length;
                }
            }
        }
        running_ = true;
        if (callbacks_.started) {
            callbacks_.started();
        }
        service->start();
        auto advertising = NimBLEDevice::getAdvertising();
        advertising->enableScanResponse(true);
        if (!advertising->addServiceUUID(config_.serviceUuid.c_str()) || !advertising->setName(config_.name.c_str()) ||
            !advertising->start()) {
            Serial.println("BLE advertising setup FAILED");
        }
        else {
            Serial.printf("BLE advertising: %s\n", config_.name.c_str());
        }
    }

    /**
     * @copydoc BleTransport::stop
     */
    void BleTransport::stop() {
        if (!running_) {
            return;
        }
        stopping_.store(true);
        NimBLEDevice::deinit(true);
        connected.store(false);
        mtu.store(DefaultAttMtu);
        channels_.fill(nullptr);
        for (auto &value : published_) {
            value = Published();
        }
        running_ = false;
    }

    /**
     * @copydoc BleTransport::publishChannel
     */
    bool BleTransport::publishChannel(
        uint16_t channel, const uint8_t *data, size_t length, uint32_t sessionGeneration) {
        if (!running_ || stopping_.load() || channel == 0 || channel >= channels_.size() ||
            channels_[channel] == nullptr) {
            Serial.printf("BLE publish rejected: ch=%u running=%d stopping=%d\n", unsigned(channel),
                int(running_), int(stopping_.load()));
            return false;
        }
        ProtocolChannel info;
        if (protocol_codec::channelInfo(channel, info) != RpcCode::Ok || (!info.readable && !info.notifiable) ||
            length > published_[channel].capacity || (length > 0 && data == nullptr)) {
            Serial.printf("BLE publish invalid: ch=%u len=%u cap=%u\n", unsigned(channel), unsigned(length),
                unsigned(published_[channel].capacity));
            return false;
        }
        {
            std::lock_guard<std::mutex> guard(valuesMutex_);
            if (!connected.load() || generation.load() != sessionGeneration) {
                Serial.printf("BLE publish stale: ch=%u conn=%d gen=%lu req=%lu\n", unsigned(channel),
                    int(connected.load()), static_cast<unsigned long>(generation.load()),
                    static_cast<unsigned long>(sessionGeneration));
                return false;
            }
            if (length > 0) {
                memcpy(published_[channel].data.get(), data, length);
            }
            published_[channel].length = length;
        }
        if (info.notifiable && connected.load() && generation.load() == sessionGeneration) {
            const uint16_t currentMtu = mtu.load();
            if (length + NotificationHeaderLength <= currentMtu) {
                const bool sent = channels_[channel]->notify(data, length);
            }
            else {
                Serial.printf("BLE notify skipped (MTU): ch=%u len=%u mtu=%u\n", unsigned(channel), unsigned(length),
                    unsigned(currentMtu));
            }
        }
        return true;
    }

    /**
     * @copydoc BleTransport::onWrite
     */
    void BleTransport::onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer) {
        for (uint16_t channel = 1; channel < channels_.size(); channel++) {
            if (channels_[channel] != characteristic) {
                continue;
            }
            ProtocolChannel info;
            protocol_codec::channelInfo(channel, info);
            if (!info.writable || (!info.requiresControl && (!peer.isEncrypted() || !peer.isAuthenticated()))) {
                Serial.printf("BLE write rejected: ch=%u writable=%d ctrl=%d enc=%d auth=%d\n", unsigned(channel),
                    int(info.writable), int(info.requiresControl), int(peer.isEncrypted()),
                    int(peer.isAuthenticated()));
                return;
            }
            const uint16_t clear = protocol_codec::clearReplyOnWrite(channel);
            if (clear != 0) {
                std::lock_guard<std::mutex> guard(valuesMutex_);
                published_[clear].length = 0;
            }
            if (receiveFrame) {
                const auto value = characteristic->getValue();
                const uint32_t currentGeneration = generation.load();
                receiveFrame(channel, reinterpret_cast<const uint8_t *>(value.data()), value.size(), currentGeneration);
            }
            return;
        }
    }

    /**
     * @copydoc BleTransport::onRead
     */
    void BleTransport::onRead(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer) {
        for (uint16_t channel = 1; channel < channels_.size(); channel++) {
            if (channels_[channel] != characteristic) {
                continue;
            }
            ProtocolChannel info;
            protocol_codec::channelInfo(channel, info);
            if (!info.requiresControl && (!peer.isEncrypted() || !peer.isAuthenticated())) {
                Serial.printf("BLE read rejected: ch=%u enc=%d auth=%d\n", unsigned(channel),
                    int(peer.isEncrypted()), int(peer.isAuthenticated()));
                characteristic->setValue("{}");
                return;
            }
            uint8_t bytes[512];
            size_t length;
            {
                std::lock_guard<std::mutex> guard(valuesMutex_);
                length = published_[channel].length;
                if (length > 0) {
                    memcpy(bytes, published_[channel].data.get(), length);
                }
            }
            const uint32_t window = std::min<uint32_t>(512, peer.getMTU() > 3 ? peer.getMTU() - 3 : 0);
            protocol_codec::channelWindow(channel, bytes, length, window);
            characteristic->setValue(bytes, length);
            return;
        }
    }

    /**
     * @copydoc BleTransport::onSubscribe
     */
    void BleTransport::onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer, uint16_t subValue) {
        for (uint16_t channel = 1; channel < channels_.size(); channel++) {
            if (channels_[channel] != characteristic) {
                continue;
            }
            Serial.printf("BLE subscribe: ch=%u sub=%u handle=%u\n", unsigned(channel), unsigned(subValue),
                unsigned(peer.getConnHandle()));
            return;
        }
    }

    /**
     * @copydoc BleTransport::onConnect
     */
    void BleTransport::onConnect(NimBLEServer *, NimBLEConnInfo &peer) {
        mtu.store(peer.getMTU());
        {
            std::lock_guard<std::mutex> guard(valuesMutex_);
            ++generation;
            for (uint16_t channel = 1; channel < published_.size(); ++channel) {
                auto &value = published_[channel];
                if (value.data) {
                    ProtocolBuffer output(value.data.get(), value.capacity);
                    value.length =
                        protocol_codec::initialChannelValue(channel, output) == RpcCode::Ok ? output.length : 0;
                }
            }
            connected.store(true);
        }
        const uint32_t currentGeneration = generation.load();
        if (callbacks_.session) {
            callbacks_.session(true, currentGeneration);
        }
        Serial.printf("BLE connected: handle=%u mtu=%u enc=%d auth=%d bond=%d gen=%lu\n",
            unsigned(peer.getConnHandle()), unsigned(peer.getMTU()), int(peer.isEncrypted()),
            int(peer.isAuthenticated()), int(peer.isBonded()), static_cast<unsigned long>(currentGeneration));
        Serial.printf("BLE setup pairing code: %06lu\n", static_cast<unsigned long>(config_.passkey));
        if (!peer.isAuthenticated()) {
            const bool started = NimBLEDevice::startSecurity(peer.getConnHandle());
            Serial.printf("BLE pairing start: %s\n", started ? "OK" : "FAILED");
        }
    }

    /**
     * @copydoc BleTransport::onDisconnect
     */
    void BleTransport::onDisconnect(NimBLEServer *, NimBLEConnInfo &peer, int reason) {
        const bool stopping = stopping_.load();
        connected.store(false);
        mtu.store(DefaultAttMtu);
        if (stopping) {
            Serial.printf("BLE disconnected while stopping: handle=%u reason=%d\n", unsigned(peer.getConnHandle()),
                reason);
            return;
        }
        ++generation;
        if (callbacks_.session) {
            callbacks_.session(false, generation.load());
        }
        Serial.printf("BLE disconnected: handle=%u reason=%d\n", unsigned(peer.getConnHandle()), reason);
        Serial.println(
            NimBLEDevice::startAdvertising() ? "BLE advertising restarted" : "BLE advertising restart FAILED");
    }

    /**
     * @copydoc BleTransport::onAuthenticationComplete
     */
    void BleTransport::onAuthenticationComplete(NimBLEConnInfo &peer) {
        Serial.printf("BLE security: encrypted=%d authenticated=%d bonded=%d\n", peer.isEncrypted(),
            peer.isAuthenticated(), peer.isBonded());
    }

    /**
     * @copydoc BleTransport::onMTUChange
     */
    void BleTransport::onMTUChange(uint16_t value, NimBLEConnInfo &) {
        mtu.store(value);
        Serial.printf("BLE MTU=%u\n", unsigned(value));
    }
}
