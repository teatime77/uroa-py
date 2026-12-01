# 実行環境ごとのホスト

| 配置 | 現在の状態 |
|---|---|
| [browser](browser/README.md) | 既存のEmscriptenホストとビルド |
| [esp32](esp32/README.md) | コピーしたPlatformIOアプリと機器・通信処理 |
| [raspberry-pi](raspberry-pi/README.md) | 追加先の案内のみ |
| [pico](pico/README.md) | Raspberry Pi Picoの追加先の案内のみ |
| [colab](colab/README.md) | 単一HTML・ノートブック生成、Linux用C++ホスト。Colab実画面は確認待ち |

各環境にはVMを起動する入口、標準出力・時刻・機器との接続、その環境のビルド手順を置きます。VM本体と共通Protocolは[../runtime](../runtime/README.md)を使います。未実装の環境について、共通アダプターや設定方式はまだ追加していません。
