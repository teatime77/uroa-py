# Web独立化の記録

2026-12-01（日本時間）。Web側の独立化を実装した。ESP32ソースの取込み、他プラットフォームへのVM移植は次の作業。

## Gitと元リポジトリー

- 作業開始時のuroa-pyは追跡変更なし。ルートの `.git` で管理し、`web/.git` は存在しなかった。履歴・Git構成は変更していない。
- 元uroaには未追跡の `docs/gemini/` があり、元ESP32は追跡変更なし。どちらも変更していない。
- 既存の無視対象ローカル設定 `firebase/.firebaserc` と `movie/.vscode/launch.json` は内容を保持して `web/tmp/legacy-local/` へ退避した。
- コミット・push・公開・ファームウェア書込みはしていない。

## 整理した範囲

専用入口を `diagram/index.html`・`diagram/ts/main.ts` に置き、ルートは検索条件を保ってdiagramへ移動する。5アプリ選択と公開HTMLの後置換、旧workspace・参照ビルド・各モジュールのpackage/configを削除した。型確認はnoEmit。

必要な処理を `shared/core`（共通関数・ベクトル）、`shared/ui`、`shared/canvas.ts`、`shared/i18n`、数式処理、再生・教材管理へ移した。AbstractCanvasはplaneの公開入口から切り離し、algebraの起動・開発用proof入口も式変形から分離した。通常のTSモジュールであり、npmパッケージ分割や新しい抽象層は追加していない。

参照のないlesson・media・plot、実験コード、旧5アプリ回帰テスト、不要な公開画面・画像・音声を削除した。movie・game・WebGPUのブロックとレイヤーは維持した。重複CDN・gl-matrix配布JSを外し、行列は既存npm依存を使用する。movieメニューは既存のイベント登録へIDで接続し、使われていない旧ダイアログを削除した。数式出力は開発専用POSTからブラウザーのファイル保存へ移した。

Pythonの通常起動から開発用 `a.py` の取得・解析を削除した。PythonBlockの編集・解析・生成・実行・F9デバッグの処理は維持した。WebGPUの画像・WGSL・schema・package取得先は `/webgpu/` に揃えた。Firebase教材一覧の画像と別タブで開く教材URLも現在の入口へ合わせた。

cloneに入っていなかった教材JSON19件と、それらが示すPythonソース4件を元uroaから不足分だけ補った。元から追跡されていたPython3件と合わせて、Python一覧は7件。既存ファイルは補充時に上書きしていない。教材をGit除外する設定は外した。

## 削減量

不足教材を補って変更前verifyが通った状態と比較する。容量は非圧縮で、source mapも含む。

| 指標 | 変更前 | 変更後 |
|---|---:|---:|
| npm ciで追加したパッケージ数 | 330 | 182 |
| TypeScriptソース数（生成宣言を含む、node_modules/lib/distを除外） | 248 | 235 |
| 公開成果物ファイル数 | 414 | 384 |
| 公開成果物の合計byte | 97,630,862 | 87,637,534 |
| 画面側の主JS byte | 3,606,533 | 3,560,342 |

## 残る大きな依存と選択肢

| 依存 | 残す理由 | 今後の削減方法 |
|---|---|---|
| movie → plane・algebra・layout・Firebase・Viz | 現行画面は図形再生と教材グラフ・認証・編集を一緒に初期化する。planeの登録表も再生データの復元に必要 | 再生専用初期化を編集・クラウド管理から分離する。編集等の機能を残して別入口へ移す設計が必要 |
| game | 計算・図形・グラフ・教材データと画像を再生する | 画像の容量最適化、教材の明示的な配布範囲の決定 |
| WebGPU | ブロックからのpackage再生に加え、同じレイヤーのボタン・schema URL・デバッグ操作が既存機能 | デモ別に動的読込みを分ければ初回読込みは減る。配布総量を減らすには教材の選択が必要 |
| Plotly | PlotBlockのグラフ描画で使う | 描画機能の要件を決めて配布版を絞る |
| Binaryen・Wasmer・fflate・wcc | Pythonの数値カーネルをブラウザーでC→Wasmへ変換・最適化する | VM実行だけに限定すれば除去可能だが、現在のCコンパイル機能に影響するため今回維持 |
| 翻訳12言語・図形画像・教材JSON | 動的URL・型名・教材データ・ユーザーの選択で参照する | 言語・教材の範囲を明示して絞る場合に削減可能 |

BinaryenのJSは約14.8MB、source mapは約33.2MBで、成果物容量の大きな部分を占める。主JSの減少が小さいのは、図形・数式・再生・クラウド連携を維持したため。公開用source mapを省けば配布容量は減るが、今回は従来のデバッグ性を維持した。初期化を遅らせる設計は今回追加していない。

## ESP32との配置・生成の境界

- RPCの `.proto` と生成器は `web/diagram/rpc`。既定はWeb8ファイルだけを対象とし、C++も対象にする場合は `--esp32-dir <path>` を明示する。相対配置の推測を外した。
- `device.pyi` とPython生成器は `web/diagram/python`。既定はWebのdevice-api.jsonだけ。C++出力は同じ `--esp32-dir` または既存の出力先2引数で指定する。
- 元ESP32の `app/diagram-control/browser/build.py` は `--output` を必須としており、その出力先を `uroa-py/web/public/diagram/runtime/v1` に指定すればよい。内部のVM・Protocol参照はESP32内で完結する。今回は生成済みWasm等を保持し、VM再ビルドはしていない。
- Python/VMのABI、RPCの形式・UUID・番号、C++生成内容は変更していない。コードの `uroa` 名前空間・wire上の名称は既存通信の契約として維持する。

## 確認結果と境界

- 削除前: 型チェック成功。初回ViteはGit除外されたdataフォルダー欠落で失敗。不足教材を補ってverify成功。
- 独立化後: クリーンな `npm.cmd ci`、`npm.cmd run verify` 成功。Web本体・Vite設定・WebGPU生成ツールの型を確認した。
- 成果物: HTML/CSS、public309ファイルの一致、教材一覧とPython参照、WebGPU固定URL、Worker2本、VM/コンパイラーmanifestのbyte数・SHA-256・ライセンスを静的確認した。
- RPC: `--check --esp32-dir D:/usr/prj/esp32` で33メソッド・Web/C++20ファイルが一致。device APIもJSONとC++2ファイルが一致。いずれも読取り照合のみ。
- Viteの既存警告はBinaryenのnode:module外部化とgameの静的/動的import混在。ビルドは成功するが、ブラウザーWorkerの実行成功はこの結果だけでは断定しない。
- ブラウザー操作、Firebase/CDNの到達性、BLE/Wi-Fi、実機、音声、GPU描画、VMの実行・停止は未確認。新規模擬テストは作成・実行していない。

[ビルド手順](build-and-test.md)、[作業案内](../AGENTS.md)、[構成](architecture.md)を参照する。
