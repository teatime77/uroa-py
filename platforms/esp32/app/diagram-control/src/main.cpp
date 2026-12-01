/**
 * @file main.cpp
 * @brief 基板の教材設定を渡し、共通サービスを起動する。
 * @details protocolは形式、transportは通信、rpcは要求と転送、servicesは機器とVMを担当する。
 */
#include <Arduino.h>
#include <esp_system.h>
#include <diagram_services.h>
#include "config.h"
#include "device_name.h"

/**
 * @brief 教材設定からサービスを開始する。起動時にサーボを有効化しない。
 * @details USBの再接続を1秒待ち、リセット理由と初期化の開始・完了を出力する。
 * 起動ログがない場合と、サービス初期化の途中で止まる場合を切り分ける。
 */
void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.printf("diagram-control starting: reset=%d\n", static_cast<int>(esp_reset_reason()));
    uroa::DiagramConfig config;
    config.name = makeDeviceName();
    config.connectionKey = TEACHING_CONNECTION_KEY;
    config.passkey = PAIRING_CODE;
    config.sda = SDA_PIN;
    config.scl = SCL_PIN;
    config.heartbeatMs = HEARTBEAT_TIMEOUT_MS;
    config.ultrasonicIntervalMs = ULTRASONIC_SAMPLE_INTERVAL_MS;
    config.ultrasonic.triggerPin = ULTRASONIC_TRIGGER_PIN;
    config.ultrasonic.echoPin = ULTRASONIC_ECHO_PIN;
    config.servo.address = PCA_ADDRESS;
    config.servo.frequency = SERVO_FREQUENCY;
    config.servo.minAngle = MIN_ANGLE;
    config.servo.maxAngle = MAX_ANGLE;
    config.servo.minPulseUs = MIN_PULSE_US;
    config.servo.maxPulseUs = MAX_PULSE_US;
    config.display.address = DISPLAY_ADDRESS;
    config.display.width = DISPLAY_WIDTH;
    config.display.height = DISPLAY_HEIGHT;
    config.display.i2cClockHz = 100000;
    Serial.println("diagram-control: initializing services");
    if (!uroa::beginDiagramServices(config)) {
        Serial.println("diagram-control initialization failed");
        while (true) {
            delay(1000);
        }
    }
    Serial.println("diagram-control ready");
}

/**
 * @brief 通信・機器・VMを進める。
 */
void loop() {
    uroa::tickDiagramServices();
    delay(2);
}
