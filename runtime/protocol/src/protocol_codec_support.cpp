/**
 * @file protocol_codec_support.cpp
 * @brief 生成codecの単純な共有処理を実装する。
 */
#include "protocol_codec_support.h"
#include <cmath>
#include <cstring>
#include <limits>

namespace uroa {
    namespace protocol_detail {
        bool validView(RpcByteView bytes) {
            return bytes.length == 0 || bytes.data != nullptr;
        }

        RpcCode writable(const ProtocolBuffer &output, size_t length) {
            if (output.capacity > 0 && output.data == nullptr) {
                return RpcCode::InvalidArgument;
            }
            return length <= output.capacity ? RpcCode::Ok : RpcCode::Busy;
        }

        uint32_t readUnsigned(const uint8_t *data, size_t width) {
            uint32_t value = 0;
            for (size_t index = 0; index < width; index++) {
                value |= static_cast<uint32_t>(data[index]) << (8 * index);
            }
            return value;
        }

        int32_t readSigned(const uint8_t *data, size_t width) {
            const uint32_t value = readUnsigned(data, width);
            const uint32_t sign = uint32_t(1) << (8 * width - 1);
            if (value < sign) {
                return static_cast<int32_t>(value);
            }
            return -1 - static_cast<int32_t>((~value) & (sign - 1));
        }

        void writeUnsigned(uint8_t *data, size_t width, uint32_t value) {
            for (size_t index = 0; index < width; index++) {
                data[index] = static_cast<uint8_t>(value >> (8 * index));
            }
        }

        float readFloat(const uint8_t *data) {
            static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559, "float32 required");
            const uint32_t bits = readUnsigned(data, 4);
            float value;
            memcpy(&value, &bits, sizeof value);
            return value;
        }

        void writeFloat(uint8_t *data, float value) {
            uint32_t bits;
            memcpy(&bits, &value, sizeof bits);
            writeUnsigned(data, 4, bits);
        }

        bool validUtf8(RpcByteView bytes) {
            size_t index = 0;
            while (index < bytes.length) {
                const uint8_t first = bytes.data[index++];
                if (first < 0x80) {
                    continue;
                }
                size_t count;
                uint32_t point;
                uint32_t minimum;
                if (first >= 0xc2 && first <= 0xdf) {
                    count = 1;
                    point = first & 0x1f;
                    minimum = 0x80;
                }
                else if (first >= 0xe0 && first <= 0xef) {
                    count = 2;
                    point = first & 0x0f;
                    minimum = 0x800;
                }
                else if (first >= 0xf0 && first <= 0xf4) {
                    count = 3;
                    point = first & 7;
                    minimum = 0x10000;
                }
                else {
                    return false;
                }
                if (count > bytes.length - index) {
                    return false;
                }
                for (size_t step = 0; step < count; step++) {
                    const uint8_t next = bytes.data[index++];
                    if ((next & 0xc0) != 0x80) {
                        return false;
                    }
                    point = point * 64 + (next & 0x3f);
                }
                if (point < minimum || point > 0x10ffff || (point >= 0xd800 && point <= 0xdfff)) {
                    return false;
                }
            }
            return true;
        }

        bool finiteArray(RpcByteView bytes) {
            for (size_t offset = 0; offset < bytes.length; offset += 4) {
                if (!std::isfinite(readFloat(bytes.data + offset))) {
                    return false;
                }
            }
            return true;
        }
    }
}
