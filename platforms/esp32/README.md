# ESP32教材と専用ライブラリー

元ESP32リポジトリーからコピーしたPlatformIOアプリと機器・通信ライブラリーです。現在のアプリは [diagram-control](app/diagram-control/README.md)。元の別リポジトリーとの相対配置には依存しません。

```text
platforms/esp32/
├─ app/diagram-control/   # 起動・基板設定・PlatformIO
├─ lib/                  # BLE・Wi-Fi・機器・transport・Rpc・services
├─ bin/                  # SDK参照短縮・既存の書込み／serial補助
└─ docs/                 # ESP32の構成と検証履歴

runtime/vm/              # ESP32とブラウザーで共有するVM（リポジトリールート配下）
runtime/protocol/        # 共通のProtocol・wire型・codec
platforms/browser/       # 共有VMのEmscriptenホスト
```

VS Codeでアプリを開き、PlatformIOを使用します。現在のdefault_envsを確認してから、ビルドだけを行います。

```powershell
cd app/diagram-control
Get-Content platformio.ini
pio run -j 1
```

**bin/build.ps1はビルド後にuploadも行います。** ビルド検証では実行せず、書込みを明示した場合だけ使用してください。reset.ps1・serial.ps1も必要な操作を依頼されたときに使います。

| 配置 | 担当 |
|---|---|
| [runtime/vm](../../runtime/vm/README.md) | 共有VM・heap・形式・NumPy・生成device API |
| [runtime/protocol](../../runtime/protocol/README.md) | 共通型・生成codec・Protocol |
| [services](lib/services/README.md) | 機器・プログラム・デバッグ・ブラウザー接続 |
| [transport](lib/transport/README.md)・[rpc](lib/rpc/README.md) | ESP32の送受信・要求・転送・期限管理 |
| [ble](lib/ble/README.md)・[wifi](lib/wifi/README.md) | GATT・Wi-Fi・NVS・HTTP／WebSocket |
| [camera](lib/camera/README.md) | XIAOカメラ |
| [servo](lib/servo/README.md)・[imu](lib/imu/README.md)・[ultrasonic](lib/ultrasonic/README.md)・[display](lib/display/README.md) | 機器ドライバー |
| [protocol-legacy](lib/protocol-legacy/README.md) | 保存専用の旧実装。現行アプリでは使用しない |

依存は各library.jsonに記載し、PlatformIOがアプリのsymlink参照から解決します。C++の宣言はinclude、実装はsrcに置きます。詳細は [全体配置](../../docs/project-layout.md)、[作業案内](AGENTS.md)、[C++規約](../../docs/coding-style.md)、[ビルド記録](docs/build-and-test.md)を参照してください。

コピー・配置変更によって他のArduinoマイコン対応を実装したわけではありません。ビルド成功と実通信・機器動作は分けて扱います。[LICENSE](LICENSE)、[元ライブラリーの表記](lib/LICENSE)を保持しています。
