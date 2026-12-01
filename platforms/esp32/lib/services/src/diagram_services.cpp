/**
 * @file diagram_services.cpp
 * @brief 機器・VM・Browser公開表と共通Rpcの接続を構成する。
 * @details appの基板設定から一組だけ構築する。通信タスクはRpc::enqueueへ渡すだけで、
 * loopのtickが生成した配送から機器を操作する。ProgramServiceは命令、DebugServiceは停止点、
 * BrowserServiceは公開表とVM native、cameraは画像取得を担当する。
 * STOPは通常受信を破棄して優先し、同じ周回のVM開始を禁止する。切断・操作権変更・heartbeatでも安全停止する。
 */
#include <Arduino.h>
#include <Wire.h>
#include <uroa_ble.h>
#include <uroa_imu.h>
#include <uroa_protocol.h>
#include <uroa_wire.generated.h>
#include <uroa_servo.h>
#include <uroa_ultrasonic.h>
#include <atomic>
#include <cstring>
#include <math.h>
#include "diagram_services.h"
#include <uroa_rpc.h>
#include <uroa_transport.h>
#include <protocol_codec.generated.h>
#include <uroa_wifi.h>
#include <freertos/queue.h>
#include "camera.h"

#include "control_rpc.generated.h"
#include "program_service.h"
#include "bytecode_vm.h"
#include "debug_service.h"
#include "device_native.h"
#include "browser_service.h"

namespace {
    using uroa::Pca9685Servos;
    using uroa::Protocol;
    uroa::DiagramConfig settings; ///< beginで採用する基板設定。
    bool stoppedThisTick = false; ///< STOP後の同じ周回の開始を禁止する。
    uroa::WifiNetwork network; ///< 認証とWi-Fiの所有者。
    uroa::Rpc commonRpc; ///< 分割・待ち列・期限・配送の共通所有者。
    using ControlCode = uroa::rpc::StatusCode;

    constexpr size_t DeviceInfoMaxLength = uroa::BleTransport::DeviceInfoMaxLength; ///< 機器情報の最大バイト数。
    constexpr size_t DeviceTelemetryMaxLength =
        uroa::wire::TelemetryRecordsLimits::MaxBytes; ///< 最大20個のIMUレコードとヘッダー。
    constexpr uint16_t NotificationHeaderLength =
        uroa::BleTransport::NotificationHeaderLength; ///< ATT通知のヘッダー長。

    /**
     * @brief diagramのDeviceTypeと共通の機器種別。宣言の受付はドライバーの実装・機器の存在を示さない。
     */
    using DeviceType = uroa::wire::DeviceKind::Value;

    /**
     * @brief 全件検証済みの登録値。機器種別・追加設定は生成した列復号から受け取る。
     */
    using DeviceInfoEntry = uroa::wire::DeviceInfoRecordsEntry;

    DeviceInfoEntry deviceInfos[DeviceInfoMaxLength]; ///< loop()だけが更新する、受信順の機器一覧。
    size_t deviceInfoCount = 0; ///< 一覧の有効件数。Wi-Fi切り替え時は維持し、終了・飽和時にloop()で消去する。
    bool deviceInfoReceived = false; ///< STREAM開始前の機器登録状態。loop()だけが更新する。

    uroa::BleTransport bluetooth; ///< 稼働中保持するBLEサーバー。
    ControlTransport controlTransport; ///< 通常指令の接続照合と通知配送の共通窓口。
    ProgramService bytecodeReceiver; ///< loop()が完成したバンドルを採用し、VMへ貸す。
    BytecodeVM bytecodeVm; ///< loop()だけが操作するVM。受信器の確定バッファを借用する。
    DebugService bytecodeDebugger(bytecodeReceiver, bytecodeVm, controlTransport,
        commonRpc); ///< 両経路のデバッグ要求・命令フラグ・停止値の所有者。
    ControlSession
        vmSession{}; ///< 最後の一括開始またはVM_STARTの受信元。loop()が更新し、別接続での実行継続を禁止する。
    uint32_t vmRevision = 0; ///< VMが照合した確定プログラムの世代。更新だけでは開始しない。
    BytecodeVM::State reportedVmState = BytecodeVM::State::Idle; ///< シリアルへ報告済みの状態。

    uroa::Mpu6050 imu(Wire); ///< loop()からだけI2C操作するIMU。

    std::unique_ptr<uroa::HcSr04> ultrasonic; ///< 初期化・測定・公開値の参照はultrasonicTask()だけが行う。

    /**
     * @brief 超音波測定タスクからloop()へ渡す、測定要求の世代と距離。
     */
    struct UltrasonicSample {
        uint32_t request = 0; ///< 測定開始時の要求値。loop()が現世代の要求と照合する。
        uint32_t measuredAt = 0; ///< 測定を終えたmillis。VMは古い結果を数値として返さない。
        uint16_t distanceMm = uroa::wire::DistanceRecordLayout::
            distanceMmSentinel; ///< 測定した距離（mm）。未測定・失敗では無効値を保持する。
    };

    QueueHandle_t ultrasonicSamples = nullptr; ///< setup()が確保する最新1件の測定結果キュー。稼働中は破棄しない。
    std::atomic<bool> ultrasonicReady{false}; ///< 超音波タスクが更新するGPIO設定の結果。センサー検出ではない。
    std::atomic<uint32_t> ultrasonicRequest{0}; ///< loop()が更新する要求。bit0は測定有効、残りは要求の世代。

    /**
     * @brief 教材の設定から角度サーボの設定を組み立てる。
     * @return ピンを含まないPCA9685とサーボの設定。
     */

    std::unique_ptr<Pca9685Servos> servos; ///< 明示的なARMまで出力しない角度サーボ。

    /**
     * @brief 受信指令と、その受信元・接続世代を保持する。
     */

