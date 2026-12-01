/**
 * @file protocol_codec.generated.cpp
 * @brief protocol.protoと参照先から自動生成。編集は生成元で行う。
 */

#include "protocol_codec.generated.h"
#include "protocol_codec_support.h"
#include <cstring>
#include <cmath>

namespace uroa {
    namespace protocol_codec {
        using namespace protocol_detail;

        /**
         * @brief CommandPacketを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static CommandPacket readCommandPacket(const uint8_t *data) {
            CommandPacket value = {};
            value.version = readUnsigned(data + 0, 1);
            value.opcode = static_cast<CommandOpcode>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.channel = readUnsigned(data + 4, 1);
            value.reserved = readUnsigned(data + 5, 1);
            value.value = readUnsigned(data + 6, 2);
            value.duration = readUnsigned(data + 8, 2);
            return value;
        }

        /**
         * @brief CommandPacketの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validCommandPacket(const CommandPacket &value) {
            return value.version == 1 &&
                (static_cast<uint32_t>(value.opcode) == 0 || static_cast<uint32_t>(value.opcode) == 1 || static_cast<uint32_t>(value.opcode) == 2 || static_cast<uint32_t>(value.opcode) == 3 || static_cast<uint32_t>(value.opcode) == 4 || static_cast<uint32_t>(value.opcode) == 5 || static_cast<uint32_t>(value.opcode) == 6 || static_cast<uint32_t>(value.opcode) == 7 || static_cast<uint32_t>(value.opcode) == 8 || static_cast<uint32_t>(value.opcode) == 9 || static_cast<uint32_t>(value.opcode) == 10 || static_cast<uint32_t>(value.opcode) == 11) &&
                (static_cast<uint32_t>(value.opcode) >= 1) &&
                value.reserved == 0;
        }

        /**
         * @brief CommandPacketを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeCommandPacket(uint8_t *data, const CommandPacket &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.opcode));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 1, static_cast<uint32_t>(value.channel));
            writeUnsigned(data + 5, 1, static_cast<uint32_t>(value.reserved));
            writeUnsigned(data + 6, 2, static_cast<uint32_t>(value.value));
            writeUnsigned(data + 8, 2, static_cast<uint32_t>(value.duration));
        }

        RpcCode encodeCommandPacket(const CommandPacket &input, ProtocolBuffer &output) {
            CommandPacket value = input;
            value.version = 1;
            value.reserved = 0;
            if (!validCommandPacket(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 10);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeCommandPacket(output.data, value);
            output.length = 10;
            return RpcCode::Ok;
        }

        RpcCode decodeCommandPacket(RpcByteView bytes, CommandPacket &output) {
            if (!validView(bytes) || bytes.length != 10) {
                return RpcCode::InvalidArgument;
            }
            const CommandPacket value = readCommandPacket(bytes.data);
            if (!validCommandPacket(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief NoHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static NoHeader readNoHeader(const uint8_t *data) {
            NoHeader value = {};

            (void)data;
            return value;
        }

        /**
         * @brief NoHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validNoHeader(const NoHeader &value) {
            (void)value;
            return true;
        }

        /**
         * @brief NoHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeNoHeader(uint8_t *data, const NoHeader &value) {

            (void)data;
            (void)value;
        }

        RpcCode encodeNoHeader(const NoHeader &input, ProtocolBuffer &output) {
            NoHeader value = input;

            if (!validNoHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 0);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeNoHeader(output.data, value);
            output.length = 0;
            return RpcCode::Ok;
        }

        RpcCode decodeNoHeader(RpcByteView bytes, NoHeader &output) {
            if (!validView(bytes) || bytes.length != 0) {
                return RpcCode::InvalidArgument;
            }
            const NoHeader value = readNoHeader(bytes.data);
            if (!validNoHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DeviceTagを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DeviceTag readDeviceTag(const uint8_t *data) {
            DeviceTag value = {};
            value.deviceType = readUnsigned(data + 0, 1);
            return value;
        }

        /**
         * @brief DeviceTagの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDeviceTag(const DeviceTag &value) {
            (void)value;
            return true;
        }

        /**
         * @brief DeviceTagを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDeviceTag(uint8_t *data, const DeviceTag &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.deviceType));
        }

        RpcCode encodeDeviceTag(const DeviceTag &input, ProtocolBuffer &output) {
            DeviceTag value = input;

            if (!validDeviceTag(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 1);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDeviceTag(output.data, value);
            output.length = 1;
            return RpcCode::Ok;
        }

        RpcCode decodeDeviceTag(RpcByteView bytes, DeviceTag &output) {
            if (!validView(bytes) || bytes.length != 1) {
                return RpcCode::InvalidArgument;
            }
            const DeviceTag value = readDeviceTag(bytes.data);
            if (!validDeviceTag(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DeviceServoを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DeviceServo readDeviceServo(const uint8_t *data) {
            DeviceServo value = {};
            value.deviceType = readUnsigned(data + 0, 1);
            value.channel = readUnsigned(data + 1, 1);
            value.mode = readUnsigned(data + 2, 1);
            return value;
        }

        /**
         * @brief DeviceServoの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDeviceServo(const DeviceServo &value) {
            return (value.channel <= 15) &&
                (value.mode <= 1);
        }

        /**
         * @brief DeviceServoを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDeviceServo(uint8_t *data, const DeviceServo &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.deviceType));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.channel));
            writeUnsigned(data + 2, 1, static_cast<uint32_t>(value.mode));
        }

        RpcCode encodeDeviceServo(const DeviceServo &input, ProtocolBuffer &output) {
            DeviceServo value = input;

            if (!validDeviceServo(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 3);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDeviceServo(output.data, value);
            output.length = 3;
            return RpcCode::Ok;
        }

        RpcCode decodeDeviceServo(RpcByteView bytes, DeviceServo &output) {
            if (!validView(bytes) || bytes.length != 3) {
                return RpcCode::InvalidArgument;
            }
            const DeviceServo value = readDeviceServo(bytes.data);
            if (!validDeviceServo(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugHeader readDebugHeader(const uint8_t *data) {
            DebugHeader value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.request = readUnsigned(data + 2, 2);
            value.revision = readUnsigned(data + 4, 4);
            return value;
        }

        /**
         * @brief DebugHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugHeader(const DebugHeader &value) {
            return value.version == 2;
        }

        /**
         * @brief DebugHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugHeader(uint8_t *data, const DebugHeader &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.request));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.revision));
        }

        RpcCode encodeDebugHeader(const DebugHeader &input, ProtocolBuffer &output) {
            DebugHeader value = input;
            value.version = 2;
            if (!validDebugHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 8);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugHeader(output.data, value);
            output.length = 8;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugHeader(RpcByteView bytes, DebugHeader &output) {
            if (!validView(bytes) || bytes.length != 8) {
                return RpcCode::InvalidArgument;
            }
            const DebugHeader value = readDebugHeader(bytes.data);
            if (!validDebugHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugChunkを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugChunk readDebugChunk(const uint8_t *data) {
            DebugChunk value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.request = readUnsigned(data + 2, 2);
            value.revision = readUnsigned(data + 4, 4);
            value.stopId = readUnsigned(data + 8, 4);
            value.offset = readUnsigned(data + 12, 4);
            return value;
        }

        /**
         * @brief DebugChunkの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugChunk(const DebugChunk &value) {
            return value.version == 2;
        }

        /**
         * @brief DebugChunkを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugChunk(uint8_t *data, const DebugChunk &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.request));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.stopId));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.offset));
        }

        RpcCode encodeDebugChunk(const DebugChunk &input, ProtocolBuffer &output) {
            DebugChunk value = input;
            value.version = 2;
            if (!validDebugChunk(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 16);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugChunk(output.data, value);
            output.length = 16;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugChunk(RpcByteView bytes, DebugChunk &output) {
            if (!validView(bytes) || bytes.length != 16) {
                return RpcCode::InvalidArgument;
            }
            const DebugChunk value = readDebugChunk(bytes.data);
            if (!validDebugChunk(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugExecuteを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugExecute readDebugExecute(const uint8_t *data) {
            DebugExecute value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.request = readUnsigned(data + 2, 2);
            value.revision = readUnsigned(data + 4, 4);
            value.stopId = readUnsigned(data + 8, 4);
            return value;
        }

        /**
         * @brief DebugExecuteの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugExecute(const DebugExecute &value) {
            return value.version == 2;
        }

        /**
         * @brief DebugExecuteを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugExecute(uint8_t *data, const DebugExecute &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.request));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.stopId));
        }

        RpcCode encodeDebugExecute(const DebugExecute &input, ProtocolBuffer &output) {
            DebugExecute value = input;
            value.version = 2;
            if (!validDebugExecute(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 12);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugExecute(output.data, value);
            output.length = 12;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugExecute(RpcByteView bytes, DebugExecute &output) {
            if (!validView(bytes) || bytes.length != 12) {
                return RpcCode::InvalidArgument;
            }
            const DebugExecute value = readDebugExecute(bytes.data);
            if (!validDebugExecute(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteRequestId4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteRequestId4 readRemoteRequestId4(const uint8_t *data) {
            RemoteRequestId4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.id = readUnsigned(data + 8, 4);
            return value;
        }

        /**
         * @brief RemoteRequestId4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteRequestId4(const RemoteRequestId4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (value.id >= 1);
        }

        /**
         * @brief RemoteRequestId4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteRequestId4(uint8_t *data, const RemoteRequestId4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.id));
        }

        RpcCode encodeRemoteRequestId4(const RemoteRequestId4 &input, ProtocolBuffer &output) {
            RemoteRequestId4 value = input;
            value.version = 4;
            if (!validRemoteRequestId4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 12);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteRequestId4(output.data, value);
            output.length = 12;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteRequestId4(RpcByteView bytes, RemoteRequestId4 &output) {
            if (!validView(bytes) || bytes.length != 12) {
                return RpcCode::InvalidArgument;
            }
            const RemoteRequestId4 value = readRemoteRequestId4(bytes.data);
            if (!validRemoteRequestId4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteHeader4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteHeader4 readRemoteHeader4(const uint8_t *data) {
            RemoteHeader4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            return value;
        }

        /**
         * @brief RemoteHeader4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteHeader4(const RemoteHeader4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1);
        }

        /**
         * @brief RemoteHeader4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteHeader4(uint8_t *data, const RemoteHeader4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
        }

        RpcCode encodeRemoteHeader4(const RemoteHeader4 &input, ProtocolBuffer &output) {
            RemoteHeader4 value = input;
            value.version = 4;
            if (!validRemoteHeader4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 8);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteHeader4(output.data, value);
            output.length = 8;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteHeader4(RpcByteView bytes, RemoteHeader4 &output) {
            if (!validView(bytes) || bytes.length != 8) {
                return RpcCode::InvalidArgument;
            }
            const RemoteHeader4 value = readRemoteHeader4(bytes.data);
            if (!validRemoteHeader4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteSelect4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteSelect4 readRemoteSelect4(const uint8_t *data) {
            RemoteSelect4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.id = readUnsigned(data + 8, 4);
            value.offset = readUnsigned(data + 12, 2);
            value.length = readUnsigned(data + 14, 2);
            return value;
        }

        /**
         * @brief RemoteSelect4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteSelect4(const RemoteSelect4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (value.id >= 1) &&
                (value.offset <= 8192) &&
                (value.length <= 1024);
        }

        /**
         * @brief RemoteSelect4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteSelect4(uint8_t *data, const RemoteSelect4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.id));
            writeUnsigned(data + 12, 2, static_cast<uint32_t>(value.offset));
            writeUnsigned(data + 14, 2, static_cast<uint32_t>(value.length));
        }

        RpcCode encodeRemoteSelect4(const RemoteSelect4 &input, ProtocolBuffer &output) {
            RemoteSelect4 value = input;
            value.version = 4;
            if (!validRemoteSelect4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 16);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteSelect4(output.data, value);
            output.length = 16;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteSelect4(RpcByteView bytes, RemoteSelect4 &output) {
            if (!validView(bytes) || bytes.length != 16) {
                return RpcCode::InvalidArgument;
            }
            const RemoteSelect4 value = readRemoteSelect4(bytes.data);
            if (!validRemoteSelect4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief ProvisionFrameを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static ProvisionFrame readProvisionFrame(const uint8_t *data) {
            ProvisionFrame value = {};
            value.op = readUnsigned(data + 0, 1);
            return value;
        }

        /**
         * @brief ProvisionFrameの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validProvisionFrame(const ProvisionFrame &value) {
            (void)value;
            return true;
        }

        /**
         * @brief ProvisionFrameを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeProvisionFrame(uint8_t *data, const ProvisionFrame &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.op));
        }

        RpcCode encodeProvisionFrame(const ProvisionFrame &input, ProtocolBuffer &output) {
            ProvisionFrame value = input;

            if (!validProvisionFrame(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 1);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeProvisionFrame(output.data, value);
            output.length = 1;
            return RpcCode::Ok;
        }

        RpcCode decodeProvisionFrame(RpcByteView bytes, ProvisionFrame &output) {
            if (!validView(bytes) || bytes.length != 1) {
                return RpcCode::InvalidArgument;
            }
            const ProvisionFrame value = readProvisionFrame(bytes.data);
            if (!validProvisionFrame(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief StatusPacketを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static StatusPacket readStatusPacket(const uint8_t *data) {
            StatusPacket value = {};
            value.version = readUnsigned(data + 0, 1);
            value.code = readUnsigned(data + 1, 1);
            value.sequence = readUnsigned(data + 2, 2);
            value.flags = readUnsigned(data + 4, 1);
            value.channel = readUnsigned(data + 5, 1);
            value.current = readUnsigned(data + 6, 2);
            value.target = readUnsigned(data + 8, 2);
            value.remaining = readUnsigned(data + 10, 2);
            return value;
        }

        /**
         * @brief StatusPacketの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validStatusPacket(const StatusPacket &value) {
            return value.version == 1;
        }

        /**
         * @brief StatusPacketを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeStatusPacket(uint8_t *data, const StatusPacket &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 1, static_cast<uint32_t>(value.flags));
            writeUnsigned(data + 5, 1, static_cast<uint32_t>(value.channel));
            writeUnsigned(data + 6, 2, static_cast<uint32_t>(value.current));
            writeUnsigned(data + 8, 2, static_cast<uint32_t>(value.target));
            writeUnsigned(data + 10, 2, static_cast<uint32_t>(value.remaining));
        }

        RpcCode encodeStatusPacket(const StatusPacket &input, ProtocolBuffer &output) {
            StatusPacket value = input;
            value.version = 1;
            if (!validStatusPacket(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 12);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeStatusPacket(output.data, value);
            output.length = 12;
            return RpcCode::Ok;
        }

        RpcCode decodeStatusPacket(RpcByteView bytes, StatusPacket &output) {
            if (!validView(bytes) || bytes.length != 12) {
                return RpcCode::InvalidArgument;
            }
            const StatusPacket value = readStatusPacket(bytes.data);
            if (!validStatusPacket(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief TransferResultを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static TransferResult readTransferResult(const uint8_t *data) {
            TransferResult value = {};
            value.version = readUnsigned(data + 0, 1);
            value.code = readUnsigned(data + 1, 1);
            value.transfer = readUnsigned(data + 2, 2);
            value.frame = readUnsigned(data + 4, 2);
            value.op = readUnsigned(data + 6, 1);
            value.state = readUnsigned(data + 7, 1);
            value.received = readUnsigned(data + 8, 4);
            value.revision = readUnsigned(data + 12, 4);
            value.reserved = readUnsigned(data + 16, 4);
            return value;
        }

        /**
         * @brief TransferResultの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validTransferResult(const TransferResult &value) {
            return value.version == 3 &&
                value.reserved == 0;
        }

        /**
         * @brief TransferResultを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeTransferResult(uint8_t *data, const TransferResult &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.transfer));
            writeUnsigned(data + 4, 2, static_cast<uint32_t>(value.frame));
            writeUnsigned(data + 6, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 7, 1, static_cast<uint32_t>(value.state));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.received));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 16, 4, static_cast<uint32_t>(value.reserved));
        }

        RpcCode encodeTransferResult(const TransferResult &input, ProtocolBuffer &output) {
            TransferResult value = input;
            value.version = 3;
            value.reserved = 0;
            if (!validTransferResult(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 20);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeTransferResult(output.data, value);
            output.length = 20;
            return RpcCode::Ok;
        }

        RpcCode decodeTransferResult(RpcByteView bytes, TransferResult &output) {
            if (!validView(bytes) || bytes.length != 20) {
                return RpcCode::InvalidArgument;
            }
            const TransferResult value = readTransferResult(bytes.data);
            if (!validTransferResult(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugResultを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugResult readDebugResult(const uint8_t *data) {
            DebugResult value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.request = readUnsigned(data + 2, 2);
            value.code = readUnsigned(data + 4, 1);
            value.state = readUnsigned(data + 5, 1);
            value.reserved = readUnsigned(data + 6, 2);
            value.revision = readUnsigned(data + 8, 4);
            value.value = readUnsigned(data + 12, 4);
            value.extra = readUnsigned(data + 16, 4);
            return value;
        }

        /**
         * @brief DebugResultの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugResult(const DebugResult &value) {
            return value.version == 2 &&
                (value.state <= 5) &&
                value.reserved == 0;
        }

        /**
         * @brief DebugResultを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugResult(uint8_t *data, const DebugResult &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.request));
            writeUnsigned(data + 4, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 5, 1, static_cast<uint32_t>(value.state));
            writeUnsigned(data + 6, 2, static_cast<uint32_t>(value.reserved));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.value));
            writeUnsigned(data + 16, 4, static_cast<uint32_t>(value.extra));
        }

        RpcCode encodeDebugResult(const DebugResult &input, ProtocolBuffer &output) {
            DebugResult value = input;
            value.version = 2;
            value.reserved = 0;
            if (!validDebugResult(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 20);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugResult(output.data, value);
            output.length = 20;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugResult(RpcByteView bytes, DebugResult &output) {
            if (!validView(bytes) || bytes.length != 20) {
                return RpcCode::InvalidArgument;
            }
            const DebugResult value = readDebugResult(bytes.data);
            if (!validDebugResult(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteResult4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteResult4 readRemoteResult4(const uint8_t *data) {
            RemoteResult4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.code = static_cast<RpcCode>(readUnsigned(data + 8, 1));
            value.state = readUnsigned(data + 9, 1);
            value.received = readUnsigned(data + 10, 2);
            value.reserved = readUnsigned(data + 12, 4);
            value.extra = readUnsigned(data + 16, 4);
            return value;
        }

        /**
         * @brief RemoteResult4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteResult4(const RemoteResult4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (static_cast<uint32_t>(value.code) == 0 || static_cast<uint32_t>(value.code) == 1 || static_cast<uint32_t>(value.code) == 2 || static_cast<uint32_t>(value.code) == 3 || static_cast<uint32_t>(value.code) == 4 || static_cast<uint32_t>(value.code) == 5 || static_cast<uint32_t>(value.code) == 6 || static_cast<uint32_t>(value.code) == 7 || static_cast<uint32_t>(value.code) == 8) &&
                (value.state <= 2) &&
                (value.received <= 8192) &&
                value.reserved == 0 &&
                value.extra == 0;
        }

        /**
         * @brief RemoteResult4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteResult4(uint8_t *data, const RemoteResult4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 9, 1, static_cast<uint32_t>(value.state));
            writeUnsigned(data + 10, 2, static_cast<uint32_t>(value.received));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.reserved));
            writeUnsigned(data + 16, 4, static_cast<uint32_t>(value.extra));
        }

        RpcCode encodeRemoteResult4(const RemoteResult4 &input, ProtocolBuffer &output) {
            RemoteResult4 value = input;
            value.version = 4;
            value.reserved = 0;
            value.extra = 0;
            if (!validRemoteResult4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 20);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteResult4(output.data, value);
            output.length = 20;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteResult4(RpcByteView bytes, RemoteResult4 &output) {
            if (!validView(bytes) || bytes.length != 20) {
                return RpcCode::InvalidArgument;
            }
            const RemoteResult4 value = readRemoteResult4(bytes.data);
            if (!validRemoteResult4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief TelemetryHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static TelemetryHeader readTelemetryHeader(const uint8_t *data) {
            TelemetryHeader value = {};
            value.version = readUnsigned(data + 0, 1);
            value.flags = readUnsigned(data + 1, 1);
            value.sequence = readUnsigned(data + 2, 2);
            value.millis = readUnsigned(data + 4, 4);
            return value;
        }

        /**
         * @brief TelemetryHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validTelemetryHeader(const TelemetryHeader &value) {
            return value.version == 3;
        }

        /**
         * @brief TelemetryHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeTelemetryHeader(uint8_t *data, const TelemetryHeader &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.flags));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.millis));
        }

        RpcCode encodeTelemetryHeader(const TelemetryHeader &input, ProtocolBuffer &output) {
            TelemetryHeader value = input;
            value.version = 3;
            if (!validTelemetryHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 8);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeTelemetryHeader(output.data, value);
            output.length = 8;
            return RpcCode::Ok;
        }

        RpcCode decodeTelemetryHeader(RpcByteView bytes, TelemetryHeader &output) {
            if (!validView(bytes) || bytes.length != 8) {
                return RpcCode::InvalidArgument;
            }
            const TelemetryHeader value = readTelemetryHeader(bytes.data);
            if (!validTelemetryHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief ImuRecordを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static ImuRecord readImuRecord(const uint8_t *data) {
            ImuRecord value = {};
            value.deviceType = readUnsigned(data + 0, 1);
            value.accX = readSigned(data + 1, 2);
            value.accY = readSigned(data + 3, 2);
            value.accZ = readSigned(data + 5, 2);
            value.gyroX = readSigned(data + 7, 2);
            value.gyroY = readSigned(data + 9, 2);
            value.gyroZ = readSigned(data + 11, 2);
            return value;
        }

        /**
         * @brief ImuRecordの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validImuRecord(const ImuRecord &value) {
            (void)value;
            return true;
        }

        /**
         * @brief ImuRecordを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeImuRecord(uint8_t *data, const ImuRecord &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.deviceType));
            writeUnsigned(data + 1, 2, static_cast<uint32_t>(value.accX));
            writeUnsigned(data + 3, 2, static_cast<uint32_t>(value.accY));
            writeUnsigned(data + 5, 2, static_cast<uint32_t>(value.accZ));
            writeUnsigned(data + 7, 2, static_cast<uint32_t>(value.gyroX));
            writeUnsigned(data + 9, 2, static_cast<uint32_t>(value.gyroY));
            writeUnsigned(data + 11, 2, static_cast<uint32_t>(value.gyroZ));
        }

        RpcCode encodeImuRecord(const ImuRecord &input, ProtocolBuffer &output) {
            ImuRecord value = input;

            if (!validImuRecord(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 13);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeImuRecord(output.data, value);
            output.length = 13;
            return RpcCode::Ok;
        }

        RpcCode decodeImuRecord(RpcByteView bytes, ImuRecord &output) {
            if (!validView(bytes) || bytes.length != 13) {
                return RpcCode::InvalidArgument;
            }
            const ImuRecord value = readImuRecord(bytes.data);
            if (!validImuRecord(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DistanceRecordを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DistanceRecord readDistanceRecord(const uint8_t *data) {
            DistanceRecord value = {};
            value.deviceType = readUnsigned(data + 0, 1);
            value.distanceMm = readUnsigned(data + 1, 2);
            return value;
        }

        /**
         * @brief DistanceRecordの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDistanceRecord(const DistanceRecord &value) {
            return (value.distanceMm == 65535 || (value.distanceMm >= 20 && value.distanceMm <= 4000));
        }

        /**
         * @brief DistanceRecordを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDistanceRecord(uint8_t *data, const DistanceRecord &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.deviceType));
            writeUnsigned(data + 1, 2, static_cast<uint32_t>(value.distanceMm));
        }

        RpcCode encodeDistanceRecord(const DistanceRecord &input, ProtocolBuffer &output) {
            DistanceRecord value = input;

            if (!validDistanceRecord(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 3);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDistanceRecord(output.data, value);
            output.length = 3;
            return RpcCode::Ok;
        }

        RpcCode decodeDistanceRecord(RpcByteView bytes, DistanceRecord &output) {
            if (!validView(bytes) || bytes.length != 3) {
                return RpcCode::InvalidArgument;
            }
            const DistanceRecord value = readDistanceRecord(bytes.data);
            if (!validDistanceRecord(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugEventを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugEvent readDebugEvent(const uint8_t *data) {
            DebugEvent value = {};
            value.version = readUnsigned(data + 0, 1);
            value.state = readUnsigned(data + 1, 1);
            value.code = readUnsigned(data + 2, 1);
            value.error = readUnsigned(data + 3, 1);
            value.stopId = readUnsigned(data + 4, 4);
            value.revision = readUnsigned(data + 8, 4);
            value.size = readUnsigned(data + 12, 4);
            value.pc = readUnsigned(data + 16, 4);
            return value;
        }

        /**
         * @brief DebugEventの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugEvent(const DebugEvent &value) {
            return value.version == 3;
        }

        /**
         * @brief DebugEventを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugEvent(uint8_t *data, const DebugEvent &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.state));
            writeUnsigned(data + 2, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 3, 1, static_cast<uint32_t>(value.error));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.stopId));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.size));
            writeUnsigned(data + 16, 4, static_cast<uint32_t>(value.pc));
        }

        RpcCode encodeDebugEvent(const DebugEvent &input, ProtocolBuffer &output) {
            DebugEvent value = input;
            value.version = 3;
            if (!validDebugEvent(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 20);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugEvent(output.data, value);
            output.length = 20;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugEvent(RpcByteView bytes, DebugEvent &output) {
            if (!validView(bytes) || bytes.length != 20) {
                return RpcCode::InvalidArgument;
            }
            const DebugEvent value = readDebugEvent(bytes.data);
            if (!validDebugEvent(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteEvent4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteEvent4 readRemoteEvent4(const uint8_t *data) {
            RemoteEvent4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.kind = static_cast<RemoteKind>(readUnsigned(data + 1, 1));
            value.nonce = readUnsigned(data + 2, 4);
            value.id = readUnsigned(data + 6, 4);
            value.object = readUnsigned(data + 10, 2);
            value.method = readUnsigned(data + 12, 2);
            value.argc = readUnsigned(data + 14, 1);
            value.flags = readUnsigned(data + 15, 1);
            value.total = readUnsigned(data + 16, 2);
            value.code = static_cast<RpcCode>(readUnsigned(data + 18, 1));
            value.reserved = readUnsigned(data + 19, 1);
            return value;
        }

        /**
         * @brief RemoteEvent4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteEvent4(const RemoteEvent4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.kind) == 0 || static_cast<uint32_t>(value.kind) == 1 || static_cast<uint32_t>(value.kind) == 2) &&
                (value.argc <= 32) &&
                (value.flags <= 1) &&
                (value.total <= 8192) &&
                (static_cast<uint32_t>(value.code) == 0 || static_cast<uint32_t>(value.code) == 1 || static_cast<uint32_t>(value.code) == 2 || static_cast<uint32_t>(value.code) == 3 || static_cast<uint32_t>(value.code) == 4 || static_cast<uint32_t>(value.code) == 5 || static_cast<uint32_t>(value.code) == 6 || static_cast<uint32_t>(value.code) == 7 || static_cast<uint32_t>(value.code) == 8) &&
                value.reserved == 0;
        }

        /**
         * @brief RemoteEvent4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteEvent4(uint8_t *data, const RemoteEvent4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.kind));
            writeUnsigned(data + 2, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 6, 4, static_cast<uint32_t>(value.id));
            writeUnsigned(data + 10, 2, static_cast<uint32_t>(value.object));
            writeUnsigned(data + 12, 2, static_cast<uint32_t>(value.method));
            writeUnsigned(data + 14, 1, static_cast<uint32_t>(value.argc));
            writeUnsigned(data + 15, 1, static_cast<uint32_t>(value.flags));
            writeUnsigned(data + 16, 2, static_cast<uint32_t>(value.total));
            writeUnsigned(data + 18, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 19, 1, static_cast<uint32_t>(value.reserved));
        }

        RpcCode encodeRemoteEvent4(const RemoteEvent4 &input, ProtocolBuffer &output) {
            RemoteEvent4 value = input;
            value.version = 4;
            value.reserved = 0;
            if (!validRemoteEvent4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 20);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteEvent4(output.data, value);
            output.length = 20;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteEvent4(RpcByteView bytes, RemoteEvent4 &output) {
            if (!validView(bytes) || bytes.length != 20) {
                return RpcCode::InvalidArgument;
            }
            const RemoteEvent4 value = readRemoteEvent4(bytes.data);
            if (!validRemoteEvent4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief TransferHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static TransferHeader readTransferHeader(const uint8_t *data) {
            TransferHeader value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.transfer = readUnsigned(data + 2, 2);
            value.sequence = readUnsigned(data + 4, 2);
            value.position = readUnsigned(data + 6, 4);
            return value;
        }

        /**
         * @brief TransferHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validTransferHeader(const TransferHeader &value) {
            return value.version == 3;
        }

        /**
         * @brief TransferHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeTransferHeader(uint8_t *data, const TransferHeader &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.transfer));
            writeUnsigned(data + 4, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 6, 4, static_cast<uint32_t>(value.position));
        }

        RpcCode encodeTransferHeader(const TransferHeader &input, ProtocolBuffer &output) {
            TransferHeader value = input;
            value.version = 3;
            if (!validTransferHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 10);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeTransferHeader(output.data, value);
            output.length = 10;
            return RpcCode::Ok;
        }

        RpcCode decodeTransferHeader(RpcByteView bytes, TransferHeader &output) {
            if (!validView(bytes) || bytes.length != 10) {
                return RpcCode::InvalidArgument;
            }
            const TransferHeader value = readTransferHeader(bytes.data);
            if (!validTransferHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugBeginを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugBegin readDebugBegin(const uint8_t *data) {
            DebugBegin value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.request = readUnsigned(data + 2, 2);
            value.revision = readUnsigned(data + 4, 4);
            value.count = readUnsigned(data + 8, 4);
            return value;
        }

        /**
         * @brief DebugBeginの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugBegin(const DebugBegin &value) {
            return value.version == 2;
        }

        /**
         * @brief DebugBeginを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugBegin(uint8_t *data, const DebugBegin &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.request));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.count));
        }

        RpcCode encodeDebugBegin(const DebugBegin &input, ProtocolBuffer &output) {
            DebugBegin value = input;
            value.version = 2;
            if (!validDebugBegin(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 12);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugBegin(output.data, value);
            output.length = 12;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugBegin(RpcByteView bytes, DebugBegin &output) {
            if (!validView(bytes) || bytes.length != 12) {
                return RpcCode::InvalidArgument;
            }
            const DebugBegin value = readDebugBegin(bytes.data);
            if (!validDebugBegin(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief DebugDataを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static DebugData readDebugData(const uint8_t *data) {
            DebugData value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = readUnsigned(data + 1, 1);
            value.request = readUnsigned(data + 2, 2);
            value.revision = readUnsigned(data + 4, 4);
            value.index = readUnsigned(data + 8, 4);
            return value;
        }

        /**
         * @brief DebugDataの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validDebugData(const DebugData &value) {
            return value.version == 2;
        }

        /**
         * @brief DebugDataを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeDebugData(uint8_t *data, const DebugData &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.request));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.revision));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.index));
        }

        RpcCode encodeDebugData(const DebugData &input, ProtocolBuffer &output) {
            DebugData value = input;
            value.version = 2;
            if (!validDebugData(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 12);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeDebugData(output.data, value);
            output.length = 12;
            return RpcCode::Ok;
        }

        RpcCode decodeDebugData(RpcByteView bytes, DebugData &output) {
            if (!validView(bytes) || bytes.length != 12) {
                return RpcCode::InvalidArgument;
            }
            const DebugData value = readDebugData(bytes.data);
            if (!validDebugData(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteBegin4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteBegin4 readRemoteBegin4(const uint8_t *data) {
            RemoteBegin4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.total = readUnsigned(data + 8, 2);
            return value;
        }

        /**
         * @brief RemoteBegin4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteBegin4(const RemoteBegin4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (value.total <= 8192);
        }

        /**
         * @brief RemoteBegin4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteBegin4(uint8_t *data, const RemoteBegin4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 2, static_cast<uint32_t>(value.total));
        }

        RpcCode encodeRemoteBegin4(const RemoteBegin4 &input, ProtocolBuffer &output) {
            RemoteBegin4 value = input;
            value.version = 4;
            if (!validRemoteBegin4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 10);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteBegin4(output.data, value);
            output.length = 10;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteBegin4(RpcByteView bytes, RemoteBegin4 &output) {
            if (!validView(bytes) || bytes.length != 10) {
                return RpcCode::InvalidArgument;
            }
            const RemoteBegin4 value = readRemoteBegin4(bytes.data);
            if (!validRemoteBegin4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteData4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteData4 readRemoteData4(const uint8_t *data) {
            RemoteData4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.offset = readUnsigned(data + 8, 2);
            return value;
        }

        /**
         * @brief RemoteData4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteData4(const RemoteData4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (value.offset <= 8192);
        }

        /**
         * @brief RemoteData4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteData4(uint8_t *data, const RemoteData4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 2, static_cast<uint32_t>(value.offset));
        }

        RpcCode encodeRemoteData4(const RemoteData4 &input, ProtocolBuffer &output) {
            RemoteData4 value = input;
            value.version = 4;
            if (!validRemoteData4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 10);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteData4(output.data, value);
            output.length = 10;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteData4(RpcByteView bytes, RemoteData4 &output) {
            if (!validView(bytes) || bytes.length != 10) {
                return RpcCode::InvalidArgument;
            }
            const RemoteData4 value = readRemoteData4(bytes.data);
            if (!validRemoteData4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteReplyBegin4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteReplyBegin4 readRemoteReplyBegin4(const uint8_t *data) {
            RemoteReplyBegin4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.id = readUnsigned(data + 8, 4);
            value.code = static_cast<RpcCode>(readUnsigned(data + 12, 1));
            value.reserved = readUnsigned(data + 13, 1);
            value.total = readUnsigned(data + 14, 2);
            return value;
        }

        /**
         * @brief RemoteReplyBegin4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteReplyBegin4(const RemoteReplyBegin4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (value.id >= 1) &&
                (static_cast<uint32_t>(value.code) == 0 || static_cast<uint32_t>(value.code) == 1 || static_cast<uint32_t>(value.code) == 2 || static_cast<uint32_t>(value.code) == 3 || static_cast<uint32_t>(value.code) == 4 || static_cast<uint32_t>(value.code) == 5 || static_cast<uint32_t>(value.code) == 6 || static_cast<uint32_t>(value.code) == 7 || static_cast<uint32_t>(value.code) == 8) &&
                value.reserved == 0 &&
                (value.total <= 8192);
        }

        /**
         * @brief RemoteReplyBegin4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteReplyBegin4(uint8_t *data, const RemoteReplyBegin4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.id));
            writeUnsigned(data + 12, 1, static_cast<uint32_t>(value.code));
            writeUnsigned(data + 13, 1, static_cast<uint32_t>(value.reserved));
            writeUnsigned(data + 14, 2, static_cast<uint32_t>(value.total));
        }

        RpcCode encodeRemoteReplyBegin4(const RemoteReplyBegin4 &input, ProtocolBuffer &output) {
            RemoteReplyBegin4 value = input;
            value.version = 4;
            value.reserved = 0;
            if (!validRemoteReplyBegin4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 16);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteReplyBegin4(output.data, value);
            output.length = 16;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteReplyBegin4(RpcByteView bytes, RemoteReplyBegin4 &output) {
            if (!validView(bytes) || bytes.length != 16) {
                return RpcCode::InvalidArgument;
            }
            const RemoteReplyBegin4 value = readRemoteReplyBegin4(bytes.data);
            if (!validRemoteReplyBegin4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RemoteReplyData4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RemoteReplyData4 readRemoteReplyData4(const uint8_t *data) {
            RemoteReplyData4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.op = static_cast<RemoteOperation>(readUnsigned(data + 1, 1));
            value.sequence = readUnsigned(data + 2, 2);
            value.nonce = readUnsigned(data + 4, 4);
            value.id = readUnsigned(data + 8, 4);
            value.offset = readUnsigned(data + 12, 2);
            return value;
        }

        /**
         * @brief RemoteReplyData4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRemoteReplyData4(const RemoteReplyData4 &value) {
            return value.version == 4 &&
                (static_cast<uint32_t>(value.op) == 0 || static_cast<uint32_t>(value.op) == 1 || static_cast<uint32_t>(value.op) == 2 || static_cast<uint32_t>(value.op) == 3 || static_cast<uint32_t>(value.op) == 4 || static_cast<uint32_t>(value.op) == 5 || static_cast<uint32_t>(value.op) == 6 || static_cast<uint32_t>(value.op) == 7 || static_cast<uint32_t>(value.op) == 8 || static_cast<uint32_t>(value.op) == 9) &&
                (static_cast<uint32_t>(value.op) >= 1) &&
                (value.id >= 1) &&
                (value.offset <= 8192);
        }

        /**
         * @brief RemoteReplyData4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRemoteReplyData4(uint8_t *data, const RemoteReplyData4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.op));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.sequence));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.nonce));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.id));
            writeUnsigned(data + 12, 2, static_cast<uint32_t>(value.offset));
        }

        RpcCode encodeRemoteReplyData4(const RemoteReplyData4 &input, ProtocolBuffer &output) {
            RemoteReplyData4 value = input;
            value.version = 4;
            if (!validRemoteReplyData4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 14);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRemoteReplyData4(output.data, value);
            output.length = 14;
            return RpcCode::Ok;
        }

        RpcCode decodeRemoteReplyData4(RpcByteView bytes, RemoteReplyData4 &output) {
            if (!validView(bytes) || bytes.length != 14) {
                return RpcCode::InvalidArgument;
            }
            const RemoteReplyData4 value = readRemoteReplyData4(bytes.data);
            if (!validRemoteReplyData4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief NoneValueを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static NoneValue readNoneValue(const uint8_t *data) {
            NoneValue value = {};
            value.kind = readUnsigned(data + 0, 1);
            return value;
        }

        /**
         * @brief NoneValueの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validNoneValue(const NoneValue &value) {
            return value.kind == 0;
        }

        /**
         * @brief NoneValueを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeNoneValue(uint8_t *data, const NoneValue &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.kind));
        }

        RpcCode encodeNoneValue(const NoneValue &input, ProtocolBuffer &output) {
            NoneValue value = input;
            value.kind = 0;
            if (!validNoneValue(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 1);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeNoneValue(output.data, value);
            output.length = 1;
            return RpcCode::Ok;
        }

        RpcCode decodeNoneValue(RpcByteView bytes, NoneValue &output) {
            if (!validView(bytes) || bytes.length != 1) {
                return RpcCode::InvalidArgument;
            }
            const NoneValue value = readNoneValue(bytes.data);
            if (!validNoneValue(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief IntegerValueを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static IntegerValue readIntegerValue(const uint8_t *data) {
            IntegerValue value = {};
            value.kind = readUnsigned(data + 0, 1);
            value.value = readSigned(data + 1, 4);
            return value;
        }

        /**
         * @brief IntegerValueの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validIntegerValue(const IntegerValue &value) {
            return value.kind == 1;
        }

        /**
         * @brief IntegerValueを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeIntegerValue(uint8_t *data, const IntegerValue &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.kind));
            writeUnsigned(data + 1, 4, static_cast<uint32_t>(value.value));
        }

        RpcCode encodeIntegerValue(const IntegerValue &input, ProtocolBuffer &output) {
            IntegerValue value = input;
            value.kind = 1;
            if (!validIntegerValue(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 5);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeIntegerValue(output.data, value);
            output.length = 5;
            return RpcCode::Ok;
        }

        RpcCode decodeIntegerValue(RpcByteView bytes, IntegerValue &output) {
            if (!validView(bytes) || bytes.length != 5) {
                return RpcCode::InvalidArgument;
            }
            const IntegerValue value = readIntegerValue(bytes.data);
            if (!validIntegerValue(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief FloatValueを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static FloatValue readFloatValue(const uint8_t *data) {
            FloatValue value = {};
            value.kind = readUnsigned(data + 0, 1);
            value.value = readFloat(data + 1);
            return value;
        }

        /**
         * @brief FloatValueの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validFloatValue(const FloatValue &value) {
            return value.kind == 2 &&
                std::isfinite(value.value);
        }

        /**
         * @brief FloatValueを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeFloatValue(uint8_t *data, const FloatValue &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.kind));
            writeFloat(data + 1, value.value);
        }

        RpcCode encodeFloatValue(const FloatValue &input, ProtocolBuffer &output) {
            FloatValue value = input;
            value.kind = 2;
            if (!validFloatValue(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 5);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeFloatValue(output.data, value);
            output.length = 5;
            return RpcCode::Ok;
        }

        RpcCode decodeFloatValue(RpcByteView bytes, FloatValue &output) {
            if (!validView(bytes) || bytes.length != 5) {
                return RpcCode::InvalidArgument;
            }
            const FloatValue value = readFloatValue(bytes.data);
            if (!validFloatValue(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief StringValueを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static StringValue readStringValue(const uint8_t *data) {
            StringValue value = {};
            value.kind = readUnsigned(data + 0, 1);
            value.length = readUnsigned(data + 1, 2);
            return value;
        }

        /**
         * @brief StringValueの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validStringValue(const StringValue &value) {
            return value.kind == 3 &&
                (value.length <= 1024);
        }

        /**
         * @brief StringValueを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeStringValue(uint8_t *data, const StringValue &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.kind));
            writeUnsigned(data + 1, 2, static_cast<uint32_t>(value.length));
        }

        RpcCode encodeStringValue(const StringValue &input, ProtocolBuffer &output) {
            StringValue value = input;
            value.kind = 3;
            if (!validStringValue(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 3);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeStringValue(output.data, value);
            output.length = 3;
            return RpcCode::Ok;
        }

        RpcCode decodeStringValue(RpcByteView bytes, StringValue &output) {
            if (!validView(bytes) || bytes.length != 3) {
                return RpcCode::InvalidArgument;
            }
            const StringValue value = readStringValue(bytes.data);
            if (!validStringValue(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief ArrayValueを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static ArrayValue readArrayValue(const uint8_t *data) {
            ArrayValue value = {};
            value.kind = readUnsigned(data + 0, 1);
            value.dtype = static_cast<DataType>(readUnsigned(data + 1, 1));
            value.elements = readUnsigned(data + 2, 4);
            return value;
        }

        /**
         * @brief ArrayValueの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validArrayValue(const ArrayValue &value) {
            return value.kind == 4 &&
                (static_cast<uint32_t>(value.dtype) == 0 || static_cast<uint32_t>(value.dtype) == 1 || static_cast<uint32_t>(value.dtype) == 2) &&
                (static_cast<uint32_t>(value.dtype) >= 1);
        }

        /**
         * @brief ArrayValueを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeArrayValue(uint8_t *data, const ArrayValue &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.kind));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.dtype));
            writeUnsigned(data + 2, 4, static_cast<uint32_t>(value.elements));
        }

        RpcCode encodeArrayValue(const ArrayValue &input, ProtocolBuffer &output) {
            ArrayValue value = input;
            value.kind = 4;
            if (!validArrayValue(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 6);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeArrayValue(output.data, value);
            output.length = 6;
            return RpcCode::Ok;
        }

        RpcCode decodeArrayValue(RpcByteView bytes, ArrayValue &output) {
            if (!validView(bytes) || bytes.length != 6) {
                return RpcCode::InvalidArgument;
            }
            const ArrayValue value = readArrayValue(bytes.data);
            if (!validArrayValue(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RegistryHeader4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RegistryHeader4 readRegistryHeader4(const uint8_t *data) {
            RegistryHeader4 value = {};
            value.version = readUnsigned(data + 0, 1);
            value.count = readUnsigned(data + 1, 1);
            value.reserved = readUnsigned(data + 2, 2);
            return value;
        }

        /**
         * @brief RegistryHeader4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRegistryHeader4(const RegistryHeader4 &value) {
            return value.version == 4 &&
                (value.count <= 32) &&
                value.reserved == 0;
        }

        /**
         * @brief RegistryHeader4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRegistryHeader4(uint8_t *data, const RegistryHeader4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.count));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.reserved));
        }

        RpcCode encodeRegistryHeader4(const RegistryHeader4 &input, ProtocolBuffer &output) {
            RegistryHeader4 value = input;
            value.version = 4;
            value.reserved = 0;
            if (!validRegistryHeader4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 4);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRegistryHeader4(output.data, value);
            output.length = 4;
            return RpcCode::Ok;
        }

        RpcCode decodeRegistryHeader4(RpcByteView bytes, RegistryHeader4 &output) {
            if (!validView(bytes) || bytes.length != 4) {
                return RpcCode::InvalidArgument;
            }
            const RegistryHeader4 value = readRegistryHeader4(bytes.data);
            if (!validRegistryHeader4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RegistryRecord4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RegistryRecord4 readRegistryRecord4(const uint8_t *data) {
            RegistryRecord4 value = {};
            value.native = readUnsigned(data + 0, 2);
            value.object = readUnsigned(data + 2, 2);
            value.method = readUnsigned(data + 4, 2);
            value.classId = readUnsigned(data + 6, 2);
            value.argc = readUnsigned(data + 8, 1);
            value.flags = readUnsigned(data + 9, 1);
            value.result = static_cast<ValueTag>(readUnsigned(data + 10, 1));
            value.dtype = static_cast<DataType>(readUnsigned(data + 11, 1));
            return value;
        }

        /**
         * @brief RegistryRecord4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRegistryRecord4(const RegistryRecord4 &value) {
            return (value.object >= 1) &&
                (value.argc <= 32) &&
                (value.flags <= 1) &&
                (static_cast<uint32_t>(value.result) == 0 || static_cast<uint32_t>(value.result) == 1 || static_cast<uint32_t>(value.result) == 2 || static_cast<uint32_t>(value.result) == 3 || static_cast<uint32_t>(value.result) == 4) &&
                (static_cast<uint32_t>(value.dtype) == 0 || static_cast<uint32_t>(value.dtype) == 1 || static_cast<uint32_t>(value.dtype) == 2);
        }

        /**
         * @brief RegistryRecord4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRegistryRecord4(uint8_t *data, const RegistryRecord4 &value) {
            writeUnsigned(data + 0, 2, static_cast<uint32_t>(value.native));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.object));
            writeUnsigned(data + 4, 2, static_cast<uint32_t>(value.method));
            writeUnsigned(data + 6, 2, static_cast<uint32_t>(value.classId));
            writeUnsigned(data + 8, 1, static_cast<uint32_t>(value.argc));
            writeUnsigned(data + 9, 1, static_cast<uint32_t>(value.flags));
            writeUnsigned(data + 10, 1, static_cast<uint32_t>(value.result));
            writeUnsigned(data + 11, 1, static_cast<uint32_t>(value.dtype));
        }

        RpcCode encodeRegistryRecord4(const RegistryRecord4 &input, ProtocolBuffer &output) {
            RegistryRecord4 value = input;

            if (!validRegistryRecord4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 12);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRegistryRecord4(output.data, value);
            output.length = 12;
            return RpcCode::Ok;
        }

        RpcCode decodeRegistryRecord4(RpcByteView bytes, RegistryRecord4 &output) {
            if (!validView(bytes) || bytes.length != 12) {
                return RpcCode::InvalidArgument;
            }
            const RegistryRecord4 value = readRegistryRecord4(bytes.data);
            if (!validRegistryRecord4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief RegistryArgument4を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static RegistryArgument4 readRegistryArgument4(const uint8_t *data) {
            RegistryArgument4 value = {};
            value.type = static_cast<ValueTag>(readUnsigned(data + 0, 1));
            value.dtype = static_cast<DataType>(readUnsigned(data + 1, 1));
            return value;
        }

        /**
         * @brief RegistryArgument4の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validRegistryArgument4(const RegistryArgument4 &value) {
            return (static_cast<uint32_t>(value.type) == 0 || static_cast<uint32_t>(value.type) == 1 || static_cast<uint32_t>(value.type) == 2 || static_cast<uint32_t>(value.type) == 3 || static_cast<uint32_t>(value.type) == 4) &&
                (static_cast<uint32_t>(value.dtype) == 0 || static_cast<uint32_t>(value.dtype) == 1 || static_cast<uint32_t>(value.dtype) == 2);
        }

        /**
         * @brief RegistryArgument4を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeRegistryArgument4(uint8_t *data, const RegistryArgument4 &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.type));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.dtype));
        }

        RpcCode encodeRegistryArgument4(const RegistryArgument4 &input, ProtocolBuffer &output) {
            RegistryArgument4 value = input;

            if (!validRegistryArgument4(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 2);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeRegistryArgument4(output.data, value);
            output.length = 2;
            return RpcCode::Ok;
        }

        RpcCode decodeRegistryArgument4(RpcByteView bytes, RegistryArgument4 &output) {
            if (!validView(bytes) || bytes.length != 2) {
                return RpcCode::InvalidArgument;
            }
            const RegistryArgument4 value = readRegistryArgument4(bytes.data);
            if (!validRegistryArgument4(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief BundleHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static BundleHeader readBundleHeader(const uint8_t *data) {
            BundleHeader value = {};
            value.signature = readUnsigned(data + 0, 4);
            value.version = readUnsigned(data + 4, 2);
            value.flags = readUnsigned(data + 6, 2);
            value.length = readUnsigned(data + 8, 4);
            value.breakpoints = readUnsigned(data + 12, 4);
            value.points = readUnsigned(data + 16, 4);
            return value;
        }

        /**
         * @brief BundleHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validBundleHeader(const BundleHeader &value) {
            return value.signature == 844255317 &&
                value.version == 2;
        }

        /**
         * @brief BundleHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeBundleHeader(uint8_t *data, const BundleHeader &value) {
            writeUnsigned(data + 0, 4, static_cast<uint32_t>(value.signature));
            writeUnsigned(data + 4, 2, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 6, 2, static_cast<uint32_t>(value.flags));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.length));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.breakpoints));
            writeUnsigned(data + 16, 4, static_cast<uint32_t>(value.points));
        }

        RpcCode encodeBundleHeader(const BundleHeader &input, ProtocolBuffer &output) {
            BundleHeader value = input;
            value.signature = 844255317;
            value.version = 2;
            if (!validBundleHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 20);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeBundleHeader(output.data, value);
            output.length = 20;
            return RpcCode::Ok;
        }

        RpcCode decodeBundleHeader(RpcByteView bytes, BundleHeader &output) {
            if (!validView(bytes) || bytes.length != 20) {
                return RpcCode::InvalidArgument;
            }
            const BundleHeader value = readBundleHeader(bytes.data);
            if (!validBundleHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief SnapshotHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static SnapshotHeader readSnapshotHeader(const uint8_t *data) {
            SnapshotHeader value = {};
            value.version = readUnsigned(data + 0, 1);
            value.reason = readUnsigned(data + 1, 1);
            value.slotBytes = readUnsigned(data + 2, 2);
            value.pc = readUnsigned(data + 4, 4);
            value.bp = readUnsigned(data + 8, 4);
            value.sp = readUnsigned(data + 12, 4);
            value.globals = readUnsigned(data + 16, 4);
            value.stack = readUnsigned(data + 20, 4);
            return value;
        }

        /**
         * @brief SnapshotHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validSnapshotHeader(const SnapshotHeader &value) {
            return value.version == 6;
        }

        /**
         * @brief SnapshotHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeSnapshotHeader(uint8_t *data, const SnapshotHeader &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.version));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.reason));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.slotBytes));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.pc));
            writeUnsigned(data + 8, 4, static_cast<uint32_t>(value.bp));
            writeUnsigned(data + 12, 4, static_cast<uint32_t>(value.sp));
            writeUnsigned(data + 16, 4, static_cast<uint32_t>(value.globals));
            writeUnsigned(data + 20, 4, static_cast<uint32_t>(value.stack));
        }

        RpcCode encodeSnapshotHeader(const SnapshotHeader &input, ProtocolBuffer &output) {
            SnapshotHeader value = input;
            value.version = 6;
            if (!validSnapshotHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 24);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeSnapshotHeader(output.data, value);
            output.length = 24;
            return RpcCode::Ok;
        }

        RpcCode decodeSnapshotHeader(RpcByteView bytes, SnapshotHeader &output) {
            if (!validView(bytes) || bytes.length != 24) {
                return RpcCode::InvalidArgument;
            }
            const SnapshotHeader value = readSnapshotHeader(bytes.data);
            if (!validSnapshotHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief SnapshotValueを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static SnapshotValue readSnapshotValue(const uint8_t *data) {
            SnapshotValue value = {};
            value.tag = readUnsigned(data + 0, 1);
            value.reserved = readUnsigned(data + 1, 1);
            value.classId = readUnsigned(data + 2, 2);
            value.payload = readUnsigned(data + 4, 4);
            return value;
        }

        /**
         * @brief SnapshotValueの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validSnapshotValue(const SnapshotValue &value) {
            (void)value;
            return true;
        }

        /**
         * @brief SnapshotValueを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeSnapshotValue(uint8_t *data, const SnapshotValue &value) {
            writeUnsigned(data + 0, 1, static_cast<uint32_t>(value.tag));
            writeUnsigned(data + 1, 1, static_cast<uint32_t>(value.reserved));
            writeUnsigned(data + 2, 2, static_cast<uint32_t>(value.classId));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.payload));
        }

        RpcCode encodeSnapshotValue(const SnapshotValue &input, ProtocolBuffer &output) {
            SnapshotValue value = input;

            if (!validSnapshotValue(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 8);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeSnapshotValue(output.data, value);
            output.length = 8;
            return RpcCode::Ok;
        }

        RpcCode decodeSnapshotValue(RpcByteView bytes, SnapshotValue &output) {
            if (!validView(bytes) || bytes.length != 8) {
                return RpcCode::InvalidArgument;
            }
            const SnapshotValue value = readSnapshotValue(bytes.data);
            if (!validSnapshotValue(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief StringHeaderを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static StringHeader readStringHeader(const uint8_t *data) {
            StringHeader value = {};
            value.id = readUnsigned(data + 0, 4);
            value.length = readUnsigned(data + 4, 4);
            return value;
        }

        /**
         * @brief StringHeaderの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validStringHeader(const StringHeader &value) {
            (void)value;
            return true;
        }

        /**
         * @brief StringHeaderを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeStringHeader(uint8_t *data, const StringHeader &value) {
            writeUnsigned(data + 0, 4, static_cast<uint32_t>(value.id));
            writeUnsigned(data + 4, 4, static_cast<uint32_t>(value.length));
        }

        RpcCode encodeStringHeader(const StringHeader &input, ProtocolBuffer &output) {
            StringHeader value = input;

            if (!validStringHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 8);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeStringHeader(output.data, value);
            output.length = 8;
            return RpcCode::Ok;
        }

        RpcCode decodeStringHeader(RpcByteView bytes, StringHeader &output) {
            if (!validView(bytes) || bytes.length != 8) {
                return RpcCode::InvalidArgument;
            }
            const StringHeader value = readStringHeader(bytes.data);
            if (!validStringHeader(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief Word32を長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static Word32 readWord32(const uint8_t *data) {
            Word32 value = {};
            value.value = readUnsigned(data + 0, 4);
            return value;
        }

        /**
         * @brief Word32の固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validWord32(const Word32 &value) {
            (void)value;
            return true;
        }

        /**
         * @brief Word32を検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writeWord32(uint8_t *data, const Word32 &value) {
            writeUnsigned(data + 0, 4, static_cast<uint32_t>(value.value));
        }

        RpcCode encodeWord32(const Word32 &input, ProtocolBuffer &output) {
            Word32 value = input;

            if (!validWord32(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 4);
            if (code != RpcCode::Ok) {
                return code;
            }
            writeWord32(output.data, value);
            output.length = 4;
            return RpcCode::Ok;
        }

        RpcCode decodeWord32(RpcByteView bytes, Word32 &output) {
            if (!validView(bytes) || bytes.length != 4) {
                return RpcCode::InvalidArgument;
            }
            const Word32 value = readWord32(bytes.data);
            if (!validWord32(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief Pcを長さ確認済みの領域から読む。
         * @param data 入力位置。
         * @return 固定領域の値。
         */
        static Pc readPc(const uint8_t *data) {
            Pc value = {};
            value.value = readUnsigned(data + 0, 2);
            return value;
        }

