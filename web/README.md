# uroa-py Web

diagram専用の教材環境です。ブロック編集、Pythonの解析・生成、ブラウザーVM、ESP32転送・デバッグを一緒に管理します。Python VMと無関係なmovie・game・WebGPUの再生ブロックは削除しました。

```powershell
cd D:/usr/prj/uroa-py/web
npm.cmd ci
npm.cmd run dev
```

Node.js 22.12以降。ルートURLから `/diagram/index.html` へ検索条件を保って移動します。HTMLもViteの入力なので、`file://` で直接開かずHTTPで配信してください。現在のfetch・機器連携は配信ルートを基準にします。

| 配置 | 内容 |
|---|---|
| `diagram/index.html`、`diagram/ts/main.ts` | 画面と起動入口 |
| `diagram/ts` | ブロック、Python、VM Worker、ESP32通信 |
| `diagram/rpc`、`diagram/python` | RPC・機器APIの正本と生成器 |
| `shared` | 用途別の通常のTypeScriptモジュール |
| `public` | 翻訳、教材、画像、ブラウザーVM・コンパイラー |
| `scripts` | 公開成果物確認、アイコン・ライセンス生成 |
| `docs/diagram` | 既存機能の操作・設計資料。仕様はソースコメントが正本 |

`npm.cmd run verify` で型チェック・公開ビルド・静的確認、`npm.cmd run preview` で `dist/` を配信します。通常のWebビルドにPython・PlatformIO・Emscriptenは不要です。

Colab版は `npm.cmd run verify:colab` で単一HTML・共有VMソース内包のノートブックを生成します。通常版とは別の成果物で、HTTPサーバーを使わずColabの出力欄へ表示します。[Colabの手順](../platforms/colab/README.md)を参照してください。

音声API、BLE・カメラ、AI通信等はブラウザー能力や外部サービスに依存します。Firebase教材管理、game・movie・WebGPUの初期化・画面・資産は含みません。Plotlyによるグラフ表示とPython数値カーネルのC／Wasm生成は維持しています。

[ビルド手順](docs/build-and-test.md)、[作業案内](AGENTS.md)、[構成](docs/architecture.md)、[独立化の記録](docs/web-independence.md)を参照してください。
