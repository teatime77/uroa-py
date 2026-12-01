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
| UI配置・キャンバス入力 | `shared/ui`、`shared/canvas.ts`、`shared/layout` |
| 翻訳・音声 | `shared/i18n` |
| 数式解析・式変形 | `shared/parser`、`shared/algebra` |
| 再生ブロック | `shared/movie`、`shared/game`、`shared/webgpu` |
| movieの図形・教材管理 | `shared/plane`、`shared/firebase` |
| 静的実行資産 | `public/diagram`、`public/game`、`public/movie`、`public/plane`、`public/firebase`、`public/i18n`、`public/webgpu` |

sharedの各フォルダーはnpmパッケージではなく、単一のTypeScript型チェックとViteビルドに含まれる。独立したalgebra・plane・game・movie・WebGPUのアプリ画面やURL選択処理は持たない。再生画面はdiagramのレイヤーとして残る。

ESP32側は [別リポジトリー](../../../esp32/README.md)。ブラウザー用VM資産はその共通C++ VMから生成済みのものを `public/diagram/runtime/v1` に保持する。ESP32ソースの取込みと他プラットフォームへのVM移植は未実施。
