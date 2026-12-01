# 共有C++ランタイム

- [vm](vm/README.md): ESP32とブラウザーが使う同じVM・heap・形式・NumPy・生成device API。
- [protocol](protocol/README.md): VMが参照するwire型と、共通の型・codec・Protocol。

両ライブラリーはC++標準ヘッダーに依存します。機器実装はplatforms/esp32/lib/services、ブラウザーとの接続はplatforms/browserにあります。将来のホストもこのソースを共有し、VMをコピーしません。他環境への移植は未実施です。

PlatformIO向けlibrary.jsonは既存のものを保持しています。新しいCMake等のビルド方式は、対象ホストを実装する時点で追加します。

[全体の配置](../docs/project-layout.md)、[C++規約](../docs/coding-style.md)、[ライセンス](LICENSE)を参照してください。
