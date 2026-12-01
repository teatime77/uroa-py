# uroa-py Webの構成

Webの公開入口は `diagram/index.html`。ルートの `index.html` は検索条件を維持してこの画面へ移動する。ビルド設定の正本は [vite.config.ts](../vite.config.ts)、初期化順と終了時の責務は [main.ts](../diagram/ts/main.ts) と [lifecycle.ts](../shared/lifecycle.ts) のコメントを参照する。

| 処理 | 主なソース |
|---|---|
| 編集・実行・保存 | `diagram/ts/index.ts`、`canvas.ts`、`runtime.ts`、`json-util.ts` |
| Python解析・生成・デバッグ | `diagram/ts/python` |
| ESP32との通信 | `diagram/ts/ble-wifi`、`protocol`、`transport`、`rpc` |
| RPC定義・生成 | `diagram/rpc` |
| device API定義・生成 | `diagram/python` |
| 共通関数・ベクトル | `shared/core` |
| UI配置・キャンバス入力 | `diagram/ts/ui.ts`、`shared/canvas.ts` |
| 翻訳・音声 | `shared/i18n` |
| CalcBlock／CompareBlockの数式解析 | `shared/parser` |
| 静的実行資産 | `public/diagram`、`public/i18n` |

sharedの各フォルダーはnpmパッケージではなく、単一のTypeScript型チェックとViteビルドに含まれる。Python VMと無関係なmovie・game・WebGPUの再生ブロック、起動・停止接続、画面レイヤーは削除した。Firebase・plane・algebra・layoutも含まず、diagramだけを起動する。文字・翻訳・音声と数式解析モードはmain.tsで共通初期化する。

ESP32は同じuroa-pyのplatforms/esp32、共有C++ VMとProtocolはruntime、ブラウザー用C++ホストはplatforms/browserにある。[配置と生成先](../../docs/project-layout.md)を参照する。ブラウザーの生成済み資産はpublic/diagram/runtime/v1。他環境のVMホストは未実装。