    std::atomic<bool> mustStop{false}; ///< 接続変更・キュー飽和時の出力とSTREAMの停止要求。
    std::atomic<bool> resetDeviceInfo{false}; ///< 接続終了・新規BLE接続・キュー飽和時の機器一覧の消去要求。
    uint16_t streamHz = 0; ///< 登録センサーの通知周期。0は停止、5/10/20Hzを受け付ける。
    uint16_t sampleSeq = 0; ///< センサー通知sequence。16bitで周回する。
    uint32_t lastCommand = 0; ///< 最後に有効形式の指令を受け付けた時刻（ms）。
    uint32_t lastSample = 0; ///< 最後にセンサー通知を組み立てた時刻（ms）。
    bool vmDistanceActive = false; ///< VMの距離要求。STREAMの要求とは独立し、loop()だけが更新する。
    uint32_t vmDistanceStarted = 0; ///< 初回測定の待機期限を判定するmillis。

    /**
     * @brief 専用タスクのGPIO初期化結果を読む。
     * @return 測定要求を受け取れるならtrue。
     */
    bool nativeDistanceReady();
    /**
     * @brief VMの距離要求だけを変更する。
     * @param enabled 有効にするか。
     */
    void enableNativeDistance(bool enabled);
    /**
     * @brief 最新距離をVMへ渡す。
     * @param result mm。
     * @return 成功・待機・失敗。
     */
    BytecodeVM::Error readNativeDistance(float &result);

    std::unique_ptr<DeviceNative> nativeDevices; ///< 起動時に基板設定から構築するVM機器。
    BytecodeVM::NativeApi nativeApi; ///< 機器の固定表。
    std::unique_ptr<BrowserService> bytecodeRpc; ///< Browser公開表をVMへ接続する。

    /**
     * @brief 確定バッファの置換で旧VMを停止し、開始済みのVMを最大128命令ずつ実行する。
     * @param stopped このloop()でSTOP・接続変更・通信期限切れを処理した場合true。
     * @details 受信器のバッファ置換後は、旧バッファを使うtick()より前にstart()またはstop()する。
     *
     * 一括COMMITの開始フラグがあれば全体検証・PC設定後に開始し、専用Resultへ開始結果を保持する。
     * 保持専用の転送とprogram.startによる明示開始、program.stopによるVMと所有機器の停止も利用できる。
     * 通常指令の操作番号・受理条件はdevice.protoと生成した振分けを参照する。Web側のdevice-connection.tsが
     * 最後の転送・現在の接続・取消を確認する。開始ACKはstart()の結果までで、終了通知ではない。
     * 1周最大128命令を実行し、通常の指令・サーボ・通信・停止処理へ制御を返す。
     * STOP、切断、Wi-Fi切替、接続変更、通信キュー飽和、5秒の通信期限切れでもVMを停止する。
     * 再接続やPINGで自動再開しない。保持コードはVM_STARTで再実行できる。
     * VM_STARTを受けた通信経路と接続世代をvmSessionへ記録し、実行中もControlTransportで照合する。
     * プログラム・デバッグの通信は両経路で同じ受信器・VMを使い、受信結果の正本は各専用窓口に分ける。
     * Pythonのsleep待機でもloop()を継続し、各周回の停止・通信処理を優先する。待機の仕様は
     * device_native.cppのfunction_sleepとbytecode_vm.cppのcallNativeを参照する。
     *
     * 一括転送のResultは保持成功または開始成功を区別する。正常終了・実行時エラーはデバッグEventとシリアルで確認する。
     *
     * ## 所有権と確認範囲
     *
     * VMは受信器の確定バッファを借用し、コピーしない。受信器の置換後は、loop()がVMを進める前に世代を照合し、新しいstart()かstop()を呼ぶ。BLEコールバックからVMを操作しない。未完了・不正な転送は確定済みバッファを置き換えず、以前のVMの実行を直接開始し直さない。
     * デバッグ用bit7の書換え・Paused通知・停止Snapshotはbytecode_debugger.cppを参照する。
     *
     * 通常指令と同様、loop()は停止要求を先に処理してから受信処理を進める。
     *
     * STOPはサーボとVMの実行を停止する。確定データは消去しない。
     *
     * VMは1周128命令まで進め、展開した構造体とネイティブ呼出しに対応する。VMの規約は
     * bytecode_vm.cppの各処理を参照。device_api.generated.cppのID表でDeviceNativeを呼び出す。
     * HALT後は最後のサーボ指令を保持し、STOP・切断・再送で解放する。エラーではVMの出力を停止する。
     */
    void runBytecode(bool stopped) {
        const bool connected = controlTransport.isCurrent(vmSession);
        const bool cancelled = stopped || mustStop.load() || !connected;
        if (vmRevision != bytecodeReceiver.programRevision) {
            vmRevision = bytecodeReceiver.programRevision;
            bytecodeVm.stop();
            reportedVmState = BytecodeVM::State::Idle;
        }
        if (cancelled) {
            bytecodeVm.stop();
        }
        bytecodeVm.tick(128);
        if (reportedVmState == bytecodeVm.state) {
            return;
        }
        reportedVmState = bytecodeVm.state;
        Serial.printf("VM state=%u instructions=%lu\n", unsigned(bytecodeVm.state),
            static_cast<unsigned long>(bytecodeVm.instructions));
        /**
         * @details
         * エラー時は`VM error=番号 pc=位置`を出す。
         */
        if (bytecodeVm.state == BytecodeVM::State::Error) {
            nativeDevices->reset();
            Serial.printf(
                "VM error=%u pc=%lu\n", unsigned(bytecodeVm.error), static_cast<unsigned long>(bytecodeVm.errorPc));
        }
        /**
         * @details
         * HALT時には先頭16個までを`VM g[番号]=値`としてシリアルへ出す。
         * 番号は大域変数の値スロット。機器は不透明ハンドル、GC本体はclassIdだけを表示し、生アドレスを出さない。
         */
        if (bytecodeVm.state == BytecodeVM::State::Halted) {
            const uint32_t count = bytecodeVm.globalCount < 16 ? bytecodeVm.globalCount : 16;
            for (uint32_t index = 0; index < count; ++index) {
                const BytecodeVM::Value &value = bytecodeVm.globals[index];
                Serial.printf("VM g[%lu]=", static_cast<unsigned long>(index));
                if (value.type == BytecodeVM::Type::Integer) {
                    Serial.println(value.integer);
                }
                else if (value.type == BytecodeVM::Type::Float) {
                    Serial.printf("%.9g\n", double(value.real));
                }
                else if (value.type == BytecodeVM::Type::Object) {
                    Serial.printf("Object(class=%u, handle=%lu)\n", unsigned(value.classId),
                        static_cast<unsigned long>(value.address));
                }
                else if (value.type == BytecodeVM::Type::HeapReference) {
                    Serial.printf("Object(class=%u)\n", unsigned(value.classId));
                }
                else if (value.type == BytecodeVM::Type::String) {
                    const char *bytes = nullptr;
                    size_t length = 0;
                    if (bytecodeVm.stringBytes(value, bytes, length)) {
                        Serial.write(reinterpret_cast<const uint8_t *>(bytes), length);
                        Serial.println();
                    }
                    else {
                        Serial.println("invalid string");
                    }
                }
                else {
                    Serial.println(value.type == BytecodeVM::Type::None ? "None" : "uninitialized");
                }
            }
        }
    }

