# ライブラリーの構成とAPI

ESP32専用ライブラリーはlib、教材アプリはappへ置く。VMと共通Protocolはuroa-pyルートのruntimeに置く。宣言とメンバーはinclude/*.h、実装はsrc/*.cpp。現行の[diagram-control](../app/diagram-control/README.md)は基板設定と起動だけをappに置く。

| 層 | 担当・参照先 |
|---|---|
| [protocol](../../../runtime/protocol/README.md) | .protoから生成した通信型・配置・経路・照合と、両端で同じProtocol |
| [transport](../lib/transport/README.md) | 接続元・世代、channel、一件のI/O。受信と送信終了をRpcへ渡す |
| [rpc](../lib/rpc/README.md) | 要求と結果、所有待ち列、共通uint8送受信、期限・取消。機器を知らない |
| [services](../lib/services/README.md) | 機器・プログラム・デバッグ・Browser公開表の機能と生成した配送の接続 |
| [vm](../../../runtime/vm/README.md) | VM・heap・format・NumPy・生成したnative API。ブラウザーWasmとも共有 |
| [ble](../lib/ble/README.md)・[wifi](../lib/wifi/README.md) | GATT、認証、Wi-Fi、NVS、HTTP／WebSocket。VMに触れない |
| [camera](../lib/camera/README.md) | XIAOの画像取得。配信認証はWi-Fiが担当 |

protocol-legacyは以前の内容の保存先で、現行アプリと生成器から参照しない。生成元はweb/diagram/rpcに一組だけ置く。生成物へ手を加えず、生成器と.protoを更新して再生成する。

機器ドライバーは[servo](../lib/servo/README.md)、[imu](../lib/imu/README.md)、[ultrasonic](../lib/ultrasonic/README.md)、[display](../lib/display/README.md)をサービスから使用する。PWM、測定、補間、描画と、通信の進行を分離する。

通信タスクはRpc::enqueueへ入力を保持するだけで、VM・I2Cを操作しない。制御ループがtickし、生成した接続から機能を呼ぶ。領域はsentまで保持し、完成した本体は所有を移す。公開atomicは参照のみとし、接続イベントと操作メソッドが更新する。

教材として単純な制御の流れを優先する。追加CRC・自動再送・動的指紋と、機器ごとの待ち列・転送期限は持たない。外部入力の長さ・容量・対応と機器の意味検証は、それぞれの所有する境界へ置く。

詳細仕様は各ソースのコメント、全体APIと後続の言語・VM拡張は[RPC仕様](../../../web/docs/diagram/python/rpc-specification.md)、ビルドと未確認範囲は[検証記録](build-and-test.md)を参照する。ビルド成功を実通信・実機の確認と混同しない。
