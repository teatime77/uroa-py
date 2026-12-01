/**
 * @file uroa_protocol.cpp
 * @brief 対称なProtocolの公開入口を生成codecへ接続する。
 * @details バイト配置・番号・検査はprotocol_codec.generated.cppへ生成する。
 * 共有する領域・UTF-8・little endian処理はprotocol_codec_support.cpp。
 * 旧codecはplatforms/esp32/lib/protocol-legacyに保持し、機能側の移行とは分ける。
 */
#include "uroa_protocol.h"
#include "protocol_codec.generated.h"

namespace uroa {
    RpcCode Protocol::encodeRequest(uint16_t channel, const ProtocolRequest &request, ProtocolBuffer &output) {
        return protocol_codec::encodeRequest(channel, request, output);
    }

    RpcCode Protocol::decodeRequest(uint16_t channel, RpcByteView bytes, ProtocolRequest &request) {
        return protocol_codec::decodeRequest(channel, bytes, request);
    }

    RpcCode Protocol::encodeResult(uint16_t channel, const ProtocolResult &result, ProtocolBuffer &output) {
        return protocol_codec::encodeResult(channel, result, output);
    }

    RpcCode Protocol::decodeResult(uint16_t channel, RpcByteView bytes, ProtocolResult &result) {
        return protocol_codec::decodeResult(channel, bytes, result);
    }

    RpcCode Protocol::encodeNotification(uint16_t channel, const ProtocolNotification &notification, ProtocolBuffer &output) {
        return protocol_codec::encodeNotification(channel, notification, output);
    }

    RpcCode Protocol::decodeNotification(uint16_t channel, RpcByteView bytes, ProtocolNotification &notification) {
        return protocol_codec::decodeNotification(channel, bytes, notification);
    }

    RpcCode Protocol::encodeTransfer(uint16_t channel, const ProtocolTransfer &transfer, ProtocolBuffer &output) {
        return protocol_codec::encodeTransfer(channel, transfer, output);
    }

    RpcCode Protocol::decodeTransfer(uint16_t channel, RpcByteView bytes, ProtocolTransfer &transfer) {
        return protocol_codec::decodeTransfer(channel, bytes, transfer);
    }

    RpcCode Protocol::encodeValue(const ProtocolValue &value, ProtocolBuffer &output) {
        return protocol_codec::encodeValue(value, output);
    }

    RpcCode Protocol::decodeValue(RpcByteView bytes, ProtocolValue &value) {
        return protocol_codec::decodeValue(bytes, value);
    }

    RpcCode Protocol::channelInfo(uint16_t channel, ProtocolChannel &info) {
        return protocol_codec::channelInfo(channel, info);
    }

    bool Protocol::priorityStop(uint16_t channel, RpcByteView bytes) {
        return protocol_codec::priorityStop(channel, bytes);
    }

}
