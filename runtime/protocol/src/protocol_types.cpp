/**
 * @file protocol_types.cpp
 * @brief 所有しないbyteビューと最終出力領域を初期化する。
 */
#include "protocol_types.h"

namespace uroa {
    RpcByteView::RpcByteView(const uint8_t *bytes, size_t count) : data(bytes), length(count) {
    }

    ProtocolBuffer::ProtocolBuffer(uint8_t *bytes, size_t count) : data(bytes), capacity(count) {
    }
}
