/**
 * @file uroa_ble.h
 * @brief 生成窓口のGATT公開・認証・Read/Write/Notifyだけを担当する。
 * @details RPCやVM、機器の意味は解釈しない。接続中の値は窓口番号で保持する。
 */
#pragma once
#include <protocol_constants.generated.h>
#include <NimBLEDevice.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace uroa {
    /**
     * @brief 基板に一つのBLEサーバー。driverと通知先は停止まで保持する。
     */
    class BleTransport : private NimBLEServerCallbacks, private NimBLECharacteristicCallbacks {
        public:
        static constexpr uint16_t DefaultAttMtu = 23; ///< 交渉前のATT MTU。
        static constexpr uint16_t NotificationHeaderLength = 3; ///< ATT通知ヘッダー。
        static constexpr size_t DeviceInfoMaxLength = ProtocolChannelLimits::DeviceInfo; ///< 生成した一覧上限。
        std::atomic<bool> connected{false}; ///< 更新はBLEコールバック、外部は参照のみ。
        std::atomic<uint32_t> generation{0}; ///< 接続・切断で更新する世代。
        std::atomic<uint16_t> mtu{DefaultAttMtu}; ///< 合意したMTU。

        /**
         * @brief GATTの共通設定。窓口ごとのUUIDと属性は.protoから取得する。
         */
        struct Config {
            String name; ///< 教材の表示名。
            String serviceUuid = ProtocolServiceUuid; ///< 共通サービスUUID。
            uint32_t passkey = 123456; ///< 教材のペアリングコード。
            uint16_t preferredMtu = DefaultAttMtu; ///< 希望MTU。実際の値は交渉で決まる。
        };

        /**
         * @brief 接続と開始の物理通知。機能処理は呼ばない。
         */
        struct Callbacks {
            std::function<void(bool, uint32_t)> session; ///< 接続変更。通信タスクから呼べる。
            std::function<void()> started; ///< GATT公開直前。開始後の初期化を行う。
        };

        /**
         * @brief 認証条件を満たす生フレームを共通transportへ渡す。
         */
        std::function<void(uint16_t, const uint8_t *, size_t, uint32_t)> receiveFrame;
        /**
         * @brief 通信を始めず構築する。
         */
        BleTransport();
        /**
         * @brief 稼働状態のコピーを禁止する。
         */
        BleTransport(const BleTransport &) = delete;
        /**
         * @brief 稼働状態のコピーを禁止する。
         */
        BleTransport &operator=(const BleTransport &) = delete;
        /**
         * @brief 設定を保持してGATTを開始する。
         * @param config 共通設定。
         * @param callbacks 稼働中保持する通知先。
         */
        void begin(const Config &config, const Callbacks &callbacks);
        /**
         * @brief 生成した窓口を作り、広告を開始する。
         */
        void start();
        /**
         * @brief 広告の再開を抑止して終了する。
         */
        void stop();
        /**
         * @brief Read用のコピーを保持し、宣言されている場合だけNotifyする。
         * @param channel 生成窓口。
         * @param data 呼出し中に借用する最終フレーム。
         * @param length 有効長。
         * @param sessionGeneration 宛先の接続世代。再接続後のReadへ旧結果を残さない。
         * @return Read公開またはNotifyを受け付けたらtrue。相手の実行完了ではない。
         */
        bool publishChannel(uint16_t channel, const uint8_t *data, size_t length, uint32_t sessionGeneration);

        private:
        /**
         * @brief 各Read窓口の最終値。loopはコピーだけ更新し、GATT値はonReadだけが設定する。
         */
        struct Published {
            std::unique_ptr<uint8_t[]> data; ///< 窓口の上限だけ確保する領域。
            size_t capacity = 0; ///< 書込み容量。
            size_t length = 0; ///< 公開済み長。
        };

        Config config_; ///< 稼働中の共通設定。
        Callbacks callbacks_; ///< 通知先。
        std::array<NimBLECharacteristic *, ProtocolChannelLimits::Count> channels_{}; ///< 生成窓口とGATT。
        std::array<Published, ProtocolChannelLimits::Count> published_; ///< Read用コピー。
        std::mutex valuesMutex_; ///< Readとloopのコピーを排他する。
        std::atomic<bool> stopping_{false}; ///< deinit中は再広告・公開を行わない。
        bool running_ = false; ///< GATT公開中。開始・停止はloopだけが行う。
        /**
         * @brief 接続世代を更新し、非同期のペアリングを開始する。
         * @param server 接続したサーバー。
         * @param peer 接続情報。
         */
        void onConnect(NimBLEServer *server, NimBLEConnInfo &peer) override;
        /**
         * @brief 暗号化・MITM認証の結果を記録する。
         * @param peer 接続情報。
         */
        void onAuthenticationComplete(NimBLEConnInfo &peer) override;
        /**
         * @brief 合意したMTUを反映する。
         * @param value MTU。
         * @param peer 接続情報。
         */
        void onMTUChange(uint16_t value, NimBLEConnInfo &peer) override;
        /**
         * @brief 切断を通知し、通常切断なら再広告する。
         * @param server サーバー。
         * @param peer 接続情報。
         * @param reason 理由。
         */
        void onDisconnect(NimBLEServer *server, NimBLEConnInfo &peer, int reason) override;
        /**
         * @brief 属性と認証を確認して生フレームを渡す。
         * @param characteristic 書込み窓口。
         * @param peer 接続情報。
         */
        void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer) override;
        /**
         * @brief 排他したコピーを取得してReadへ反映する。
         * @param characteristic Read窓口。
         * @param peer 接続情報。
         */
        void onRead(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer) override;
        /**
         * @brief Notify購読の変更を記録する。
         * @param characteristic 対象の窓口。
         * @param peer 接続情報。
         * @param subValue CCCDの購読値。
         */
        void onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer, uint16_t subValue) override;
    };
}