        /**
         * @brief Pcの固定値・列挙・値域を検査する。
         * @param value 検査する値。
         * @return 有効ならtrue。
         */
        static bool validPc(const Pc &value) {
            (void)value;
            return true;
        }

        /**
         * @brief Pcを検査済みの最終領域へ書く。
         * @param data 書込み先。
         * @param value 固定領域。
         */
        static void writePc(uint8_t *data, const Pc &value) {
            writeUnsigned(data + 0, 2, static_cast<uint32_t>(value.value));
        }

        RpcCode encodePc(const Pc &input, ProtocolBuffer &output) {
            Pc value = input;

            if (!validPc(value)) {
                return RpcCode::InvalidArgument;
            }
            const RpcCode code = writable(output, 2);
            if (code != RpcCode::Ok) {
                return code;
            }
            writePc(output.data, value);
            output.length = 2;
            return RpcCode::Ok;
        }

        RpcCode decodePc(RpcByteView bytes, Pc &output) {
            if (!validView(bytes) || bytes.length != 2) {
                return RpcCode::InvalidArgument;
            }
            const Pc value = readPc(bytes.data);
            if (!validPc(value)) {
                return RpcCode::InvalidArgument;
            }
            output = value;
            return RpcCode::Ok;
        }

        /**
         * @brief 種別付きレコード列の全件を検査する。
         * @param body 長さ検査済みの借用本体。
         * @return 全件が有効ならtrue。
         */
        static bool validDeviceInfoRecords(RpcByteView body) {
            size_t offset = 0;
            size_t count = 0;
            while (offset < body.length) {
                if (++count > 20) {
                    return false;
                }
                switch (body.data[offset]) {
                    case 0: {
                        if (1 > body.length - offset || !validDeviceTag(readDeviceTag(body.data + offset))) {
                            return false;
                        }
                        offset += 1;
                        break;
                    }
                    case 1: {
                        if (1 > body.length - offset || !validDeviceTag(readDeviceTag(body.data + offset))) {
                            return false;
                        }
                        offset += 1;
                        break;
                    }
                    case 2: {
                        if (1 > body.length - offset || !validDeviceTag(readDeviceTag(body.data + offset))) {
                            return false;
                        }
                        offset += 1;
                        break;
                    }
                    case 3: {
                        if (1 > body.length - offset || !validDeviceTag(readDeviceTag(body.data + offset))) {
                            return false;
                        }
                        offset += 1;
                        break;
                    }
                    case 128: {
                        if (3 > body.length - offset || !validDeviceServo(readDeviceServo(body.data + offset))) {
                            return false;
                        }
                        offset += 3;
                        break;
                    }
                    default:
                        return false;
                }
            }
            return true;
        }

