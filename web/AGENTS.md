# uroa-py Web 作業案内

diagramによるブロック編集、Pythonの編集・解析・生成・ブラウザーC++ VM実行、ESP32転送・実行・デバッグを扱う。[README](README.md)、[構成](docs/architecture.md)、[独立化の記録](docs/web-independence.md)を参照する。

## 実装と配置

- [コーディング規約](docs/coding-style.md)に従う。4スペース、分岐・ループは必ず波括弧、1行1文・1変数宣言。日本語コメントを基本とする。
- 生徒が処理の流れとデータの変化を追える、できるだけ単純な実装にする。将来の拡張だけを理由に抽象層・設定方式・状態管理を増やさない。
- 新規・変更仕様は該当するソースコメントへ記述する。ファイル全体の責務だけを先頭に書き、関数固有の仕様は宣言の近くへ置く。複数ファイルの契約は中心となるソースに記載する。
- `diagram/index.html` と `diagram/ts/main.ts` が専用入口。`shared/lifecycle.ts` が起動・停止・逆順の破棄を担当する。
- Colab版の入口は `diagram/ts/colab-main.ts`。`scripts/build-colab.mjs`が同じHTML・TSから単一HTMLを生成する。`shared/assets.ts`が通常の公開資産とColabの埋込み資産を接続する。通常版のWorker・Wasm・ESP32経路を削除しない。
- `diagram/ts` がブロック・Python・通信、`diagram/rpc` がRPC定義と生成器、`diagram/python/device.pyi` が機器APIの正本。
- `shared/core`・`shared/i18n`・`shared/canvas.ts` が共通処理。`shared/parser` はCalcBlock／CompareBlockの数式解析。Python用parserは `diagram/ts/python/parser.ts`。
- `public/diagram` と `public/i18n` は画像・教材・翻訳・Wasm等の実行資産。動的参照もあるのでimportだけで削除を判断しない。movie・game・WebGPUの再生ブロックと関連機能は削除済み。Python VM・数値カーネル・ESP32通信・CalcBlock・PlotBlock・音声を維持する。
- 共通処理は通常のTSモジュールに置く。npm workspaceやパッケージへ分割しない。`lib` は旧生成JS用の名前であり手書き処理に使わない。現在の型チェックは `noEmit`。

## 作業と検証

- 作業前にGit状態と仕様コメントを確認し、既存変更を保持する。
- `npm.cmd ci`、`npm.cmd run verify` が基本。verifyはRPC生成物照合・型チェック・公開ビルド・成果物の静的確認。ブラウザー・機器・外部サービスの動作成功を意味しない。
- Colabの配布物は `npm.cmd run verify:colab` で生成・静的確認する。Colab版のPython実行先はネイティブC++ホスト。数値カーネル・Remote・ステップデバッグは対象外として明示し、通常版は維持する。
- 新規の模擬テストは指示があるまで追加・実行しない。機能変更に必要なビルドと静的確認を行う。
- ESP32は `../platforms/esp32`、共通C++は `../runtime`。RPC照合はWebと同じリポジトリー内のC++生成物も確認する。通常のWebビルドは生成・ファームウェアビルド・Uploadを行わない。
- ESP32を変更する別作業では、platforms/esp32/AGENTS.mdとplatformio.iniを読み、現在のdefault_envsを使う。VM資産の再生成は [ビルド手順](docs/build-and-test.md) を参照する。
- APIキーやパスワードを成果物・保存データ・ログへ追加しない。
