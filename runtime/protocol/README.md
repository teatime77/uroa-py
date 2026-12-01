# UroaProtocolCore

web/diagram/ts/protocolと左右対称なProtocolを実装する。

- [uroa_protocol.h](include/uroa_protocol.h)：要求・結果・通知・段階転送・値のencode／decode、channel情報、優先STOP識別。
- [protocol_types.h](include/protocol_types.h)：共通Code、byte列、メソッド参照、出力領域、経路情報。
- [uroa_protocol.cpp](src/uroa_protocol.cpp)：12個の公開メソッドを生成codecへ接続する。
- [protocol_messages.generated.h](include/protocol_messages.generated.h)：型付きメッセージと固定領域。
- [protocol_constants.generated.h](include/protocol_constants.generated.h)：番号と共通上限。
- [protocol_codec.generated.h](include/protocol_codec.generated.h)・[実装](src/protocol_codec.generated.cpp)：両方向の変換とchannel情報。
- [protocol_codec_support.h](include/protocol_codec_support.h)・[実装](src/protocol_codec_support.cpp)：領域・UTF-8検査とlittle endianの共有処理。

生成元は[protocol.proto](../../web/diagram/rpc/protocol.proto)と参照先、生成器は[protocol-generator.mjs](../../web/diagram/rpc/protocol-generator.mjs)。APIと領域の使い方は[uroa_protocol.hのコメント](include/uroa_protocol.h)を参照する。通信形式を手書きで重複定義しない。

uroa-pyのルートで次を実行する。

```powershell
node web/diagram/rpc/generate.mjs
node web/diagram/rpc/generate.mjs --check
```

旧protocolの8ファイルは[protocol-legacy](../../platforms/esp32/lib/protocol-legacy/README.md)に内容を変えず保存した。現行アプリと生成器は共通のruntime/protocolを参照し、退避先は保存専用とする。

依存はC++標準ヘッダーだけ。Protocol単体の検証記録は[uroaのビルド記録](../../web/docs/build-and-test.md)を参照する。transport・Rpc・servicesへ接続済み。BLE／Wi-Fi・実機の動作確認はビルドと分けて記録する。