    /**
     * @brief 測定要求の世代を進め、過去の超音波サンプルを無効化する。
     * @param enabled 登録済み距離センサーのSTREAMが有効ならtrue。
     * @details loop()だけが呼ぶ。測定途中の旧世代の結果は送信側で破棄する。
     */
    void setUltrasonicSampling(bool enabled) {
        const uint32_t next = (ultrasonicRequest.load() + 2U) & ~uint32_t(1);
        // 物理センサーはSTREAMとVMで共有し、どちらか一方の要求で測定する。
        ultrasonicRequest.store(next | (enabled || vmDistanceActive ? 1U : 0U));
    }

    /**
     * @brief loop()から通知と超音波測定要求を停止し、旧サンプルを無効化する。
     */
    void stopTelemetry() {
        streamHz = 0;
        setUltrasonicSampling(false);
    }

    /**
     * @brief HC-SR04を初期化し、有効な要求について100ms以上あけて同期測定する。
     * @param unused FreeRTOSのタスク引数。このタスクでは使用しない。
     * @details GPIOとHcSr04の状態はこのタスクだけで扱い、loop()のSTOP・サーボ処理を待たせない。
     */
    void ultrasonicTask(void *unused) {
        (void)unused;
        const bool initialized = ultrasonic->begin();
        Serial.printf("HC-SR04 config: TRIG=GPIO%d ECHO=GPIO%d GPIO init=%s\n", settings.ultrasonic.triggerPin,
            settings.ultrasonic.echoPin, initialized ? "OK" : "FAILED");
        ultrasonicReady.store(initialized);
        if (!initialized) {
            vTaskDelete(nullptr);
            return;
        }
        while (true) {
            const uint32_t request = ultrasonicRequest.load();
            if ((request & 1U) != 0) {
                const uroa::HcSr04::Result result = ultrasonic->read();
                if (result != uroa::HcSr04::Result::TooSoon) {
                    UltrasonicSample sample;
                    sample.request = request;
                    sample.measuredAt = millis();
                    if (result == uroa::HcSr04::Result::Ok) {
                        sample.distanceMm = static_cast<uint16_t>(lroundf(ultrasonic->distanceCm * 10.0f));
                    }
                    if (ultrasonicRequest.load() == request) {
                        xQueueOverwrite(ultrasonicSamples, &sample);
                    }
                }
            }
            vTaskDelay(pdMS_TO_TICKS(settings.ultrasonicIntervalMs));
        }
    }

    /**
     * @brief 現在の測定要求と世代が一致する最新の距離だけをキューから読む。
     * @return 距離mm。未測定・失敗・旧世代・測定停止中ではInvalidDistanceMm。
     * @details loop()からだけ呼ぶ。20Hz送信では同じ測定値を複数回使うことがある。
     */
    uint16_t currentDistanceMm() {
        const uint32_t request = ultrasonicRequest.load();
        UltrasonicSample sample;
        if ((request & 1U) == 0 || ultrasonicSamples == nullptr ||
            xQueuePeek(ultrasonicSamples, &sample, 0) != pdTRUE || sample.request != request) {
            return uroa::wire::DistanceRecordLayout::distanceMmSentinel;
        }
        return sample.distanceMm;
    }

    /**
     * @brief StatusとTelemetryへ含める機器・制御状態を組み立てる。
     * @return bit0=PCA正常、bit1=IMU正常、bit2=CH有効、bit3=STREAM有効。
     */
    uint8_t stateFlags() {
        return (servos->available ? 1 : 0) | (imu.available ? 2 : 0) | (servos->anyArmed() ? 4 : 0) |
            (streamHz ? 8 : 0);
    }

    /**
     * @brief 指定CHの指令状態を取得する。wire変換は生成側が行う。
     * @param channel CHまたは全体通知の番号。
     * @return 機器フラグ・角度cdeg・速度%・残り時間。
     */
    uroa::rpc::ControlStatusState controlStatusState(uint8_t channel) {
        uroa::rpc::ControlStatusState snapshot{};
        const auto *state = channel < uroa::rpc::StatusPacketLayout::ChannelCount ? &servos->states[channel] : nullptr;
        snapshot.flags = stateFlags();
        if (state) {
            snapshot.speedMode = state->mode == Pca9685Servos::Mode::Speed;
            snapshot.speedPercent = state->speed;
            snapshot.current = state->current;
            snapshot.target = state->target;
        }
        snapshot.remaining = servos->remaining(channel, millis());
        return snapshot;
    }

