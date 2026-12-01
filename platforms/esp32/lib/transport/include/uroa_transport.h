/**
 * @file uroa_transport.h
 * @brief 両端で同じ公開契約を持つBLE／Wi-Fi共通I/Oを宣言する。
 * @details TypeScriptのcontrol-transport.tsと対になる。protocolの生成経路表を利用し、
 * ブラウザのGATT／HTTPとESP32のGATT公開／HTTPサーバーの差をdriver内へ分ける。
 * 受信はRpc::enqueueへ渡す。RPC待ち列・応答照合・分割再構築・再送はここへ作らない。
 * BLE／Wi-Fi driverの共通窓口を束縛し、アプリとRpcが同じ接続識別を使う。
 */
#pragma once
#include "transport_types.h"
#include <atomic>

/**
 * @brief 接続・操作権・世代を照合し、一件ずつのI/Oと受信通知を担当する。
 */
class ControlTransport {
    public:
    /**
     * @brief I/Oを開始しない共通transportを作る。
     */
    ControlTransport();

    /**
     * @brief 準備済みdriverと通知先を束縛する。
     * @param config BLE／Wi-Fiの参照。SSID・秘密情報の保存はdriverが担当する。
     * @param callbacks 受信・送信終了・接続変更の通知先。停止通知まで保持する。
     * @return 準備の受付結果。物理接続や相手の応答を同期的に待たない。
     */
    uroa::RpcCode begin(const TransportConfig &config, const TransportCallbacks &callbacks);

    /**
     * @brief 受信の有効化、Read取得、送信終了と接続通知を有限量だけ進める。
     * @param now millis()による現在時刻。単位はms。RPC期限は重複計測しない。
     */
    void tick(uint32_t now);

    /**
     * @brief 現在の操作権を持つ経路と世代を取得する。
     * @return driverの現在値から判定した識別。利用直前にisCurrentで再照合する。
     */
    ControlSession currentSession() const;

    /**
     * @brief 接続・操作権と受信時の識別を照合する。
     * @param session 利用する接続識別。
     * @return 現在利用できる同じ経路・世代ならtrue。
     */
    bool isCurrent(const ControlSession &session) const;

    /**
     * @brief channelの利用条件と接続世代を照合する。
     * @param channel 生成した窓口。通常操作と認証済みBLE設定の利用条件を区別する。
     * @param session 利用する接続識別。
     * @return 認証・必要な操作権・世代が有効ならtrue。設定窓口へ通常操作を迂回させない。
     */
    bool canUse(uint16_t channel, const ControlSession &session) const;

    /**
     * @brief 生成形式と現在のMTU等から、このchannelの上限を計算する。
     * @param channel ローカルchannel。
     * @param session 利用する接続識別。
     * @return 今回送受信できる最大バイト数。利用不能なら0。
     */
    size_t maxPayload(uint16_t channel, const ControlSession &session) const;

    /**
     * @brief 一件の送信またはRead用公開を登録する。
     * @param channel 生成した送信先。GATT／HTTPの動作は経路表とdriverが決める。
     * @param bytes sent通知まで借用する最終フレーム。全体の追加コピーは作らない。
     * @param session 送信先の現接続。
     * @return 即時受付結果とI/O番号。同時I/Oで受付できなければBusy。未開始要求はRpcが保持する。
     */
    TransportOperation send(uint16_t channel, uroa::RpcByteView bytes, const ControlSession &session);

    /**
     * @brief channelからの受信を有効化・解除する。
     * @param channel 生成した受信先。
     * @param enabled trueで開始、falseで解除。
     * @param session 対象の現接続。
     * @return 受付結果。ブラウザはNotify／共通Read、ESP32は受信窓口へ接続する。
     */
    uroa::RpcCode watch(uint16_t channel, bool enabled, const ControlSession &session);

    /**
     * @brief I/O受付とwatchの停止を要求する。参照はchangedのStopped通知まで保持する。
     */
    void stop();

    private:
    TransportConfig config_; ///< 稼働中のdriver参照。
    TransportCallbacks callbacks_; ///< 通知先。通信受付はenqueueだけを呼ぶ。
    std::atomic<bool> accepting_{false}; ///< 通信タスクからの受付を許可する。
    ControlSession seen_; ///< loopで最後に通知した接続。
    bool ready_ = false; ///< 接続通知済み。
    bool stopping_ = false; ///< 次のtickで停止を通知する。
    uint32_t nextId_ = 0; ///< ローカルI/O番号。
    uint32_t operationId_ = 0; ///< 次のtickで完了を通知するI/O。
    ControlSession operationSession_; ///< 送信時の接続。
    uroa::RpcCode operationCode_ = uroa::RpcCode::Ok; ///< driverへの公開結果。
};