        /**
         * @brief 種別付きレコード列の全件を検査する。
         * @param body 長さ検査済みの借用本体。
         * @return 全件が有効ならtrue。
         */
        static bool validTelemetryRecords(RpcByteView body) {
            size_t offset = 0;
            size_t count = 0;
            while (offset < body.length) {
                if (++count > 20) {
                    return false;
                }
                switch (body.data[offset]) {
                    case 0: {
                        if (13 > body.length - offset || !validImuRecord(readImuRecord(body.data + offset))) {
                            return false;
                        }
                        offset += 13;
                        break;
                    }
                    case 2: {
                        if (3 > body.length - offset || !validDistanceRecord(readDistanceRecord(body.data + offset))) {
                            return false;
                        }
                        offset += 3;
                        break;
                    }
                    default:
                        return false;
                }
            }
            return true;
        }

        RpcCode encodeRequest(uint16_t channel, const ProtocolRequest &input, ProtocolBuffer &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Command) || channel == static_cast<uint16_t>(ProtocolChannelId::DeviceInfo) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) || channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig))) {
                return RpcCode::Unsupported;
            }
            const RpcByteView body = input.body;
            if (!validView(body)) {
                return RpcCode::InvalidArgument;
            }
            switch (input.kind) {
                case ProtocolRequestKind::Command: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Command)) {
                        return RpcCode::InvalidArgument;
                    }
                    CommandPacket header = input.data.command;
                    header.version = 1;
                    header.reserved = 0;
                    if (!(validCommandPacket(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeCommandPacket(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::Devices: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DeviceInfo)) {
                        return RpcCode::InvalidArgument;
                    }
                    NoHeader header = input.data.devices;

                    if (!(validNoHeader(header) &&
                            body.length <= 20 &&
                            validDeviceInfoRecords(body))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 0 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 0, body.data, body.length);
                    }
                    writeNoHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::Query: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugHeader header = input.data.query;
                    header.version = 2;
                    header.op = 4;
                    if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 4))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeDebugHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::Clear: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugHeader header = input.data.clear;
                    header.version = 2;
                    header.op = 6;
                    if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 6))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeDebugHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::Select: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugChunk header = input.data.select;
                    header.version = 2;
                    header.op = 5;
                    if (!(validDebugChunk(header) &&
                            body.length <= 0 &&
                            (header.op == 5))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 16 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 16, body.data, body.length);
                    }
                    writeDebugChunk(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::Execute: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugExecute header = input.data.execute;
                    header.version = 2;
                    if (!(validDebugExecute(header) &&
                            body.length <= 0 &&
                            (header.op == 10 || header.op == 11 || header.op == 12 || header.op == 13))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeDebugExecute(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::Acknowledge: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteRequestId4 header = input.data.acknowledge;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(4);
                    if (!(validRemoteRequestId4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 4))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeRemoteRequestId4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::End: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteHeader4 header = input.data.end;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(5);
                    if (!(validRemoteHeader4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 5))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeRemoteHeader4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::RemoteSelect: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteSelect4 header = input.data.remoteSelect;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(9);
                    if (!(validRemoteSelect4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 9))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 16 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 16, body.data, body.length);
                    }
                    writeRemoteSelect4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::WifiReset: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::WifiConfig)) {
                        return RpcCode::InvalidArgument;
                    }
                    ProvisionFrame header = input.data.wifiReset;
                    header.op = 0;
                    if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 0))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 1 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 1, body.data, body.length);
                    }
                    writeProvisionFrame(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolRequestKind::WifiCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::WifiConfig)) {
                        return RpcCode::InvalidArgument;
                    }
                    ProvisionFrame header = input.data.wifiCommit;
                    header.op = 2;
                    if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 2))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 1 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 1, body.data, body.length);
                    }
                    writeProvisionFrame(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                default:
                    return RpcCode::InvalidArgument;
            }
        }

        RpcCode decodeRequest(uint16_t channel, RpcByteView bytes, ProtocolRequest &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Command) || channel == static_cast<uint16_t>(ProtocolChannelId::DeviceInfo) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) || channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig))) {
                return RpcCode::Unsupported;
            }
            if (!validView(bytes)) {
                return RpcCode::InvalidArgument;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Command)) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const CommandPacket header = readCommandPacket(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validCommandPacket(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Command;
                result.data.command = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DeviceInfo)) {
                const NoHeader header = readNoHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 0;
                body.length = bytes.length - 0;
                if (!(validNoHeader(header) &&
                            body.length <= 20 &&
                            validDeviceInfoRecords(body))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Devices;
                result.data.devices = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 4))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const DebugHeader header = readDebugHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 4))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Query;
                result.data.query = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 6))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const DebugHeader header = readDebugHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 6))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Clear;
                result.data.clear = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 5))) {
                if (bytes.length < 16) {
                    return RpcCode::InvalidArgument;
                }
                const DebugChunk header = readDebugChunk(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 16;
                body.length = bytes.length - 16;
                if (!(validDebugChunk(header) &&
                            body.length <= 0 &&
                            (header.op == 5))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Select;
                result.data.select = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 10 || bytes.data[1] == 11 || bytes.data[1] == 12 || bytes.data[1] == 13))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const DebugExecute header = readDebugExecute(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validDebugExecute(header) &&
                            body.length <= 0 &&
                            (header.op == 10 || header.op == 11 || header.op == 12 || header.op == 13))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Execute;
                result.data.execute = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 4))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteRequestId4 header = readRemoteRequestId4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validRemoteRequestId4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 4))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::Acknowledge;
                result.data.acknowledge = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 5))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteHeader4 header = readRemoteHeader4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validRemoteHeader4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 5))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::End;
                result.data.end = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 9))) {
                if (bytes.length < 16) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteSelect4 header = readRemoteSelect4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 16;
                body.length = bytes.length - 16;
                if (!(validRemoteSelect4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 9))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::RemoteSelect;
                result.data.remoteSelect = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig) && (bytes.length > 0 && (bytes.data[0] == 0))) {
                if (bytes.length < 1) {
                    return RpcCode::InvalidArgument;
                }
                const ProvisionFrame header = readProvisionFrame(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 1;
                body.length = bytes.length - 1;
                if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 0))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::WifiReset;
                result.data.wifiReset = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig) && (bytes.length > 0 && (bytes.data[0] == 2))) {
                if (bytes.length < 1) {
                    return RpcCode::InvalidArgument;
                }
                const ProvisionFrame header = readProvisionFrame(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 1;
                body.length = bytes.length - 1;
                if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 2))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolRequest result;
                result.kind = ProtocolRequestKind::WifiCommit;
                result.data.wifiCommit = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            return RpcCode::InvalidArgument;
        }

        RpcCode encodeResult(uint16_t channel, const ProtocolResult &input, ProtocolBuffer &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Status) || channel == static_cast<uint16_t>(ProtocolChannelId::ProgramResult) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugResult) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteResult) || channel == static_cast<uint16_t>(ProtocolChannelId::WifiResult))) {
                return RpcCode::Unsupported;
            }
            const RpcByteView body = input.body;
            if (!validView(body)) {
                return RpcCode::InvalidArgument;
            }
            switch (input.kind) {
                case ProtocolResultKind::Status: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Status)) {
                        return RpcCode::InvalidArgument;
                    }
                    StatusPacket header = input.data.status;
                    header.version = 1;
                    if (!(validStatusPacket(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeStatusPacket(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolResultKind::Program: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::ProgramResult)) {
                        return RpcCode::InvalidArgument;
                    }
                    TransferResult header = input.data.program;
                    header.version = 3;
                    header.reserved = 0;
                    if (!(validTransferResult(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 20 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 20, body.data, body.length);
                    }
                    writeTransferResult(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolResultKind::Debug: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugResult)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugResult header = input.data.debug;
                    header.version = 2;
                    header.reserved = 0;
                    if (!(validDebugResult(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 20 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 20, body.data, body.length);
                    }
                    writeDebugResult(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolResultKind::Remote: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteResult)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteResult4 header = input.data.remote;
                    header.version = 4;
                    header.reserved = 0;
                    header.extra = 0;
                    if (!(validRemoteResult4(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 20 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 20, body.data, body.length);
                    }
                    writeRemoteResult4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolResultKind::Wifi: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::WifiResult)) {
                        return RpcCode::InvalidArgument;
                    }
                    NoHeader header = input.data.wifi;

                    if (!(validNoHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 512 &&
                            validUtf8(body))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 0 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 0, body.data, body.length);
                    }
                    writeNoHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                default:
                    return RpcCode::InvalidArgument;
            }
        }

        RpcCode decodeResult(uint16_t channel, RpcByteView bytes, ProtocolResult &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Status) || channel == static_cast<uint16_t>(ProtocolChannelId::ProgramResult) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugResult) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteResult) || channel == static_cast<uint16_t>(ProtocolChannelId::WifiResult))) {
                return RpcCode::Unsupported;
            }
            if (!validView(bytes)) {
                return RpcCode::InvalidArgument;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Status)) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const StatusPacket header = readStatusPacket(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validStatusPacket(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolResult result;
                result.kind = ProtocolResultKind::Status;
                result.data.status = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::ProgramResult)) {
                if (bytes.length < 20) {
                    return RpcCode::InvalidArgument;
                }
                const TransferResult header = readTransferResult(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 20;
                body.length = bytes.length - 20;
                if (!(validTransferResult(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolResult result;
                result.kind = ProtocolResultKind::Program;
                result.data.program = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugResult)) {
                if (bytes.length < 20) {
                    return RpcCode::InvalidArgument;
                }
                const DebugResult header = readDebugResult(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 20;
                body.length = bytes.length - 20;
                if (!(validDebugResult(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolResult result;
                result.kind = ProtocolResultKind::Debug;
                result.data.debug = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteResult)) {
                if (bytes.length < 20) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteResult4 header = readRemoteResult4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 20;
                body.length = bytes.length - 20;
                if (!(validRemoteResult4(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolResult result;
                result.kind = ProtocolResultKind::Remote;
                result.data.remote = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::WifiResult)) {
                const NoHeader header = readNoHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 0;
                body.length = bytes.length - 0;
                if (!(validNoHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 512 &&
                            validUtf8(body))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolResult result;
                result.kind = ProtocolResultKind::Wifi;
                result.data.wifi = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            return RpcCode::InvalidArgument;
        }

        RpcCode encodeNotification(uint16_t channel, const ProtocolNotification &input, ProtocolBuffer &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Telemetry) || channel == static_cast<uint16_t>(ProtocolChannelId::Status) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugEvent) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteEvent))) {
                return RpcCode::Unsupported;
            }
            const RpcByteView body = input.body;
            if (!validView(body)) {
                return RpcCode::InvalidArgument;
            }
            switch (input.kind) {
                case ProtocolNotificationKind::Telemetry: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Telemetry)) {
                        return RpcCode::InvalidArgument;
                    }
                    TelemetryHeader header = input.data.telemetry;
                    header.version = 3;
                    if (!(validTelemetryHeader(header) &&
                            body.length <= 260 &&
                            validTelemetryRecords(body))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeTelemetryHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolNotificationKind::Status: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Status)) {
                        return RpcCode::InvalidArgument;
                    }
                    StatusPacket header = input.data.status;
                    header.version = 1;
                    if (!(validStatusPacket(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeStatusPacket(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolNotificationKind::Debug: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugEvent)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugEvent header = input.data.debug;
                    header.version = 3;
                    if (!(validDebugEvent(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 20 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 20, body.data, body.length);
                    }
                    writeDebugEvent(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolNotificationKind::Remote: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteEvent)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteEvent4 header = input.data.remote;
                    header.version = 4;
                    header.reserved = 0;
                    if (!(validRemoteEvent4(header) &&
                            body.length <= 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 20 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 20, body.data, body.length);
                    }
                    writeRemoteEvent4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                default:
                    return RpcCode::InvalidArgument;
            }
        }

        RpcCode decodeNotification(uint16_t channel, RpcByteView bytes, ProtocolNotification &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Telemetry) || channel == static_cast<uint16_t>(ProtocolChannelId::Status) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugEvent) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteEvent))) {
                return RpcCode::Unsupported;
            }
            if (!validView(bytes)) {
                return RpcCode::InvalidArgument;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Telemetry)) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const TelemetryHeader header = readTelemetryHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validTelemetryHeader(header) &&
                            body.length <= 260 &&
                            validTelemetryRecords(body))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolNotification result;
                result.kind = ProtocolNotificationKind::Telemetry;
                result.data.telemetry = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Status)) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const StatusPacket header = readStatusPacket(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validStatusPacket(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolNotification result;
                result.kind = ProtocolNotificationKind::Status;
                result.data.status = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugEvent)) {
                if (bytes.length < 20) {
                    return RpcCode::InvalidArgument;
                }
                const DebugEvent header = readDebugEvent(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 20;
                body.length = bytes.length - 20;
                if (!(validDebugEvent(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolNotification result;
                result.kind = ProtocolNotificationKind::Debug;
                result.data.debug = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteEvent)) {
                if (bytes.length < 20) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteEvent4 header = readRemoteEvent4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 20;
                body.length = bytes.length - 20;
                if (!(validRemoteEvent4(header) &&
                            body.length <= 0)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolNotification result;
                result.kind = ProtocolNotificationKind::Remote;
                result.data.remote = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            return RpcCode::InvalidArgument;
        }

        RpcCode encodeTransfer(uint16_t channel, const ProtocolTransfer &input, ProtocolBuffer &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Program) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugData) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteData) || channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig))) {
                return RpcCode::Unsupported;
            }
            const RpcByteView body = input.body;
            if (!validView(body)) {
                return RpcCode::InvalidArgument;
            }
            switch (input.kind) {
                case ProtocolTransferKind::ProgramBegin: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Program)) {
                        return RpcCode::InvalidArgument;
                    }
                    TransferHeader header = input.data.programBegin;
                    header.version = 3;
                    header.op = 1;
                    if (input.position / 1 > 4294967295u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.position = input.position / 1;
                    if (!(validTransferHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 1) &&
                            input.position % 1 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeTransferHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::ProgramData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Program)) {
                        return RpcCode::InvalidArgument;
                    }
                    TransferHeader header = input.data.programData;
                    header.version = 3;
                    header.op = 2;
                    if (input.position / 1 > 4294967295u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.position = input.position / 1;
                    if (!(validTransferHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 1014 &&
                            (header.op == 2) &&
                            input.position % 1 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeTransferHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::ProgramCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Program)) {
                        return RpcCode::InvalidArgument;
                    }
                    TransferHeader header = input.data.programCommit;
                    header.version = 3;
                    header.op = 3;
                    if (!(validTransferHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 3))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeTransferHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::ProgramAbort: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::Program)) {
                        return RpcCode::InvalidArgument;
                    }
                    TransferHeader header = input.data.programAbort;
                    header.version = 3;
                    header.op = 4;
                    if (!(validTransferHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 4))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeTransferHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::BreakpointsBegin: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugBegin header = input.data.breakpointsBegin;
                    header.version = 2;
                    header.op = 1;
                    if (input.position / 2 > 4294967295u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.count = input.position / 2;
                    if (!(validDebugBegin(header) &&
                            body.length <= 0 &&
                            (header.op == 1) &&
                            input.position % 2 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeDebugBegin(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::BreakpointsData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugData header = input.data.breakpointsData;
                    header.version = 2;
                    header.op = 2;
                    if (input.position / 2 > 4294967295u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.index = input.position / 2;
                    if (!(validDebugData(header) &&
                            body.length >= 2 &&
                            body.length <= 8 &&
                            body.length % 2 == 0 &&
                            (header.op == 2) &&
                            input.position % 2 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeDebugData(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::BreakpointsCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugHeader header = input.data.breakpointsCommit;
                    header.version = 2;
                    header.op = 3;
                    if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 3))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeDebugHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::PointsBegin: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugBegin header = input.data.pointsBegin;
                    header.version = 2;
                    header.op = 7;
                    if (input.position / 2 > 4294967295u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.count = input.position / 2;
                    if (!(validDebugBegin(header) &&
                            body.length <= 0 &&
                            (header.op == 7) &&
                            input.position % 2 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeDebugBegin(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::PointsData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugData header = input.data.pointsData;
                    header.version = 2;
                    header.op = 8;
                    if (input.position / 2 > 4294967295u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.index = input.position / 2;
                    if (!(validDebugData(header) &&
                            body.length >= 2 &&
                            body.length <= 8 &&
                            body.length % 2 == 0 &&
                            (header.op == 8) &&
                            input.position % 2 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeDebugData(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::PointsCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    DebugHeader header = input.data.pointsCommit;
                    header.version = 2;
                    header.op = 9;
                    if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 9))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeDebugHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::SnapshotData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::DebugData)) {
                        return RpcCode::InvalidArgument;
                    }
                    NoHeader header = input.data.snapshotData;

                    if (!(validNoHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 20)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 0 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 0, body.data, body.length);
                    }
                    writeNoHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::RemoteBegin: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteBegin4 header = input.data.remoteBegin;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(1);
                    if (input.position / 1 > 65535u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.total = input.position / 1;
                    if (!(validRemoteBegin4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 1) &&
                            input.position % 1 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeRemoteBegin4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::RemoteData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteData4 header = input.data.remoteData;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(2);
                    if (input.position / 1 > 65535u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.offset = input.position / 1;
                    if (!(validRemoteData4(header) &&
                            body.length >= 1 &&
                            body.length <= 1014 &&
                            (static_cast<uint32_t>(header.op) == 2) &&
                            input.position % 1 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 10 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 10, body.data, body.length);
                    }
                    writeRemoteData4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::RemoteCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteHeader4 header = input.data.remoteCommit;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(3);
                    if (!(validRemoteHeader4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 3))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeRemoteHeader4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::RemoteAbort: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteHeader4 header = input.data.remoteAbort;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(5);
                    if (!(validRemoteHeader4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 5))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 8 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 8, body.data, body.length);
                    }
                    writeRemoteHeader4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::ResultBegin: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteReplyBegin4 header = input.data.resultBegin;
                    header.version = 4;
                    header.reserved = 0;
                    header.op = static_cast<RemoteOperation>(6);
                    if (input.position / 1 > 65535u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.total = input.position / 1;
                    if (!(validRemoteReplyBegin4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 6) &&
                            input.position % 1 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 16 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 16, body.data, body.length);
                    }
                    writeRemoteReplyBegin4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::ResultData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteReplyData4 header = input.data.resultData;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(7);
                    if (input.position / 1 > 65535u) {
                        return RpcCode::InvalidArgument;
                    }
                    header.offset = input.position / 1;
                    if (!(validRemoteReplyData4(header) &&
                            body.length >= 1 &&
                            body.length <= 1010 &&
                            (static_cast<uint32_t>(header.op) == 7) &&
                            input.position % 1 == 0)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 14 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 14, body.data, body.length);
                    }
                    writeRemoteReplyData4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::ResultCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteControl)) {
                        return RpcCode::InvalidArgument;
                    }
                    RemoteRequestId4 header = input.data.resultCommit;
                    header.version = 4;
                    header.op = static_cast<RemoteOperation>(8);
                    if (!(validRemoteRequestId4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 8))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 12 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 12, body.data, body.length);
                    }
                    writeRemoteRequestId4(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::RemoteBody: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::RemoteData)) {
                        return RpcCode::InvalidArgument;
                    }
                    NoHeader header = input.data.remoteBody;

                    if (!(validNoHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 1024)) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 0 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 0, body.data, body.length);
                    }
                    writeNoHeader(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::WifiData: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::WifiConfig)) {
                        return RpcCode::InvalidArgument;
                    }
                    ProvisionFrame header = input.data.wifiData;
                    header.op = 1;
                    if (!(validProvisionFrame(header) &&
                            body.length >= 1 &&
                            body.length <= 19 &&
                            (header.op == 1))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 1 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 1, body.data, body.length);
                    }
                    writeProvisionFrame(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::WifiBegin: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::WifiConfig)) {
                        return RpcCode::InvalidArgument;
                    }
                    ProvisionFrame header = input.data.wifiBegin;
                    header.op = 0;
                    if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 0))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 1 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 1, body.data, body.length);
                    }
                    writeProvisionFrame(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolTransferKind::WifiCommit: {
                    if (channel != static_cast<uint16_t>(ProtocolChannelId::WifiConfig)) {
                        return RpcCode::InvalidArgument;
                    }
                    ProvisionFrame header = input.data.wifiCommit;
                    header.op = 2;
                    if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 2))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 1 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 1, body.data, body.length);
                    }
                    writeProvisionFrame(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                default:
                    return RpcCode::InvalidArgument;
            }
        }

        RpcCode decodeTransfer(uint16_t channel, RpcByteView bytes, ProtocolTransfer &output) {
            if (!(channel == static_cast<uint16_t>(ProtocolChannelId::Program) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) || channel == static_cast<uint16_t>(ProtocolChannelId::DebugData) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) || channel == static_cast<uint16_t>(ProtocolChannelId::RemoteData) || channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig))) {
                return RpcCode::Unsupported;
            }
            if (!validView(bytes)) {
                return RpcCode::InvalidArgument;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Program) && (bytes.length > 1 && (bytes.data[1] == 1))) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const TransferHeader header = readTransferHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validTransferHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 1))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ProgramBegin;
                result.data.programBegin = header;
                result.body = body;
                result.position = header.position * 1;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Program) && (bytes.length > 1 && (bytes.data[1] == 2))) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const TransferHeader header = readTransferHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validTransferHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 1014 &&
                            (header.op == 2))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ProgramData;
                result.data.programData = header;
                result.body = body;
                result.position = header.position * 1;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Program) && (bytes.length > 1 && (bytes.data[1] == 3))) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const TransferHeader header = readTransferHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validTransferHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 3))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ProgramCommit;
                result.data.programCommit = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::Program) && (bytes.length > 1 && (bytes.data[1] == 4))) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const TransferHeader header = readTransferHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validTransferHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 4))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ProgramAbort;
                result.data.programAbort = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 1))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const DebugBegin header = readDebugBegin(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validDebugBegin(header) &&
                            body.length <= 0 &&
                            (header.op == 1) &&
                            header.count <= 2147483647)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::BreakpointsBegin;
                result.data.breakpointsBegin = header;
                result.body = body;
                result.position = header.count * 2;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 2))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const DebugData header = readDebugData(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validDebugData(header) &&
                            body.length >= 2 &&
                            body.length <= 8 &&
                            body.length % 2 == 0 &&
                            (header.op == 2) &&
                            header.index <= 2147483647)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::BreakpointsData;
                result.data.breakpointsData = header;
                result.body = body;
                result.position = header.index * 2;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 3))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const DebugHeader header = readDebugHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 3))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::BreakpointsCommit;
                result.data.breakpointsCommit = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 7))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const DebugBegin header = readDebugBegin(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validDebugBegin(header) &&
                            body.length <= 0 &&
                            (header.op == 7) &&
                            header.count <= 2147483647)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::PointsBegin;
                result.data.pointsBegin = header;
                result.body = body;
                result.position = header.count * 2;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 8))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const DebugData header = readDebugData(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validDebugData(header) &&
                            body.length >= 2 &&
                            body.length <= 8 &&
                            body.length % 2 == 0 &&
                            (header.op == 8) &&
                            header.index <= 2147483647)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::PointsData;
                result.data.pointsData = header;
                result.body = body;
                result.position = header.index * 2;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugControl) && (bytes.length > 1 && (bytes.data[1] == 9))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const DebugHeader header = readDebugHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validDebugHeader(header) &&
                            body.length <= 0 &&
                            (header.op == 9))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::PointsCommit;
                result.data.pointsCommit = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::DebugData)) {
                const NoHeader header = readNoHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 0;
                body.length = bytes.length - 0;
                if (!(validNoHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 20)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::SnapshotData;
                result.data.snapshotData = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 1))) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteBegin4 header = readRemoteBegin4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validRemoteBegin4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 1))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::RemoteBegin;
                result.data.remoteBegin = header;
                result.body = body;
                result.position = header.total * 1;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 2))) {
                if (bytes.length < 10) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteData4 header = readRemoteData4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 10;
                body.length = bytes.length - 10;
                if (!(validRemoteData4(header) &&
                            body.length >= 1 &&
                            body.length <= 1014 &&
                            (static_cast<uint32_t>(header.op) == 2))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::RemoteData;
                result.data.remoteData = header;
                result.body = body;
                result.position = header.offset * 1;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 3))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteHeader4 header = readRemoteHeader4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validRemoteHeader4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 3))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::RemoteCommit;
                result.data.remoteCommit = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 5))) {
                if (bytes.length < 8) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteHeader4 header = readRemoteHeader4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 8;
                body.length = bytes.length - 8;
                if (!(validRemoteHeader4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 5))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::RemoteAbort;
                result.data.remoteAbort = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 6))) {
                if (bytes.length < 16) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteReplyBegin4 header = readRemoteReplyBegin4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 16;
                body.length = bytes.length - 16;
                if (!(validRemoteReplyBegin4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 6))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ResultBegin;
                result.data.resultBegin = header;
                result.body = body;
                result.position = header.total * 1;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 7))) {
                if (bytes.length < 14) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteReplyData4 header = readRemoteReplyData4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 14;
                body.length = bytes.length - 14;
                if (!(validRemoteReplyData4(header) &&
                            body.length >= 1 &&
                            body.length <= 1010 &&
                            (static_cast<uint32_t>(header.op) == 7))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ResultData;
                result.data.resultData = header;
                result.body = body;
                result.position = header.offset * 1;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteControl) && (bytes.length > 1 && (bytes.data[1] == 8))) {
                if (bytes.length < 12) {
                    return RpcCode::InvalidArgument;
                }
                const RemoteRequestId4 header = readRemoteRequestId4(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 12;
                body.length = bytes.length - 12;
                if (!(validRemoteRequestId4(header) &&
                            body.length <= 0 &&
                            (static_cast<uint32_t>(header.op) == 8))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::ResultCommit;
                result.data.resultCommit = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::RemoteData)) {
                const NoHeader header = readNoHeader(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 0;
                body.length = bytes.length - 0;
                if (!(validNoHeader(header) &&
                            body.length >= 1 &&
                            body.length <= 1024)) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::RemoteBody;
                result.data.remoteBody = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig) && (bytes.length > 0 && (bytes.data[0] == 1))) {
                if (bytes.length < 1) {
                    return RpcCode::InvalidArgument;
                }
                const ProvisionFrame header = readProvisionFrame(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 1;
                body.length = bytes.length - 1;
                if (!(validProvisionFrame(header) &&
                            body.length >= 1 &&
                            body.length <= 19 &&
                            (header.op == 1))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::WifiData;
                result.data.wifiData = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig) && (bytes.length > 0 && (bytes.data[0] == 0))) {
                if (bytes.length < 1) {
                    return RpcCode::InvalidArgument;
                }
                const ProvisionFrame header = readProvisionFrame(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 1;
                body.length = bytes.length - 1;
                if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 0))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::WifiBegin;
                result.data.wifiBegin = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            if (channel == static_cast<uint16_t>(ProtocolChannelId::WifiConfig) && (bytes.length > 0 && (bytes.data[0] == 2))) {
                if (bytes.length < 1) {
                    return RpcCode::InvalidArgument;
                }
                const ProvisionFrame header = readProvisionFrame(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 1;
                body.length = bytes.length - 1;
                if (!(validProvisionFrame(header) &&
                            body.length <= 0 &&
                            (header.op == 2))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolTransfer result;
                result.kind = ProtocolTransferKind::WifiCommit;
                result.data.wifiCommit = header;
                result.body = body;
                result.position = 0;
                output = result;
                return RpcCode::Ok;
            }
            return RpcCode::InvalidArgument;
        }

        RpcCode encodeValue(const ProtocolValue &input, ProtocolBuffer &output) {
            const RpcByteView body = input.body;
            if (!validView(body)) {
                return RpcCode::InvalidArgument;
            }
            switch (input.kind) {
                case ProtocolValueKind::None: {
                    NoneValue header = input.data.none;
                    header.kind = 0;
                    if (!(validNoneValue(header) &&
                            body.length <= 0 &&
                            (header.kind == 0))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 1 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 1, body.data, body.length);
                    }
                    writeNoneValue(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolValueKind::Integer: {
                    IntegerValue header = input.data.integer;
                    header.kind = 1;
                    if (!(validIntegerValue(header) &&
                            body.length <= 0 &&
                            (header.kind == 1))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 5 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 5, body.data, body.length);
                    }
                    writeIntegerValue(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolValueKind::Real: {
                    FloatValue header = input.data.real;
                    header.kind = 2;
                    if (!(validFloatValue(header) &&
                            body.length <= 0 &&
                            (header.kind == 2))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 5 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 5, body.data, body.length);
                    }
                    writeFloatValue(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolValueKind::Text: {
                    StringValue header = input.data.text;
                    header.kind = 3;
                    header.length = body.length;
                    if (!(validStringValue(header) &&
                            body.length <= 1024 &&
                            (header.kind == 3) &&
                            header.length == body.length &&
                            validUtf8(body))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 3 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 3, body.data, body.length);
                    }
                    writeStringValue(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                case ProtocolValueKind::Array: {
                    ArrayValue header = input.data.array;
                    header.kind = 4;
                    header.elements = body.length / (static_cast<uint32_t>(header.dtype) == 2 ? 4 : 1);
                    if (!(validArrayValue(header) &&
                            body.length <= 8186 &&
                            (header.kind == 4) &&
                            ((static_cast<uint32_t>(header.dtype) == 1 && header.elements == body.length) || (static_cast<uint32_t>(header.dtype) == 2 && body.length % 4 == 0 && header.elements == body.length / 4 && finiteArray(body))))) {
                        return RpcCode::InvalidArgument;
                    }
                    const size_t length = 6 + body.length;
                    const RpcCode code = writable(output, length);
                    if (code != RpcCode::Ok) {
                        return code;
                    }
                    if (body.length > 0) {
                        memmove(output.data + 6, body.data, body.length);
                    }
                    writeArrayValue(output.data, header);
                    output.length = length;
                    return RpcCode::Ok;
                }
                default:
                    return RpcCode::InvalidArgument;
            }
        }

        RpcCode decodeValue(RpcByteView bytes, ProtocolValue &output) {
            if (!validView(bytes)) {
                return RpcCode::InvalidArgument;
            }
            if ((bytes.length > 0 && (bytes.data[0] == 0))) {
                if (bytes.length < 1) {
                    return RpcCode::InvalidArgument;
                }
                const NoneValue header = readNoneValue(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 1;
                body.length = bytes.length - 1;
                if (!(validNoneValue(header) &&
                            body.length <= 0 &&
                            (header.kind == 0))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolValue result;
                result.kind = ProtocolValueKind::None;
                result.data.none = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if ((bytes.length > 0 && (bytes.data[0] == 1))) {
                if (bytes.length < 5) {
                    return RpcCode::InvalidArgument;
                }
                const IntegerValue header = readIntegerValue(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 5;
                body.length = bytes.length - 5;
                if (!(validIntegerValue(header) &&
                            body.length <= 0 &&
                            (header.kind == 1))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolValue result;
                result.kind = ProtocolValueKind::Integer;
                result.data.integer = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if ((bytes.length > 0 && (bytes.data[0] == 2))) {
                if (bytes.length < 5) {
                    return RpcCode::InvalidArgument;
                }
                const FloatValue header = readFloatValue(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 5;
                body.length = bytes.length - 5;
                if (!(validFloatValue(header) &&
                            body.length <= 0 &&
                            (header.kind == 2))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolValue result;
                result.kind = ProtocolValueKind::Real;
                result.data.real = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if ((bytes.length > 0 && (bytes.data[0] == 3))) {
                if (bytes.length < 3) {
                    return RpcCode::InvalidArgument;
                }
                const StringValue header = readStringValue(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 3;
                body.length = bytes.length - 3;
                if (!(validStringValue(header) &&
                            body.length <= 1024 &&
                            (header.kind == 3) &&
                            header.length == body.length &&
                            validUtf8(body))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolValue result;
                result.kind = ProtocolValueKind::Text;
                result.data.text = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            if ((bytes.length > 0 && (bytes.data[0] == 4))) {
                if (bytes.length < 6) {
                    return RpcCode::InvalidArgument;
                }
                const ArrayValue header = readArrayValue(bytes.data);
                RpcByteView body;
                body.data = bytes.data == nullptr ? nullptr : bytes.data + 6;
                body.length = bytes.length - 6;
                if (!(validArrayValue(header) &&
                            body.length <= 8186 &&
                            (header.kind == 4) &&
                            ((static_cast<uint32_t>(header.dtype) == 1 && header.elements == body.length) || (static_cast<uint32_t>(header.dtype) == 2 && body.length % 4 == 0 && header.elements == body.length / 4 && finiteArray(body))))) {
                    return RpcCode::InvalidArgument;
                }
                ProtocolValue result;
                result.kind = ProtocolValueKind::Array;
                result.data.array = header;
                result.body = body;
                output = result;
                return RpcCode::Ok;
            }
            return RpcCode::InvalidArgument;
        }

        uint16_t eventChannel(RpcByteView bytes) {
            if (bytes.data != nullptr && bytes.length > 0 && bytes.data[0] == 3) {
                return 2;
            }
            if (bytes.data != nullptr && bytes.length > 0 && bytes.data[0] == 1) {
                return 3;
            }
            return 0;
        }

        RpcCode channelInfo(uint16_t channel, ProtocolChannel &output) {
            ProtocolChannel value;
            switch (channel) {
                case 1:
                    value.id = 1;
                    value.maximum = 10;
                    value.requiresControl = true;
                    value.bleUuid = "f3641401-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = false;
                    value.writable = true;
                    value.notifiable = false;
                    value.httpPath = "/command";
                    value.httpMethod = "POST";
                    value.socketOperation = "command";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 2:
                    value.id = 2;
                    value.maximum = 268;
                    value.requiresControl = true;
                    value.bleUuid = "f3641402-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = true;
                    value.httpPath = "/events";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = true;
                    break;
                case 3:
                    value.id = 3;
                    value.maximum = 12;
                    value.requiresControl = true;
                    value.bleUuid = "f3641403-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = true;
                    value.httpPath = "/events";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 4:
                    value.id = 4;
                    value.maximum = 20;
                    value.requiresControl = false;
                    value.bleUuid = "f3641404-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = false;
                    value.writable = true;
                    value.notifiable = false;
                    value.httpPath = "";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 5:
                    value.id = 5;
                    value.maximum = 512;
                    value.requiresControl = false;
                    value.bleUuid = "f3641405-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 6:
                    value.id = 6;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f3641406-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = false;
                    value.writable = true;
                    value.notifiable = false;
                    value.httpPath = "/device-info";
                    value.httpMethod = "POST";
                    value.socketOperation = "device-info";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 7:
                    value.id = 7;
                    value.maximum = 1024;
                    value.requiresControl = true;
                    value.bleUuid = "f3641407-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = false;
                    value.writable = true;
                    value.notifiable = false;
                    value.httpPath = "/bytecode";
                    value.httpMethod = "POST";
                    value.socketOperation = "bytecode";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 8:
                    value.id = 8;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f3641408-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "/bytecode-result";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 9:
                    value.id = 9;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f3641409-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = false;
                    value.writable = true;
                    value.notifiable = false;
                    value.httpPath = "/debug-control";
                    value.httpMethod = "POST";
                    value.socketOperation = "debug-control";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 10:
                    value.id = 10;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f364140a-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "/debug-result";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 11:
                    value.id = 11;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f364140b-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = true;
                    value.httpPath = "/debug-event";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 12:
                    value.id = 12;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f364140c-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "/debug-data";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 13:
                    value.id = 13;
                    value.maximum = 1024;
                    value.requiresControl = true;
                    value.bleUuid = "f364140d-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = false;
                    value.writable = true;
                    value.notifiable = false;
                    value.httpPath = "/rpc-control";
                    value.httpMethod = "POST";
                    value.socketOperation = "rpc-control";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                case 14:
                    value.id = 14;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f364140e-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "/rpc-result";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 15:
                    value.id = 15;
                    value.maximum = 20;
                    value.requiresControl = true;
                    value.bleUuid = "f364140f-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "/rpc-event";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 100;
                    value.latest = false;
                    break;
                case 16:
                    value.id = 16;
                    value.maximum = 1024;
                    value.requiresControl = true;
                    value.bleUuid = "f3641410-00b0-4240-ba50-05ca45bf8abc";
                    value.readable = true;
                    value.writable = false;
                    value.notifiable = false;
                    value.httpPath = "/rpc-data";
                    value.httpMethod = "GET";
                    value.socketOperation = "";
                    value.pollMs = 0;
                    value.latest = false;
                    break;
                default:
                    return RpcCode::Unsupported;
            }
            output = value;
            return RpcCode::Ok;
        }

        bool priorityStop(uint16_t channel, RpcByteView bytes) {
            return channel == static_cast<uint16_t>(ProtocolChannelId::Command) && validView(bytes) && bytes.length == 10 &&
                bytes.data[0] == 1 && (bytes.data[1] == 3 || bytes.data[1] == 11);
        }

        uint16_t methodChannel(uint16_t service, uint16_t method) {
            if (service == 0) {
                return method;
            }
            if (service == 2 && method == 2) {
                return 1;
            }
            if (service == 2 && method == 3) {
                return 1;
            }
            if (service == 3 && method == 1) {
                return 1;
            }
            if (service == 3 && method == 2) {
                return 1;
            }
            if (service == 3 && method == 3) {
                return 1;
            }
            if (service == 3 && method == 4) {
                return 1;
            }
            if (service == 3 && method == 5) {
                return 1;
            }
            if (service == 4 && method == 2) {
                return 1;
            }
            if (service == 4 && method == 3) {
                return 1;
            }
            if (service == 11 && method == 1) {
                return 1;
            }
            if (service == 2 && method == 1) {
                return 6;
            }
            if (service == 4 && method == 1) {
                return 7;
            }
            if (service == 5 && method == 1) {
                return 9;
            }
            if (service == 5 && method == 2) {
                return 9;
            }
            if (service == 5 && method == 3) {
                return 9;
            }
            if (service == 6 && method == 3) {
                return 4;
            }
            if (service == 6 && method == 4) {
                return 4;
            }
            if (service == 6 && method == 5) {
                return 4;
            }
            if (service == 6 && method == 6) {
                return 4;
            }
            if (service == 9 && method == 1) {
                return 13;
            }
            if (service == 9 && method == 3) {
                return 13;
            }
            if (service == 9 && method == 4) {
                return 13;
            }
            return 0;
        }

        uint16_t replyChannel(uint16_t channel) {
            switch (channel) {
                case 1:
                    return 3;
                case 4:
                    return 5;
                case 7:
                    return 8;
                case 9:
                    return 10;
                case 13:
                    return 14;
                default:
                    return 0;
            }
        }

        bool isPriority(uint16_t channel, RpcByteView bytes) {
            if (channel != 1 || bytes.data == nullptr || bytes.length != 10 || bytes.data[0] != 1) {
                return false;
            }
            const uint8_t op = bytes.data[1];
            return op == 3 || op == 11;
        }

        uint32_t frameId(uint16_t channel, RpcByteView bytes) {
            if (bytes.data == nullptr) {
                return 0;
            }
            switch (channel) {
                case 1:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 3:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 7:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 8:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 9:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 10:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 13:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 14:
                    return bytes.length >= 4 ? readUnsigned(bytes.data + 2, 2) : 0;
                case 15:
                    return bytes.length >= 10 ? readUnsigned(bytes.data + 6, 4) : 0;
                default:
                    return 0;
            }
        }

        uint32_t frameRun(uint16_t channel, RpcByteView bytes) {
            if (bytes.data == nullptr) {
                return 0;
            }
            switch (channel) {
                case 13:
                    return bytes.length >= 8 ? readUnsigned(bytes.data + 4, 4) : 0;
                case 14:
                    return bytes.length >= 8 ? readUnsigned(bytes.data + 4, 4) : 0;
                case 15:
                    return bytes.length >= 6 ? readUnsigned(bytes.data + 2, 4) : 0;
                default:
                    return 0;
            }
        }

        uint32_t frameOperation(uint16_t channel, RpcByteView bytes) {
            if (bytes.data == nullptr) {
                return 0;
            }
            switch (channel) {
                case 1:
                    return bytes.length >= 2 ? readUnsigned(bytes.data + 1, 1) : 0;
                case 4:
                    return bytes.length >= 1 ? readUnsigned(bytes.data + 0, 1) : 0;
                case 7:
                    return bytes.length >= 2 ? readUnsigned(bytes.data + 1, 1) : 0;
                case 8:
                    return bytes.length >= 7 ? readUnsigned(bytes.data + 6, 1) : 0;
                case 9:
                    return bytes.length >= 2 ? readUnsigned(bytes.data + 1, 1) : 0;
                case 10:
                    return bytes.length >= 2 ? readUnsigned(bytes.data + 1, 1) : 0;
                case 13:
                    return bytes.length >= 2 ? readUnsigned(bytes.data + 1, 1) : 0;
                case 14:
                    return bytes.length >= 2 ? readUnsigned(bytes.data + 1, 1) : 0;
                default:
                    return 0;
            }
        }

        void assignRequestId(uint16_t channel, uint8_t *bytes, size_t length, uint32_t id) {
            switch (channel) {
                case 1:
                    if (length >= 4 && readUnsigned(bytes + 2, 2) == 0) {
                        writeUnsigned(bytes + 2, 2, id % 65535u == 0 ? 1 : id % 65535u);
                    }
                    break;
                case 7:
                    if (length >= 4 && readUnsigned(bytes + 2, 2) == 0) {
                        writeUnsigned(bytes + 2, 2, id % 65535u == 0 ? 1 : id % 65535u);
                    }
                    break;
                case 9:
                    if (length >= 4 && readUnsigned(bytes + 2, 2) == 0) {
                        writeUnsigned(bytes + 2, 2, id % 65535u == 0 ? 1 : id % 65535u);
                    }
                    break;
                case 13:
                    if (length >= 4 && readUnsigned(bytes + 2, 2) == 0) {
                        writeUnsigned(bytes + 2, 2, id % 65535u == 0 ? 1 : id % 65535u);
                    }
                    break;
            }
        }

        bool matchReply(uint16_t channel, RpcByteView bytes, uint16_t receivedChannel, RpcByteView received) {
            ProtocolResult packet;
            if (decodeResult(receivedChannel, received, packet) != RpcCode::Ok) {
                return false;
            }
            if (channel == 1 && receivedChannel == 3 && bytes.length >= 10) {
                const CommandPacket request = readCommandPacket(bytes.data);
                const StatusPacket &response = packet.data.status;
                return (request.sequence == response.sequence) && (response.code != 0 || (request.sequence == response.sequence));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 4)) {
                const DebugHeader request = readDebugHeader(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision)));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 6)) {
                const DebugHeader request = readDebugHeader(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision)));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 16 && (readUnsigned(bytes.data + 1, 1) == 5)) {
                const DebugChunk request = readDebugChunk(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && request.offset == response.value && (request.revision == 0 || request.revision == response.revision)));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 10 || readUnsigned(bytes.data + 1, 1) == 11 || readUnsigned(bytes.data + 1, 1) == 12 || readUnsigned(bytes.data + 1, 1) == 13)) {
                const DebugExecute request = readDebugExecute(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && request.stopId == response.value && (request.revision == 0 || request.revision == response.revision)));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 4)) {
                const RemoteRequestId4 request = readRemoteRequestId4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 5)) {
                const RemoteHeader4 request = readRemoteHeader4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 16 && (readUnsigned(bytes.data + 1, 1) == 9)) {
                const RemoteSelect4 request = readRemoteSelect4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce && request.offset == response.received));
            }
            if (channel == 4 && receivedChannel == 5 && bytes.length >= 1 && (readUnsigned(bytes.data + 0, 1) == 0)) {
                
                
                return ((true));
            }
            if (channel == 4 && receivedChannel == 5 && bytes.length >= 1 && (readUnsigned(bytes.data + 0, 1) == 2)) {
                
                
                return ((true));
            }
            if (channel == 7 && receivedChannel == 8 && bytes.length >= 10 && (readUnsigned(bytes.data + 1, 1) == 1)) {
                const TransferHeader request = readTransferHeader(bytes.data);
                const TransferResult &response = packet.data.program;
                return (request.transfer == response.transfer && request.op == response.op) && (response.code != 0 || (request.transfer == response.transfer && request.op == response.op && response.received == 0));
            }
            if (channel == 7 && receivedChannel == 8 && bytes.length >= 10 && (readUnsigned(bytes.data + 1, 1) == 2)) {
                const TransferHeader request = readTransferHeader(bytes.data);
                const TransferResult &response = packet.data.program;
                return (request.transfer == response.transfer && request.op == response.op) && (response.code != 0 || (request.transfer == response.transfer && request.op == response.op && response.received == request.position + (bytes.length - 10) / 1));
            }
            if (channel == 7 && receivedChannel == 8 && bytes.length >= 10 && (readUnsigned(bytes.data + 1, 1) == 3)) {
                const TransferHeader request = readTransferHeader(bytes.data);
                const TransferResult &response = packet.data.program;
                return (request.transfer == response.transfer && request.op == response.op) && (response.code != 0 || (request.transfer == response.transfer && request.op == response.op && (response.state == 2 || response.state == 4) && response.revision > 0));
            }
            if (channel == 7 && receivedChannel == 8 && bytes.length >= 10 && (readUnsigned(bytes.data + 1, 1) == 4)) {
                const TransferHeader request = readTransferHeader(bytes.data);
                const TransferResult &response = packet.data.program;
                return (request.transfer == response.transfer && request.op == response.op) && (response.code != 0 || (request.transfer == response.transfer && request.op == response.op));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 1)) {
                const DebugBegin request = readDebugBegin(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision) && response.value == 0));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 2)) {
                const DebugData request = readDebugData(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision) && response.value == request.index + (bytes.length - 12) / 2));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 3)) {
                const DebugHeader request = readDebugHeader(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision)));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 7)) {
                const DebugBegin request = readDebugBegin(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision) && response.value == 0));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 8)) {
                const DebugData request = readDebugData(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision) && response.value == request.index + (bytes.length - 12) / 2));
            }
            if (channel == 9 && receivedChannel == 10 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 9)) {
                const DebugHeader request = readDebugHeader(bytes.data);
                const DebugResult &response = packet.data.debug;
                return (request.request == response.request && request.op == response.op) && (response.code != 0 || (request.request == response.request && request.op == response.op && (request.revision == 0 || request.revision == response.revision)));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 10 && (readUnsigned(bytes.data + 1, 1) == 1)) {
                const RemoteBegin4 request = readRemoteBegin4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce && response.received == 0));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 10 && (readUnsigned(bytes.data + 1, 1) == 2)) {
                const RemoteData4 request = readRemoteData4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce && response.received == request.offset + (bytes.length - 10) / 1));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 3)) {
                const RemoteHeader4 request = readRemoteHeader4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 8 && (readUnsigned(bytes.data + 1, 1) == 5)) {
                const RemoteHeader4 request = readRemoteHeader4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 16 && (readUnsigned(bytes.data + 1, 1) == 6)) {
                const RemoteReplyBegin4 request = readRemoteReplyBegin4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce && response.received == 0));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 14 && (readUnsigned(bytes.data + 1, 1) == 7)) {
                const RemoteReplyData4 request = readRemoteReplyData4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce && response.received == request.offset + (bytes.length - 14) / 1));
            }
            if (channel == 13 && receivedChannel == 14 && bytes.length >= 12 && (readUnsigned(bytes.data + 1, 1) == 8)) {
                const RemoteRequestId4 request = readRemoteRequestId4(bytes.data);
                const RemoteResult4 &response = packet.data.remote;
                return (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce) && (static_cast<uint32_t>(response.code) != 0 || (request.sequence == response.sequence && request.op == response.op && request.nonce == response.nonce));
            }
            if (channel == 4 && receivedChannel == 5 && bytes.length >= 1 && (readUnsigned(bytes.data + 0, 1) == 1)) {
                
                
                return ((true));
            }
            if (channel == 4 && receivedChannel == 5 && bytes.length >= 1 && (readUnsigned(bytes.data + 0, 1) == 0)) {
                
                
                return ((true));
            }
            if (channel == 4 && receivedChannel == 5 && bytes.length >= 1 && (readUnsigned(bytes.data + 0, 1) == 2)) {
                
                
                return ((true));
            }
            return false;
        }

        uint16_t deviceCode(uint16_t channel, RpcByteView bytes) {
            switch (channel) {
                case 3:
                    return readUnsigned(bytes.data + 1, 1);
                case 8:
                    return readUnsigned(bytes.data + 1, 1);
                case 10:
                    return readUnsigned(bytes.data + 4, 1);
                case 14:
                    return readUnsigned(bytes.data + 8, 1);
                default:
                    return 0;
            }
        }

        RpcCode initialChannelValue(uint16_t channel, ProtocolBuffer &output) {
            switch (channel) {
                case 2: {
                    TelemetryHeader value = {};
                    value.version = 3;
                    value.flags = 0;
                    value.sequence = 0;
                    value.millis = 0;
                    return encodeTelemetryHeader(value, output);
                }
                case 3: {
                    StatusPacket value = {};
                    value.version = 1;
                    value.code = 0;
                    value.sequence = 0;
                    value.flags = 0;
                    value.channel = 0;
                    value.current = 0;
                    value.target = 0;
                    value.remaining = 0;
                    return encodeStatusPacket(value, output);
                }
                case 5: {
                    NoHeader value = {};

                    return encodeNoHeader(value, output);
                }
                case 8: {
                    TransferResult value = {};
                    value.version = 3;
                    value.code = 0;
                    value.transfer = 0;
                    value.frame = 0;
                    value.op = 0;
                    value.state = 0;
                    value.received = 0;
                    value.revision = 0;
                    value.reserved = 0;
                    return encodeTransferResult(value, output);
                }
                case 10: {
                    DebugResult value = {};
                    value.version = 2;
                    value.op = 0;
                    value.request = 0;
                    value.code = 0;
                    value.state = 0;
                    value.reserved = 0;
                    value.revision = 0;
                    value.value = 0;
                    value.extra = 0;
                    return encodeDebugResult(value, output);
                }
                case 11: {
                    DebugEvent value = {};
                    value.version = 3;
                    value.state = 0;
                    value.code = 0;
                    value.error = 0;
                    value.stopId = 0;
                    value.revision = 0;
                    value.size = 0;
                    value.pc = 0;
                    return encodeDebugEvent(value, output);
                }
                case 12: {
                    NoHeader value = {};

                    return encodeNoHeader(value, output);
                }
                case 14: {
                    RemoteResult4 value = {};
                    value.version = 4;
                    value.op = static_cast<RemoteOperation>(1);
                    value.sequence = 0;
                    value.nonce = 0;
                    value.code = static_cast<RpcCode>(0);
                    value.state = 0;
                    value.received = 0;
                    value.reserved = 0;
                    value.extra = 0;
                    return encodeRemoteResult4(value, output);
                }
                case 15: {
                    RemoteEvent4 value = {};
                    value.version = 4;
                    value.kind = static_cast<RemoteKind>(0);
                    value.nonce = 0;
                    value.id = 0;
                    value.object = 0;
                    value.method = 0;
                    value.argc = 0;
                    value.flags = 0;
                    value.total = 0;
                    value.code = static_cast<RpcCode>(0);
                    value.reserved = 0;
                    return encodeRemoteEvent4(value, output);
                }
                case 16: {
                    NoHeader value = {};

                    return encodeNoHeader(value, output);
                }
                default:
                    return RpcCode::Unsupported;
            }
        }

        void channelWindow(uint16_t channel, uint8_t *bytes, size_t length, uint32_t maximum) {
            switch (channel) {
                case 8:
                    if (length >= 6) {
                        writeUnsigned(bytes + 4, 2, maximum);
                    }
                    break;
            }
        }

        uint16_t clearReplyOnWrite(uint16_t channel) {
            switch (channel) {
                case 4:
                    return 5;
                default:
                    return 0;
            }
        }

        bool transferPlan(const ProtocolTransfer &packet, TransferPlan &plan) {
            switch (packet.kind) {
                case ProtocolTransferKind::ProgramBegin:
                    plan.group = static_cast<TransferGroup>(1);
                    plan.phase = static_cast<TransferPhase>(1);
                    plan.key = packet.data.programBegin.transfer;
                    plan.maximum = 270357;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::ProgramData:
                    plan.group = static_cast<TransferGroup>(1);
                    plan.phase = static_cast<TransferPhase>(2);
                    plan.key = packet.data.programData.transfer;
                    plan.maximum = 270357;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::ProgramCommit:
                    plan.group = static_cast<TransferGroup>(1);
                    plan.phase = static_cast<TransferPhase>(3);
                    plan.key = packet.data.programCommit.transfer;
                    plan.maximum = 270357;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::ProgramAbort:
                    plan.group = static_cast<TransferGroup>(1);
                    plan.phase = static_cast<TransferPhase>(4);
                    plan.key = packet.data.programAbort.transfer;
                    plan.maximum = 270357;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::BreakpointsBegin:
                    plan.group = static_cast<TransferGroup>(2);
                    plan.phase = static_cast<TransferPhase>(1);
                    plan.key = packet.data.breakpointsBegin.request;
                    plan.maximum = 8192;
                    plan.revision = packet.data.breakpointsBegin.revision;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::BreakpointsData:
                    plan.group = static_cast<TransferGroup>(2);
                    plan.phase = static_cast<TransferPhase>(2);
                    plan.key = packet.data.breakpointsData.request;
                    plan.maximum = 8192;
                    plan.revision = packet.data.breakpointsData.revision;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::BreakpointsCommit:
                    plan.group = static_cast<TransferGroup>(2);
                    plan.phase = static_cast<TransferPhase>(3);
                    plan.key = packet.data.breakpointsCommit.request;
                    plan.maximum = 8192;
                    plan.revision = packet.data.breakpointsCommit.revision;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::PointsBegin:
                    plan.group = static_cast<TransferGroup>(3);
                    plan.phase = static_cast<TransferPhase>(1);
                    plan.key = packet.data.pointsBegin.request;
                    plan.maximum = 131072;
                    plan.revision = packet.data.pointsBegin.revision;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::PointsData:
                    plan.group = static_cast<TransferGroup>(3);
                    plan.phase = static_cast<TransferPhase>(2);
                    plan.key = packet.data.pointsData.request;
                    plan.maximum = 131072;
                    plan.revision = packet.data.pointsData.revision;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::PointsCommit:
                    plan.group = static_cast<TransferGroup>(3);
                    plan.phase = static_cast<TransferPhase>(3);
                    plan.key = packet.data.pointsCommit.request;
                    plan.maximum = 131072;
                    plan.revision = packet.data.pointsCommit.revision;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::RemoteBegin:
                    plan.group = static_cast<TransferGroup>(4);
                    plan.phase = static_cast<TransferPhase>(1);
                    plan.key = packet.data.remoteBegin.nonce;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::RemoteData:
                    plan.group = static_cast<TransferGroup>(4);
                    plan.phase = static_cast<TransferPhase>(2);
                    plan.key = packet.data.remoteData.nonce;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::RemoteCommit:
                    plan.group = static_cast<TransferGroup>(4);
                    plan.phase = static_cast<TransferPhase>(3);
                    plan.key = packet.data.remoteCommit.nonce;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::RemoteAbort:
                    plan.group = static_cast<TransferGroup>(4);
                    plan.phase = static_cast<TransferPhase>(4);
                    plan.key = packet.data.remoteAbort.nonce;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::ResultBegin:
                    plan.group = static_cast<TransferGroup>(5);
                    plan.phase = static_cast<TransferPhase>(1);
                    plan.key = packet.data.resultBegin.id;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(packet.data.resultBegin.code);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::ResultData:
                    plan.group = static_cast<TransferGroup>(5);
                    plan.phase = static_cast<TransferPhase>(2);
                    plan.key = packet.data.resultData.id;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = false;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::ResultCommit:
                    plan.group = static_cast<TransferGroup>(5);
                    plan.phase = static_cast<TransferPhase>(3);
                    plan.key = packet.data.resultCommit.id;
                    plan.maximum = 8192;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = false;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = false;
                    return true;
                case ProtocolTransferKind::WifiData:
                    plan.group = static_cast<TransferGroup>(6);
                    plan.phase = static_cast<TransferPhase>(2);
                    plan.key = 0;
                    plan.maximum = 383;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = true;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = true;
                    return true;
                case ProtocolTransferKind::WifiBegin:
                    plan.group = static_cast<TransferGroup>(6);
                    plan.phase = static_cast<TransferPhase>(1);
                    plan.key = 0;
                    plan.maximum = 383;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = true;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = true;
                    return true;
                case ProtocolTransferKind::WifiCommit:
                    plan.group = static_cast<TransferGroup>(6);
                    plan.phase = static_cast<TransferPhase>(3);
                    plan.key = 0;
                    plan.maximum = 383;
                    plan.revision = 0;
                    plan.code = static_cast<RpcCode>(0);
                    plan.unknownLength = true;
                    plan.implicitPosition = true;
                    plan.finalReplyOnly = true;
                    return true;
                default:
                    return false;
            }
        }

        uint16_t methodTransfer(uint16_t service, uint16_t method) {
            if (service == 4 && method == 1) {
                return 1;
            }
            if (service == 5 && method == 1) {
                return 2;
            }
            if (service == 6 && method == 3) {
                return 6;
            }
            if (service == 6 && method == 4) {
                return 6;
            }
            if (service == 6 && method == 5) {
                return 6;
            }
            if (service == 6 && method == 6) {
                return 6;
            }
            if (service == 9 && method == 1) {
                return 4;
            }
            return 0;
        }

        uint32_t transferMaximum(uint16_t group) {
            switch (group) {
                case 1:
                    return 270357;
                case 2:
                    return 8192;
                case 3:
                    return 131072;
                case 4:
                    return 8192;
                case 5:
                    return 8192;
                case 6:
                    return 383;
                default:
                    return 0;
            }
        }

        bool transferFinalReplyOnly(uint16_t group) {
            switch (group) {
                case 1:
                    return false;
                case 2:
                    return false;
                case 3:
                    return false;
                case 4:
                    return false;
                case 5:
                    return false;
                case 6:
                    return true;
                default:
                    return false;
            }
        }

        uint32_t transferHeaderLength(uint16_t group) {
            switch (group) {
                case 1:
                    return 10;
                case 2:
                    return 12;
                case 3:
                    return 12;
                case 4:
                    return 10;
                case 5:
                    return 16;
                case 6:
                    return 1;
                default:
                    return 0;
            }
        }

        uint32_t transferChannel(uint16_t group) {
            switch (group) {
                case 1:
                    return 7;
                case 2:
                    return 9;
                case 3:
                    return 9;
                case 4:
                    return 13;
                case 5:
                    return 13;
                case 6:
                    return 4;
                default:
                    return 0;
            }
        }

        uint32_t transferChunkLength(uint16_t group, uint32_t maximum) {
            switch (group) {
                case 1:
                    return maximum > 10 ? (maximum - 10 < 1014 ? maximum - 10 : 1014) / 1 * 1 : 0;
                case 2:
                    return maximum > 12 ? (maximum - 12 < 8 ? maximum - 12 : 8) / 2 * 2 : 0;
                case 3:
                    return maximum > 12 ? (maximum - 12 < 8 ? maximum - 12 : 8) / 2 * 2 : 0;
                case 4:
                    return maximum > 10 ? (maximum - 10 < 1014 ? maximum - 10 : 1014) / 1 * 1 : 0;
                case 5:
                    return maximum > 14 ? (maximum - 14 < 1010 ? maximum - 14 : 1010) / 1 * 1 : 0;
                case 6:
                    return maximum > 1 ? (maximum - 1 < 19 ? maximum - 1 : 19) / 1 * 1 : 0;
                default:
                    return 0;
            }
        }

        RpcCode encodeTransferPhase(uint16_t group, uint16_t phase, RpcByteView seed, uint32_t position, RpcByteView body, uint16_t sequence, ProtocolBuffer &output) {
            switch (group * 16 + phase) {
                case 17: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const TransferHeader seedValue = readTransferHeader(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ProgramBegin;
                    packet.data.programBegin.version = seedValue.version;
                    packet.data.programBegin.op = seedValue.op;
                    packet.data.programBegin.transfer = seedValue.transfer;
                    packet.data.programBegin.sequence = sequence;
                    packet.data.programBegin.position = seedValue.position;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(7, packet, output);
                }
                case 18: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const TransferHeader seedValue = readTransferHeader(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ProgramData;
                    packet.data.programData.version = seedValue.version;
                    packet.data.programData.op = seedValue.op;
                    packet.data.programData.transfer = seedValue.transfer;
                    packet.data.programData.sequence = sequence;
                    packet.data.programData.position = seedValue.position;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(7, packet, output);
                }
                case 19: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const TransferHeader seedValue = readTransferHeader(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ProgramCommit;
                    packet.data.programCommit.version = seedValue.version;
                    packet.data.programCommit.op = seedValue.op;
                    packet.data.programCommit.transfer = seedValue.transfer;
                    packet.data.programCommit.sequence = sequence;
                    packet.data.programCommit.position = 0;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(7, packet, output);
                }
                case 20: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const TransferHeader seedValue = readTransferHeader(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ProgramAbort;
                    packet.data.programAbort.version = seedValue.version;
                    packet.data.programAbort.op = seedValue.op;
                    packet.data.programAbort.transfer = seedValue.transfer;
                    packet.data.programAbort.sequence = sequence;
                    packet.data.programAbort.position = 0;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(7, packet, output);
                }
                case 33: {
                    if (seed.length < 12) {
                        return RpcCode::InvalidArgument;
                    }
                    const DebugBegin seedValue = readDebugBegin(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::BreakpointsBegin;
                    packet.data.breakpointsBegin.version = seedValue.version;
                    packet.data.breakpointsBegin.op = seedValue.op;
                    packet.data.breakpointsBegin.request = seedValue.request;
                    packet.data.breakpointsBegin.revision = seedValue.revision;
                    packet.data.breakpointsBegin.count = seedValue.count;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(9, packet, output);
                }
                case 34: {
                    if (seed.length < 12) {
                        return RpcCode::InvalidArgument;
                    }
                    const DebugBegin seedValue = readDebugBegin(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::BreakpointsData;
                    packet.data.breakpointsData.version = seedValue.version;
                    packet.data.breakpointsData.op = seedValue.op;
                    packet.data.breakpointsData.request = seedValue.request;
                    packet.data.breakpointsData.revision = seedValue.revision;
                    packet.data.breakpointsData.index = 0;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(9, packet, output);
                }
                case 35: {
                    if (seed.length < 12) {
                        return RpcCode::InvalidArgument;
                    }
                    const DebugBegin seedValue = readDebugBegin(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::BreakpointsCommit;
                    packet.data.breakpointsCommit.version = seedValue.version;
                    packet.data.breakpointsCommit.op = seedValue.op;
                    packet.data.breakpointsCommit.request = seedValue.request;
                    packet.data.breakpointsCommit.revision = seedValue.revision;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(9, packet, output);
                }
                case 49: {
                    if (seed.length < 12) {
                        return RpcCode::InvalidArgument;
                    }
                    const DebugBegin seedValue = readDebugBegin(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::PointsBegin;
                    packet.data.pointsBegin.version = seedValue.version;
                    packet.data.pointsBegin.op = seedValue.op;
                    packet.data.pointsBegin.request = seedValue.request;
                    packet.data.pointsBegin.revision = seedValue.revision;
                    packet.data.pointsBegin.count = seedValue.count;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(9, packet, output);
                }
                case 50: {
                    if (seed.length < 12) {
                        return RpcCode::InvalidArgument;
                    }
                    const DebugBegin seedValue = readDebugBegin(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::PointsData;
                    packet.data.pointsData.version = seedValue.version;
                    packet.data.pointsData.op = seedValue.op;
                    packet.data.pointsData.request = seedValue.request;
                    packet.data.pointsData.revision = seedValue.revision;
                    packet.data.pointsData.index = 0;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(9, packet, output);
                }
                case 51: {
                    if (seed.length < 12) {
                        return RpcCode::InvalidArgument;
                    }
                    const DebugBegin seedValue = readDebugBegin(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::PointsCommit;
                    packet.data.pointsCommit.version = seedValue.version;
                    packet.data.pointsCommit.op = seedValue.op;
                    packet.data.pointsCommit.request = seedValue.request;
                    packet.data.pointsCommit.revision = seedValue.revision;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(9, packet, output);
                }
                case 65: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteBegin4 seedValue = readRemoteBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::RemoteBegin;
                    packet.data.remoteBegin.version = seedValue.version;
                    packet.data.remoteBegin.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.remoteBegin.sequence = sequence;
                    packet.data.remoteBegin.nonce = seedValue.nonce;
                    packet.data.remoteBegin.total = seedValue.total;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 66: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteBegin4 seedValue = readRemoteBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::RemoteData;
                    packet.data.remoteData.version = seedValue.version;
                    packet.data.remoteData.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.remoteData.sequence = sequence;
                    packet.data.remoteData.nonce = seedValue.nonce;
                    packet.data.remoteData.offset = 0;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 67: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteBegin4 seedValue = readRemoteBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::RemoteCommit;
                    packet.data.remoteCommit.version = seedValue.version;
                    packet.data.remoteCommit.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.remoteCommit.sequence = sequence;
                    packet.data.remoteCommit.nonce = seedValue.nonce;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 68: {
                    if (seed.length < 10) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteBegin4 seedValue = readRemoteBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::RemoteAbort;
                    packet.data.remoteAbort.version = seedValue.version;
                    packet.data.remoteAbort.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.remoteAbort.sequence = sequence;
                    packet.data.remoteAbort.nonce = seedValue.nonce;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 81: {
                    if (seed.length < 16) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteReplyBegin4 seedValue = readRemoteReplyBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ResultBegin;
                    packet.data.resultBegin.version = seedValue.version;
                    packet.data.resultBegin.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.resultBegin.sequence = sequence;
                    packet.data.resultBegin.nonce = seedValue.nonce;
                    packet.data.resultBegin.id = seedValue.id;
                    packet.data.resultBegin.code = static_cast<RpcCode>(seedValue.code);
                    packet.data.resultBegin.reserved = seedValue.reserved;
                    packet.data.resultBegin.total = seedValue.total;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 82: {
                    if (seed.length < 16) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteReplyBegin4 seedValue = readRemoteReplyBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ResultData;
                    packet.data.resultData.version = seedValue.version;
                    packet.data.resultData.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.resultData.sequence = sequence;
                    packet.data.resultData.nonce = seedValue.nonce;
                    packet.data.resultData.id = seedValue.id;
                    packet.data.resultData.offset = 0;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 83: {
                    if (seed.length < 16) {
                        return RpcCode::InvalidArgument;
                    }
                    const RemoteReplyBegin4 seedValue = readRemoteReplyBegin4(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::ResultCommit;
                    packet.data.resultCommit.version = seedValue.version;
                    packet.data.resultCommit.op = static_cast<RemoteOperation>(seedValue.op);
                    packet.data.resultCommit.sequence = sequence;
                    packet.data.resultCommit.nonce = seedValue.nonce;
                    packet.data.resultCommit.id = seedValue.id;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(13, packet, output);
                }
                case 98: {
                    if (seed.length < 1) {
                        return RpcCode::InvalidArgument;
                    }
                    const ProvisionFrame seedValue = readProvisionFrame(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::WifiData;
                    packet.data.wifiData.op = seedValue.op;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(4, packet, output);
                }
                case 97: {
                    if (seed.length < 1) {
                        return RpcCode::InvalidArgument;
                    }
                    const ProvisionFrame seedValue = readProvisionFrame(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::WifiBegin;
                    packet.data.wifiBegin.op = seedValue.op;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(4, packet, output);
                }
                case 99: {
                    if (seed.length < 1) {
                        return RpcCode::InvalidArgument;
                    }
                    const ProvisionFrame seedValue = readProvisionFrame(seed.data);
                    ProtocolTransfer packet;
                    packet.kind = ProtocolTransferKind::WifiCommit;
                    packet.data.wifiCommit.op = seedValue.op;
                    packet.body = body;
                    packet.position = position;
                    return encodeTransfer(4, packet, output);
                }
                default:
                    return RpcCode::Unsupported;
            }
        }

        RpcCode encodeTransferReceipt(const TransferReceipt &receipt, ProtocolBuffer &output) {
            ProtocolResult packet;
            switch (receipt.channel) {
                case 1:
                    packet.kind = ProtocolResultKind::Status;
                    packet.data.status = {};
                    packet.data.status.version = 0;
                    packet.data.status.code = (receipt.code == RpcCode::Ok ? 0 : (receipt.deviceCode != 0 ? receipt.deviceCode : 1));
                    packet.data.status.sequence = receipt.id;
                    packet.data.status.flags = 0;
                    packet.data.status.channel = 0;
                    packet.data.status.current = 0;
                    packet.data.status.target = 0;
                    packet.data.status.remaining = 0;
                    return encodeResult(3, packet, output);
                case 4:
                    packet.kind = ProtocolResultKind::Wifi;
                    packet.body.data = reinterpret_cast<const uint8_t *>("{\"error\":\"RPC request failed\"}");
                    packet.body.length = 30;
                    packet.data.wifi = {};

                    return encodeResult(5, packet, output);
                case 7:
                    packet.kind = ProtocolResultKind::Program;
                    packet.data.program = {};
                    packet.data.program.version = 0;
                    packet.data.program.code = (receipt.code == RpcCode::Ok ? 0 : (receipt.deviceCode != 0 ? receipt.deviceCode : 1));
                    packet.data.program.transfer = receipt.id;
                    packet.data.program.frame = receipt.window;
                    packet.data.program.op = receipt.operation;
                    packet.data.program.state = receipt.state;
                    packet.data.program.received = receipt.received;
                    packet.data.program.revision = receipt.revision;
                    packet.data.program.reserved = 0;
                    return encodeResult(8, packet, output);
                case 9:
                    packet.kind = ProtocolResultKind::Debug;
                    packet.data.debug = {};
                    packet.data.debug.version = 0;
                    packet.data.debug.op = receipt.operation;
                    packet.data.debug.request = receipt.id;
                    packet.data.debug.code = (receipt.code == RpcCode::Ok ? 0 : (receipt.deviceCode != 0 ? receipt.deviceCode : 1));
                    packet.data.debug.state = receipt.state;
                    packet.data.debug.reserved = 0;
                    packet.data.debug.revision = receipt.revision;
                    packet.data.debug.value = receipt.received / 2;
                    packet.data.debug.extra = 0;
                    return encodeResult(10, packet, output);
                case 13:
                    packet.kind = ProtocolResultKind::Remote;
                    packet.data.remote = {};
                    packet.data.remote.version = 0;
                    packet.data.remote.op = static_cast<RemoteOperation>(receipt.operation);
                    packet.data.remote.sequence = receipt.id;
                    packet.data.remote.nonce = receipt.nonce;
                    packet.data.remote.code = static_cast<RpcCode>(receipt.code);
                    packet.data.remote.state = (receipt.ready ? 2 : 1);
                    packet.data.remote.received = receipt.received;
                    packet.data.remote.reserved = 0;
                    packet.data.remote.extra = 0;
                    return encodeResult(14, packet, output);
                default:
                    return RpcCode::Unsupported;
            }
        }

        uint32_t transferWindow(uint16_t channel, RpcByteView bytes) {
            switch (channel) {
                case 7:
                    return readUnsigned(bytes.data + 4, 2);
                default:
                    return 0;
            }
        }
    }
}