    /**
     * @brief 完成済みのStatusを現在のBLE/Wi-Fi経路へ通知する。
     * @param bytes 生成したバイト列。
     * @param length バイト数。
     */
    void publishControlReply(const uint8_t *bytes, size_t length) {
        const auto code = commonRpc.publish(
            static_cast<uint16_t>(uroa::ProtocolChannelId::Status), {bytes, length}, controlTransport.currentSession());
        if (code != uroa::RpcCode::Ok) {
            Serial.printf("Control reply publish failed: code=%u len=%u\n", unsigned(code), unsigned(length));
        }
    }

    /**
     * @brief 通常形式が有効な指令の受理時刻を、細部の範囲検査前に記録する。
     */
    void acceptControlCommand() {
        lastCommand = millis();
    }

    constexpr uroa::rpc::ControlReplyService controlReplies{
        controlStatusState, publishControlReply, acceptControlCommand}; ///< loop()の共有状態と配送窓口。

    /**
     * @brief 自発通知・優先STOPにも通常応答と同じ生成Statusを使う。
     * @param code 受付結果。
     * @param sequence ACK対象。0は自発通知。
     * @param channel CHまたは全体。
     */
    void status(ControlCode code, uint16_t sequence, uint8_t channel = 255) {
        uroa::rpc::publishControlStatus(controlReplies, static_cast<uint8_t>(code), sequence, channel);
    }

    /**
     * @brief 機器情報を全件検証し、成功時だけ受信順の一覧を置き換える。
     * @param data 種別1バイト、サーボの場合は続けてCH・モードを持つ受信データ。
     * @param length 受信バイト数。0から20。
     * @details loop()から呼ぶ。登録のみで機器初期化・サーボのARM・計測開始は行わない。
     * BLE/Wi-Fiとも同じ生一覧を全件検証する。空一覧で消去、不正な内容では以前の一覧を保持する。
     * Wi-Fi切替直後もWeb側が一覧を再送し、置換で停止したSTREAMを新しく要求する。
     */
    void handleDeviceInfo(const uint8_t *data, size_t length) {
        DeviceInfoEntry received[DeviceInfoMaxLength];
        size_t count = 0;
        if (!uroa::wire::readDeviceInfoRecords(data, length, received, DeviceInfoMaxLength, count)) {
            Serial.println("DeviceInfo rejected: invalid records");
            return;
        }
        if (count > 0) {
            std::memcpy(deviceInfos, received, count * sizeof(DeviceInfoEntry));
        }
        deviceInfoCount = count;
        deviceInfoReceived = true;
        // 一覧の置換では旧測定を持ち越さず、新しいSTREAM指令を待つ。
        stopTelemetry();
        Serial.printf("DeviceInfo accepted: bytes=%u devices=%u\n", static_cast<unsigned>(length),
            static_cast<unsigned>(deviceInfoCount));
        for (size_t index = 0; index < deviceInfoCount; ++index) {
            const auto &entry = deviceInfos[index];
            Serial.printf("DeviceInfo[%u]: type=%u channel=%u mode=%u\n", static_cast<unsigned>(index),
                static_cast<unsigned>(entry.deviceType), static_cast<unsigned>(entry.channel),
                static_cast<unsigned>(entry.mode));
        }
    }

