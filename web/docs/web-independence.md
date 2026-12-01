# Web独立化の記録

この資料はWeb独立化と再生ブロック削除時点の記録。ESP32取込み後の現在の配置・生成先は[全体配置](../../docs/project-layout.md)を参照する。以下の「別ESP32」等は当時の構成。

2026-12-01（日本時間）。Web側を独立させた後、ユーザー指定によりPython VMと無関係な3種類の再生ブロックと関連機能を削除した。

## 現在の範囲

diagramのブロック編集、Pythonの編集・解析・生成・ブラウザーC++ VM実行、ESP32転送・実行・デバッグを管理する。CalcBlock／CompareBlock、PlotBlock、音声・カメラ・AI・機器ブロックは維持する。

削除したもの:

- PlayMovieBlock・PlayGameBlock・PlayWebGPUBlockのクラス、ツール登録、復元登録、アイコン。
- initGame・initWebGPU・initMovieと停止・破棄接続、再生画面への切替処理、HTMLレイヤー・専用CSS。
- sharedのgame・movie・webgpu・firebase・plane・algebra・layout。使用者がなくなった共通グリッドUIも削除した。
- game・movie・WebGPU・Firebase・planeの公開資産、WebGPU教材生成ツール・専用資料、dagre・Vizの読込み。
- 数式parserの旧教材再生用描画入口とKaTeX。数式解析・評価は維持した。
- npmのfirebase・gl-matrix・katex、型依存の@webgpu/types・@types/katex、対応するVite／TSエイリアス。

文字・翻訳・音声の初期化はmovieからdiagramのmain.tsへ移した。従来gameで設定していた数式解析モードもmain.tsで設定し、残存ブロックの動作条件を維持する。仕様は [main.ts](../diagram/ts/main.ts)、[index.ts](../diagram/ts/index.ts)、[procedure.ts](../diagram/ts/procedure.ts) のコメントを参照する。

現在のツールは24種類。固定番号18〜20は再利用せず、残る番号を保持する。保存形式はブロック型名による配列を継続し、削除した3種類を含む旧保存図は復元対象外。同梱教材JSON19件には3種類の使用はない。

## 削減量

削除直前の既存distと、削除後に生成したdistを比較する。容量は非圧縮・source map込み。npmはlock内の依存パッケージ数。

| 指標 | 3ブロック削除前 | 削除後 |
|---|---:|---:|
| npm依存パッケージ | 182 | 106 |
| 公開成果物ファイル | 384 | 92 |
| 公開成果物の合計byte | 87,637,534 | 63,430,782 |
| 画面側の主JS byte | 3,560,342 | 1,062,768 |
| publicの実行資産 | 309 | 77 |

初回独立化時は、再生ブロックを維持する当初条件で依存を残していた。今回の削除指示に従い、その依存を除去した。元uroa全体の最初の成果物は97,630,862 byteだった。

## 維持する大きな依存

- Binaryen・Wasmer・fflate・wcc: Pythonの数値カーネルをブラウザーでC→Wasmへ生成・最適化するために必要。WebGPUの再生処理とは独立している。BinaryenのJS約14.8MBとsource map約33.2MBは残る。
- Plotly: PlotBlockの時系列グラフに必要。
- shared/parser: CalcBlock／CompareBlockの数式解析に必要。Pythonのparserとは別。
- shared/i18n・core・canvas: 音声、識別文字、ベクトル、DOM操作、キャンバスを担当する。

公開用source mapを省けば配布容量は減るが、今回は既存のデバッグ性を維持した。

## Git・元リポジトリー・ESP32

作業開始時のGitは追跡変更なし。ルートの.gitで管理し、web/.gitはない。履歴・Git構成は変更していない。元のD:/usr/prj/uroaとD:/usr/prj/esp32も変更していない。コミット・push・公開・ファームウェア書込みはしていない。

前回の独立化時に保持したローカル設定はweb/tmp/legacy-localに残している。今回、新たに既存ローカルファイルを移動していない。

RPC定義・生成器、device.pyi、Python Worker・VMの資産は維持した。通常のWebビルドはESP32へ書き込まない。C++生成物も扱う場合は--esp32-dirで対象を明示する。ブラウザーVMの再ビルド時は別ESP32内のbrowser/build.pyへ--outputで現在のpublic/diagram/runtime/v1を指定する。今回、VM自体は再ビルドしていない。

## 確認と限界

- クリーンなnpm ci、型チェック、Vite公開ビルド、成果物の静的確認が成功。
- importと再exportの静的な到達関係を確認し、残存sharedに未到達のTSファイルはない。Python／Worker／ESP32通信への依存を保持している。
- publicの全77ファイルの一致、教材一覧とPython参照、Worker2本、VM／コンパイラーのbyte数・SHA-256・ライセンスを確認。
- 削除した再生ブロック名・起動処理・モジュール参照が実装へ残っていないことを確認。
- Viteの警告は既存のBinaryenによるnode:moduleのブラウザー外部化。gameのimport混在警告は削除により解消。
- ブラウザー操作、BLE/Wi-Fi、実機、音声、AI通信、VMの実行・停止は未確認。新規の模擬テストは作成・実行していない。

[ビルド手順](build-and-test.md)、[作業案内](../AGENTS.md)、[構成](architecture.md)を参照する。
