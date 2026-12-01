/**
 * @file transport_types.h
 * @brief 両端共通の接続識別・送信受付結果・I/O通知を宣言する。
 * @details transportは一件のI/Oだけを進め、Rpcの待ち列・結果待ち・転送領域を複製しない。
 * 機器選択・広告・Wi-Fi参加・サーバー開始は環境別driverで行う。
 */
#pragma once
#include <protocol_types.h>

/**
 * @brief 同じ世代番号のBLEとWi-Fiを区別する。端末間へ送る追加ヘッダーではない。
 */
enum class ControlSource : uint8_t {
    Ble = 0, ///< BLE接続。
    Wifi = 1, ///< Wi-Fiの認証済み操作接続。
};

/**
 * @brief 受信時に値コピーする接続識別。現在状態の正本はdriverが持つ。
 */
struct ControlSession {
    /**
     * @brief 通信経路と世代を値として保持する。
     * @param source 受信元または送信先。
     * @param generation 接続世代。
     */
    ControlSession(ControlSource source = ControlSource::Ble, uint32_t generation = 0);
    ControlSource source = ControlSource::Ble; ///< 通信経路。
    uint32_t generation = 0; ///< 接続または操作権の世代。
};

/**
 * @brief 接続状態の通知分類。認証の進行や機器操作状態は混ぜない。
 */
enum class TransportState : uint8_t {
    Stopped = 0, ///< 共通I/O受付を停止した。
    Ready = 1, ///< 認証・利用条件を満たし、I/Oを受け付けられる。
    Disconnected = 2, ///< 切断・操作権解除などで使えなくなった。
};

namespace uroa {
    /**
     * @brief ESP32のGATTとペアリングを持つ環境別driver。
     */
    class BleTransport;
    /**
     * @brief ESP32のWi-Fi・認証・HTTP／WebSocketを持つ環境別driver。
     */
    class WifiNetwork;
}

/**
 * @brief 準備済みdriverの参照。TypeScriptとC++でdriverの具体型だけが異なる。
 */
struct TransportConfig {
    uroa::BleTransport *ble = nullptr; ///< 準備済みBLE窓口。使用しなければnullptr。
    uroa::WifiNetwork *wifi = nullptr; ///< 準備済みWi-Fi窓口。使用しなければnullptr。
};

/**
 * @brief sendの即時受付結果。相手の受信やRPC実行完了ではない。
 */
struct TransportOperation {
    uroa::RpcCode code = uroa::RpcCode::Ok; ///< ローカルI/O受付の結果。
    uint32_t id = 0; ///< 成功時の非0のI/O番号。失敗時は0。
};

/**
 * @brief transportからRpcへ伝える共通I/O通知。
 * @details C++のcontextはTypeScriptのクロージャーに相当する。通知先とdriverは停止通知まで保持する。
 */
struct TransportCallbacks {
    void *context = nullptr; ///< 通知先の所有者。
    /**
     * @brief 受信フレームを渡す。機能本体は呼ばずRpc::enqueueへ接続する。
     * @param context 通知先の所有者。
     * @param channel 生成した受信先。
     * @param bytes 呼出し中だけ借用できる受信値。
     * @param session 受信時の認証・接続識別。
     * @details 通信タスクから呼べる。受け手が必要な量をこの境界で保持する。
     */
    void (*received)(void *context, uint16_t channel, uroa::RpcByteView bytes, const ControlSession &session) = nullptr;
    /**
     * @brief 一件のローカル送信が終わり、入力領域を解放できることを伝える。
     * @param context 通知先の所有者。
     * @param operationId sendが返したI/O番号。
     * @param code 通信APIへの送信またはRead公開の結果。相手の処理完了ではない。
     * @param session 送信先の接続識別。
     * @details tickから呼び、sendの戻りより前には同期的に呼ばない。
     */
    void (*sent)(void *context, uint32_t operationId, uroa::RpcCode code, const ControlSession &session) = nullptr;
    /**
     * @brief 接続状態・操作権の変更を伝える。
     * @param context 通知先の所有者。
     * @param state 現在の利用状態。
     * @param session 変更対象の接続識別。
     * @param code 変更理由。正常な利用開始はOk。
     * @details tickから呼ぶ。Rpcが旧要求を失効させる。
     */
    void (*changed)(void *context, TransportState state, const ControlSession &session, uroa::RpcCode code) = nullptr;
};