    /**
     * @brief 指定種別のセンサーが現在のDeviceInfoにあるか調べる。
     * @param type 探すセンサー種別。
     * @return 1件でも登録されていればtrue。
     */
    bool hasSensor(DeviceType type) {
        for (size_t index = 0; index < deviceInfoCount; ++index) {
            if (deviceInfos[index].deviceType == type) {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief VMが使う測定タスクの準備状態を確認する。
     * @return 準備済みならtrue。
     */
    bool nativeDistanceReady() {
        return ultrasonicReady.load() && ultrasonicSamples != nullptr;
    }

    /**
     * @brief VMの距離要求を切り替え、STREAMと合成する。
     * @param enabled 有効にするか。
     * @details 同じ値の再設定は世代を変えず、複数の距離オブジェクトで最新1件を共有する。
     */
    void enableNativeDistance(bool enabled) {
        if (vmDistanceActive == enabled) {
            return;
        }
        vmDistanceActive = enabled;
        vmDistanceStarted = millis();
        setUltrasonicSampling(streamHz != 0 && hasSensor(DeviceType::UltrasonicDistanceSensor));
    }

    /**
     * @brief 最新の測定値をmmで返す。
     * @param result mm。
     * @return 成功・NativePending・NativeFailure。
     * @details 初回待ちは最大1秒。未測定・失敗の0xFFFFと1秒を超えた古い値を有効な距離へ変換しない。
     */
    BytecodeVM::Error readNativeDistance(float &result) {
        using Error = BytecodeVM::Error;
        if (!vmDistanceActive || !nativeDistanceReady()) {
            return Error::NativeFailure;
        }
        UltrasonicSample sample;
        if (xQueuePeek(ultrasonicSamples, &sample, 0) != pdTRUE || sample.request != ultrasonicRequest.load()) {
            return millis() - vmDistanceStarted < 1000 ? Error::NativePending : Error::NativeFailure;
        }
        if (sample.distanceMm == uroa::wire::DistanceRecordLayout::distanceMmSentinel ||
            millis() - sample.measuredAt > 1000) {
            return Error::NativeFailure;
        }
        result = float(sample.distanceMm);
        return Error::None;
    }

    /**
     * @brief DeviceInfoからサーボを除いたセンサー種別を受信順に取り出す。
     * @param sensorTypes 最大20件の種別を受け取る配列。
     * @return 配列へ格納したセンサー件数。未対応種別も長さ検査用に残す。
     */
    size_t copySensorTypes(uint8_t (&sensorTypes)[DeviceInfoMaxLength]) {
        size_t count = 0;
        for (size_t index = 0; index < deviceInfoCount; ++index) {
            if (deviceInfos[index].deviceType != DeviceType::ServoMotor) {
                sensorTypes[count] = static_cast<uint8_t>(deviceInfos[index].deviceType);
                ++count;
            }
        }
        return count;
    }

    /**
     * @brief 登録センサーの可変長通知に必要な容量を求める。
     * @return 通知長。未対応のセンサー種別を含む場合は0。
     */
    size_t deviceTelemetryLength() {
        uint8_t sensorTypes[DeviceInfoMaxLength];
        const size_t count = copySensorTypes(sensorTypes);
        return uroa::wire::TelemetryRecordsLength(sensorTypes, count);
    }

    /**
     * @brief MPUの軸順を機器の値へ変換し、生成codecへ渡す。
     * @param out 最終出力先。
     * @param capacity 容量。
     * @param flags 機器状態。
     * @param sequence 通知番号。
     * @param now 測定時刻。
     * @param sensorTypes 登録順の機器種別。
     * @param sensorCount 個数。
     * @param imuRaw MPUの測定レジスター。
     * @param distanceMm 距離。
     * @return 出力長。失敗なら0。
     */
    size_t makeDeviceTelemetry(uint8_t *out, size_t capacity, uint8_t flags, uint16_t sequence, uint32_t now,
        const uint8_t *sensorTypes, size_t sensorCount, const uint8_t *imuRaw, uint16_t distanceMm) {
        if (out == nullptr || (sensorCount && sensorTypes == nullptr)) {
            return 0;
        }
        uroa::wire::ImuRecord imu{};
        imu.deviceType = uroa::wire::DeviceKind::IMU6Axis;
        bool usesImu = false;
        for (size_t index = 0; index < sensorCount; ++index) {
            if (sensorTypes[index] == uroa::wire::DeviceKind::IMU6Axis) {
                usesImu = true;
            }
        }
        if (usesImu) {
            if (imuRaw == nullptr) {
                return 0;
            }
            // MPU-6050のレジスター順はbig endian。温度2バイトを除いて値へ変換する。
            const auto sensor16 = [](const uint8_t *raw) -> int16_t {
                const uint16_t bits = (uint16_t(raw[0]) << 8) | raw[1];
                return bits >= 0x8000 ? int32_t(bits) - 0x10000 : bits;
            };
            imu.accX = sensor16(imuRaw);
            imu.accY = sensor16(imuRaw + 2);
            imu.accZ = sensor16(imuRaw + 4);
            imu.gyroX = sensor16(imuRaw + 8);
            imu.gyroY = sensor16(imuRaw + 10);
            imu.gyroZ = sensor16(imuRaw + 12);
        }
        const uroa::wire::DistanceRecord distance{uroa::wire::DeviceKind::UltrasonicDistanceSensor, distanceMm};
        const uroa::wire::TelemetryHeader header{
            uroa::wire::TelemetryHeaderLayout::versionDefault, flags, sequence, now};
        const uroa::wire::TelemetryRecordsValues values{imu, distance};
        return uroa::wire::writeTelemetryRecords(out, capacity, header, sensorTypes, sensorCount, values);
    }

    void publishDeviceTelemetry(uint32_t now) {
        uint8_t sensorTypes[DeviceInfoMaxLength];
        const size_t count = copySensorTypes(sensorTypes);
        const size_t length = uroa::wire::TelemetryRecordsLength(sensorTypes, count);
        if (!(length > 0 &&
                length <= controlTransport.maxPayload(static_cast<uint16_t>(uroa::ProtocolChannelId::Telemetry),
                              controlTransport.currentSession()))) {
            stopTelemetry();
            status(length == 0 ? ControlCode::CODE_HARDWARE : ControlCode::CODE_RANGE, 0);
            return;
        }
        uint8_t raw[14];
        const bool needsIMU = hasSensor(DeviceType::IMU6Axis);
        if (needsIMU && (!imu.available || !imu.readRaw(raw))) {
            stopTelemetry();
            status(ControlCode::CODE_IO_ERROR, 0);
            return;
        }
        if (mustStop.load()) {
            return;
        }
        uint8_t packet[DeviceTelemetryMaxLength];
        const size_t written = makeDeviceTelemetry(packet, sizeof packet, stateFlags(), ++sampleSeq, now, sensorTypes,
            count, needsIMU ? raw : nullptr, currentDistanceMm());
        if (written != length) {
            stopTelemetry();
            status(ControlCode::CODE_FORMAT, 0);
            return;
        }
        commonRpc.publish(static_cast<uint16_t>(uroa::ProtocolChannelId::Telemetry), {packet, written},
            controlTransport.currentSession());
    }

    /**
     * @brief サーボ操作の結果を通信の応答コードへ変換する。
     * @param result 共通サーボライブラリーの結果。
     * @return Protocolの受付結果コード。
     */
    ControlCode resultCode(Pca9685Servos::Result result) {
        switch (result) {
            case Pca9685Servos::Result::Ok:
                return ControlCode::CODE_OK;
            case Pca9685Servos::Result::Range:
                return ControlCode::CODE_RANGE;
            case Pca9685Servos::Result::Unavailable:
                return ControlCode::CODE_HARDWARE;
            case Pca9685Servos::Result::NotArmed:
                return ControlCode::CODE_NOT_ARMED;
            case Pca9685Servos::Result::WrongMode:
                return ControlCode::CODE_MODE;
            default:
                return ControlCode::CODE_IO_ERROR;
        }
    }

    /**
     * @brief 指定CHを角度モードで有効化する。
     * @param channel 検証済みCH。
     * @param angle 受信角度を度へ変換した値。範囲はドライバーが検査する。
     * @return 機器操作の結果。
     */
    ControlCode armServoAngle(uint8_t channel, float angle) {
        return resultCode(servos->armAngle(channel, angle));
    }

    /**
     * @brief 指定CHを速度モードで有効化する。
     * @param channel 検証済みCH。
     * @return 機器操作の結果。
     */
    ControlCode armServoSpeed(uint8_t channel) {
        return resultCode(servos->armSpeed(channel));
    }

    /**
     * @brief 角度の移動補間を開始する。
     * @param channel 検証済みCH。
     * @param angle 度単位の目標。
     * @param duration 移動時間ms。
     * @return ドライバーが範囲・有効状態を検査した結果。
     */
    ControlCode moveServo(uint8_t channel, float angle, uint16_t duration) {
        return resultCode(servos->moveAngle(channel, angle, duration, millis()));
    }

    /**
     * @brief 方向付き速度指令を設定する。
     * @param channel 検証済みCH。
     * @param percent 符号と単位を変換した速度指令%。
     * @return ドライバーが範囲・モードを検査した結果。
     */
    ControlCode setServoSpeed(uint8_t channel, float percent) {
        return resultCode(servos->setSpeed(channel, percent));
    }

    /**
     * @brief 指定CHの出力を無効化する。
     * @param channel 検証済みCH。
     * @return 機器操作の結果。
     */
    ControlCode disableServo(uint8_t channel) {
        return resultCode(servos->disable(channel));
    }

    /**
     * @brief 通常経路の全サーボ停止を行う。優先STOPのキュー処理はloop()に残す。
     * @return 停止指令の受付成功。
     */
    ControlCode stopServos() {
        servos->allOff();
        return ControlCode::CODE_OK;
    }

    /**
     * @brief VM指令の共通停止と所有イメージ世代の更新を行う。
     * @details loop()だけで呼ぶ。保持バッファの置換後に旧イメージを読み進めない。
     */
    void resetVmForCommand() {
        bytecodeDebugger.invalidateSnapshot();
        bytecodeVm.stop();
        vmRevision = bytecodeReceiver.programRevision;
        reportedVmState = BytecodeVM::State::Stopped;
    }

    /**
     * @brief 所有コードのVMを開始する。成功は初期化までを示す。
     * @param context 受信元と停止優先の状態。
     * @return 制御権・開始条件とVM初期化の結果。
     */
    ControlCode startProgram(const ControlRpcContext &context) {
        if (!controlTransport.isCurrent(context.session)) {
            return ControlCode::CODE_NOT_ARMED;
        }
        if (!context.allowVmStart || mustStop.load()) {
            return ControlCode::CODE_BUSY;
        }
        resetVmForCommand();
        if (!bytecodeReceiver.program || bytecodeReceiver.programLength == 0) {
            return ControlCode::CODE_NOT_ARMED;
        }
        vmSession = context.session;
        const bool started = bytecodeRpc->bindProgram(context.session) &&
            bytecodeVm.start(bytecodeReceiver.image, bytecodeReceiver.programLength);
        // time()の起点はVMの開始成功直後。仕様はdevice_native.cppのfunction_timeを参照する。
        if (started) {
            nativeDevices->startProgramClock();
        }
        return started ? ControlCode::CODE_OK : ControlCode::CODE_FORMAT;
    }

    /**
     * @brief VM・公開要求と一括開始予約を停止する。保持コードは残す。
     * @param context 受信元と世代。
     * @return 現在の制御権からの停止なら成功。
     */
    ControlCode stopProgram(const ControlRpcContext &context) {
        if (!controlTransport.isCurrent(context.session)) {
            return ControlCode::CODE_NOT_ARMED;
        }
        resetVmForCommand();
        bytecodeRpc->stop();
        return ControlCode::CODE_OK;
    }

    /**
     * @brief 登録済みセンサーの共有通知を開始・停止する。
     * @param rate 生成側が受理した通知Hz。
     * @return 機器登録・測定準備・現在の通信容量を検査した結果。
     */
    ControlCode setStreamRate(uint16_t rate) {
        if (rate) {
            if (!deviceInfoReceived) {
                Serial.println("DeviceTelemetry requires DeviceInfo before STREAM");
                return ControlCode::CODE_FORMAT;
            }
            const size_t length = deviceTelemetryLength();
            if (length == 0) {
                Serial.println("DeviceTelemetry unavailable: unsupported sensor type");
                return ControlCode::CODE_HARDWARE;
            }
            if ((hasSensor(DeviceType::IMU6Axis) && !imu.available) ||
                (hasSensor(DeviceType::UltrasonicDistanceSensor) && !ultrasonicReady.load())) {
                return ControlCode::CODE_HARDWARE;
            }
            if (!(length > 0 &&
                    length <= controlTransport.maxPayload(static_cast<uint16_t>(uroa::ProtocolChannelId::Telemetry),
                                  controlTransport.currentSession()))) {
                Serial.printf("DeviceTelemetry requires ATT MTU >= %u; current=%u\n",
                    static_cast<unsigned>(length + NotificationHeaderLength),
                    static_cast<unsigned>(bluetooth.mtu.load()));
                return ControlCode::CODE_RANGE;
            }
        }
        streamHz = rate;
        setUltrasonicSampling(rate != 0 && hasSensor(DeviceType::UltrasonicDistanceSensor));
        lastSample = millis();
        return ControlCode::CODE_OK;
    }

    constexpr uroa::rpc::ControlServices controlServices{
        {armServoAngle, armServoSpeed, moveServo, setServoSpeed, disableServo, stopServos}, {startProgram, stopProgram},
        {setStreamRate}, controlReplies}; ///< 通信の位置・番号を含めず、型付きの機能サービスを登録する。

    /**
     * @brief loop()の受信元・停止優先状態を生成した振分けへ渡す。
     * @param command 受信時の生成codecで復号した値。
     * @param allowVmStart 停止要求を処理した周回ではfalse。
     * @param session 受信元と接続世代。VM操作の直前にも再照合する。
     */
    void handle(const uroa::rpc::CommandPacket &command, bool allowVmStart, const ControlSession &session) {
        const ControlRpcContext context{session, allowVmStart};
        uroa::rpc::dispatchControl(command, context, controlServices);
    }

}

namespace {
    /**
     * @brief 通信処理を含めず機器とVMを安全停止する。
     * @param stopStream 切断・期限ではtrue。明示STOPは既存STREAMを継続するためfalse。
     */
    void stopOutputs(bool stopStream = true) {
        stoppedThisTick = true;
        bytecodeDebugger.invalidateSnapshot();
        bytecodeRpc->stop();
        commonRpc.cancel(0);
        servos->allOff();
        if (stopStream) {
            stopTelemetry();
        }
    }

    /**
     * @brief 共通転送の前に機能の受付条件だけを検査する。
     */
    uroa::RpcTransferOutcome preparing(void *, uroa::Rpc &, const uroa::RpcContext &request, size_t) {
        using namespace uroa;
        RpcTransferOutcome result;
        result.revision = bytecodeReceiver.programRevision;
        result.state = static_cast<uint8_t>(bytecodeVm.state);
        const auto group = static_cast<TransferGroup>(request.transfer);
        if (group == TransferGroup::Program) {
            result.state = uroa::wire::TransferState::Receiving;
        }
        else if (group == TransferGroup::Registry) {
            bytecodeRpc->stop();
        }
        else if (group == TransferGroup::Breakpoints || group == TransferGroup::Points) {
            if (request.revision != bytecodeReceiver.programRevision || !bytecodeReceiver.image) {
                result.code = RpcCode::Unavailable;
            }
            else if (bytecodeVm.state == BytecodeVM::State::Running) {
                result.code = RpcCode::Busy;
            }
        }
        return result;
    }

    /**
     * @brief 完成した本体を機能へ移す。分割・応答の位置計算は行わない。
     */
    uroa::RpcTransferOutcome committed(
        void *, uroa::Rpc &, const uroa::RpcContext &request, uroa::RpcOwnedBytes &&body) {
        using namespace uroa;
        RpcTransferOutcome result;
        const ControlSession session(request.source, request.generation);
        const auto group = static_cast<TransferGroup>(request.transfer);
        if (group == TransferGroup::Program) {
            resetVmForCommand();
            const auto code = bytecodeReceiver.adopt(std::move(body));
            result.deviceCode = code;
            result.code = code == wire::TransferCode::Ok ? RpcCode::Ok : RpcCode::Device;
            bytecodeDebugger.process(controlTransport.isCurrent(session), session);
            if (result.code == RpcCode::Ok && !bytecodeDebugger.installDeployment()) {
                result.code = RpcCode::Device;
                result.deviceCode = wire::TransferCode::Start;
            }
            if (result.code == RpcCode::Ok && bytecodeReceiver.startRequested) {
                const ControlRpcContext context{session, !stoppedThisTick};
                if (startProgram(context) != ControlCode::CODE_OK) {
                    result.code = RpcCode::Device;
                    result.deviceCode = wire::TransferCode::Start;
                }
            }
        }
        else if (group == TransferGroup::Breakpoints || group == TransferGroup::Points) {
            result.code = request.revision == bytecodeReceiver.programRevision &&
                    bytecodeDebugger.applyPcs({body.data.get(), body.length}, group == TransferGroup::Points)
                ? RpcCode::Ok
                : RpcCode::InvalidArgument;
        }
        else if (group == TransferGroup::Registry) {
            result.code = bytecodeRpc->configure(request, std::move(body));
        }
        else if (group == TransferGroup::Wifi) {
            String json;
            if (body.length != 0 && !json.concat(reinterpret_cast<const char *>(body.data.get()), body.length)) {
                result.code = RpcCode::Busy;
                return result;
            }
            const String response = network.configure(json);
            result.response.data.reset(new (std::nothrow) uint8_t[response.length()]);
            if (!result.response.data) {
                result.code = RpcCode::Busy;
                return result;
            }
            result.response.length = response.length();
            memcpy(result.response.data.get(), response.c_str(), response.length());
        }
        else {
            result.code = RpcCode::Unsupported;
        }
        result.revision = bytecodeReceiver.programRevision;
        result.state = group == TransferGroup::Program ? result.code != RpcCode::Ok ? wire::TransferState::Failed
                : bytecodeReceiver.startRequested                                   ? wire::TransferState::Started
                                                                                    : wire::TransferState::Ready
                                                       : static_cast<uint8_t>(bytecodeVm.state);
        return result;
    }

    /**
     * @brief 生成した要求を機能へ同期配送する唯一の入口。
     */
    uroa::RpcCode dispatch(void *, uroa::Rpc &owner, const uroa::RpcContext &request, uroa::RpcByteView bytes) {
        using Channel = uroa::ProtocolChannelId;
        const ControlSession session(request.source, request.generation);
        if (request.channel == static_cast<uint16_t>(Channel::Command)) {
            const auto command = uroa::rpc::decodeCommandPacket(bytes.data, bytes.length);
            if (Protocol::priorityStop(request.channel, bytes)) {
                stopOutputs(false);
                lastCommand = millis();
                status(ControlCode::CODE_OK, command.sequence);
            }
            else {
                handle(command, !stoppedThisTick, session);
            }
        }
        else if (request.channel == static_cast<uint16_t>(Channel::DeviceInfo)) {
            handleDeviceInfo(bytes.data, bytes.length);
        }
        else if (request.channel == static_cast<uint16_t>(Channel::DebugControl)) {
            bytecodeDebugger.accept(request, bytes);
        }
        else if (request.channel == static_cast<uint16_t>(Channel::RemoteControl)) {
            if (request.run == bytecodeRpc->run) {
                bytecodeRpc->stop();
            }
            return owner.acknowledge(request);
        }
        return uroa::RpcCode::Ok;
    }
}

/**
 * @copydoc uroa::beginDiagramServices
 */
bool uroa::beginDiagramServices(const DiagramConfig &config) {
    if (servos || config.name.isEmpty()) {
        return false;
    }
    settings = config;
    // 起動時の無出力を切り分けるため、機器準備と通信開始の到達点を出力する。
    Serial.println("services: creating devices");
    servos.reset(new Pca9685Servos(Wire, settings.servo));
    ultrasonic.reset(new HcSr04(settings.ultrasonic));
    nativeDevices.reset(new DeviceNative(
        Wire, *servos, imu, {nativeDistanceReady, enableNativeDistance, readNativeDistance}, settings.display));
    nativeApi = device_api::makeNativeApi(*nativeDevices);
    bytecodeRpc.reset(new BrowserService(bytecodeVm, nativeApi, controlTransport, commonRpc));
    Serial.printf("services: starting I2C SDA=GPIO%d SCL=GPIO%d\n", settings.sda, settings.scl);
    const bool i2c = Wire.begin(settings.sda, settings.scl);
    nativeDevices->i2cReady = i2c;
    Wire.setClock(100000);
    Wire.setTimeOut(30);
    if (i2c) {
        servos->begin();
        imu.begin();
    }
    Serial.printf("services: devices ready, I2C=%s\n", i2c ? "OK" : "FAILED");
    bytecodeVm.bindNativeApi(&nativeApi);
    if (settings.ultrasonic.triggerPin >= 0 && settings.ultrasonic.echoPin >= 0) {
        ultrasonicSamples = xQueueCreate(1, sizeof(UltrasonicSample));
        if (ultrasonicSamples && xTaskCreate(ultrasonicTask, "hc-sr04", 3072, nullptr, 1, nullptr) != pdPASS) {
            vQueueDelete(ultrasonicSamples);
            ultrasonicSamples = nullptr;
        }
    }
    TransportConfig transports;
    transports.ble = &bluetooth;
    transports.wifi = &network;
    TransportCallbacks callbacks;
    callbacks.received = [](void *, uint16_t channel, RpcByteView bytes, const ControlSession &session) {
        const auto code = commonRpc.enqueue(channel, bytes, session);
        if (code != uroa::RpcCode::Ok) {
            Serial.printf("RPC enqueue failed: ch=%u len=%u code=%u\n", unsigned(channel), unsigned(bytes.length),
                unsigned(code));
            mustStop.store(true);
        }
    };
    callbacks.sent = [](void *, uint32_t id, uroa::RpcCode code, const ControlSession &session) {
        commonRpc.sent(id, code, session);
    };
    callbacks.changed = [](void *, TransportState state, const ControlSession &session, uroa::RpcCode) {
        if (state != TransportState::Ready) {
            commonRpc.invalidate(session);
            mustStop.store(true);
        }
    };
    controlTransport.begin(transports, callbacks);
    RpcBindings bindings;
    bindings.dispatch = dispatch;
    bindings.preparing = preparing;
    bindings.committed = committed;
    bindings.urgentStop = Protocol::priorityStop;
    commonRpc.begin(controlTransport, bindings);
    WifiNetwork::Config wifi;
    wifi.name = settings.name;
    wifi.connectionKey = settings.connectionKey;
    WifiNetwork::Callbacks wifiHooks;
    wifiHooks.session = [](bool connected, uint32_t) {
        if (!connected) {
            resetDeviceInfo.store(true);
        }
        mustStop.store(true);
    };
    wifiHooks.startBLE = [] {
        bluetooth.start();
    };
    wifiHooks.stopBLE = [] {
        bluetooth.stop();
    };
    wifiHooks.cameraBegin = [] {
        cameraBegin();
    };
    wifiHooks.cameraAvailable = [] {
        return cameraReady.load();
    };
    wifiHooks.cameraServe = [](httpd_req_t *request) {
        cameraServe(request);
    };
    Serial.println("services: starting Wi-Fi");
    network.begin(wifi, wifiHooks);
    BleTransport::Config ble;
    ble.name = settings.name;
    ble.passkey = settings.passkey;
    ble.preferredMtu = std::max<size_t>(247, DeviceTelemetryMaxLength + NotificationHeaderLength);
    BleTransport::Callbacks bleHooks;
    bleHooks.session = [](bool, uint32_t) {
        if (!network.connected.load()) {
            resetDeviceInfo.store(true);
        }
        mustStop.store(true);
    };
    Serial.println("services: starting BLE");
    bluetooth.begin(ble, bleHooks);
    lastCommand = millis();
    return true;
}

/**
 * @copydoc uroa::tickDiagramServices
 */
void uroa::tickDiagramServices() {
    stoppedThisTick = false;
    controlTransport.tick(millis());
    if (mustStop.exchange(false)) {
        stopOutputs();
        if (resetDeviceInfo.exchange(false)) {
            deviceInfoCount = 0;
            deviceInfoReceived = false;
        }
        lastCommand = millis();
    }
    const auto session = controlTransport.currentSession();
    bytecodeDebugger.process(controlTransport.isCurrent(session), session);
    commonRpc.tick(millis());
    RpcCompletion completion;
    while (commonRpc.takeResult(completion)) {
        bytecodeRpc->completed(completion);
    }
    const uint32_t now = millis();
    if (controlTransport.isCurrent(session) && now - lastCommand > settings.heartbeatMs) {
        stopOutputs();
        network.stopControl();
    }
    const int failedChannel = servos->tick(now);
    if (failedChannel >= 0) {
        status(ControlCode::CODE_IO_ERROR, 0, failedChannel);
    }
    if (controlTransport.isCurrent(session) && streamHz && now - lastSample >= 1000 / streamHz) {
        lastSample = now;
        publishDeviceTelemetry(now);
    }
    network.tick();
    runBytecode(stoppedThisTick);
    bytecodeDebugger.publishState();
}
