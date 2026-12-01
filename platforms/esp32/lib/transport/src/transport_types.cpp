/**
 * @file transport_types.cpp
 * @brief 接続経路と世代の値コピーを初期化する。
 */
#include "transport_types.h"

/**
 * @copydoc ControlSession::ControlSession
 */
ControlSession::ControlSession(ControlSource origin, uint32_t value) : source(origin), generation(value) {
}
