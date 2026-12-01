/**
 * @file diagram_services.h
 * @brief diagram教材の機器・VMと通信基盤を組み合わせる。
 * @details appは基板設定を渡してbegin/tickする。通信はtransportとRpc、codecはprotocol、
 * 機器操作・コード適用・デバッグ・Browser公開表はservicesが担当する。
 * 基板共有資源を使うため1基板で1組を稼働中保持する。通信タスクはRpcへコピーするだけでVMに触れない。
 */
#pragma once
#include <Arduino.h>
#include <uroa_servo.h>
#include <uroa_ultrasonic.h>
#include <uroa_display.h>

namespace uroa {
    /**
     * @brief appが決める教材・基板設定。資格情報の永続化はWifiNetworkが担当する。
     */
    struct DiagramConfig {
        String name; ///< BLEとWi-Fiの表示名。
        String connectionKey; ///< 教材の接続キー。
        uint32_t passkey = 123456; ///< BLEのペアリングコード。
        int sda = -1; ///< 共有I2CのSDA。
        int scl = -1; ///< 共有I2CのSCL。
        uint32_t ultrasonicIntervalMs = 100; ///< 距離の測定間隔。
        uint32_t heartbeatMs = 5000; ///< 操作権が残って指令が途絶えた場合の安全停止期限。
        Pca9685Servos::Config servo; ///< サーボ設定。
        HcSr04::Config ultrasonic; ///< 距離GPIO設定。
        Ssd1306Display::Config display; ///< 表示設定。
    };

    /**
     * @brief ドライバーとサービスを一度開始する。
     * @param config 稼働中コピーして保持する基板設定。
     * @return 初期化を受け付けたらtrue。
     */
    bool beginDiagramServices(const DiagramConfig &config);
    /**
     * @brief 停止を優先し、Rpc・機器・VMを有限量ずつ進める。
     */
    void tickDiagramServices();
}
