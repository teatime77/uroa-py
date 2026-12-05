# uroa-py 作業案内

教材用Python開発環境。Webは `web/`、共通C++は `runtime/`、実行環境固有のホスト・機器処理は `platforms/`。[配置と生成先](docs/project-layout.md)を参照する。

- 生徒が処理とデータの変化を追える単純な実装を優先する。仮想的な将来対応の抽象層・設定・状態管理は増やさない。
- Web作業は [web/AGENTS.md](web/AGENTS.md) と [Web規約](web/docs/coding-style.md)、C++作業は [C++規約](docs/coding-style.md) と [.clang-format](.clang-format) を読む。ESP32の作業前に [専用案内](platforms/esp32/AGENTS.md) も読む。
- VMとProtocolはruntimeに一組だけ置く。Colabは [専用案内](platforms/colab/README.md) に従い、Webで単一HTML・ノートブックを生成する。Linux用ホストの検証とColab実画面の確認を区別する。Raspberry Pi・Picoは案内のみ。
- 既存の作業中の変更を保持する。Gitはルートで一元管理し、履歴・入れ子・サブモジュールの変更は独断で行わない。元のD:/usr/prj/uroa・D:/usr/prj/esp32は変更しない。
- 仕様はソースコメントに記載し、ファイル全体の責務だけを先頭へ置く。共通化のためだけの抽象層は作らない。
- RPCは `web/diagram/rpc`、device APIは `web/diagram/python/device.pyi` が正本。生成器は既定で同じuroa-py内のWeb・runtime・ESP32の生成物を対象とする。生成物を手編集しない。
- Webは `cd web; npm.cmd run verify`。ESP32はplatformio.iniを読み、現在のdefault_envsだけを `pio run -j 1` でビルドする。ビルド・静的確認とブラウザー・通信・実機確認を区別する。新規の模擬テストは要求されるまで追加しない。
- Colabは `cd web; npm.cmd run verify:colab`。成果物はplatforms/colab/dist（Git除外）。CPPホストはruntimeの正本を参照し、配布ノートブックへ同じビルドのソースを内包する。probeで確認した出力APIを使い、HTTPサーバーや外部中継は起動しない。
- `platforms/esp32/bin/build.ps1` はuploadも行う既存の補助スクリプト。ビルド確認では実行しない。コミット・push・公開・ファームウェア書込みは明示された場合に限る。

## 文書コメントの必須規則

- 新規作成・変更するC++とTypeScriptの関数・メソッドには、[C++規約](docs/coding-style.md)の`@brief`・`@param`・`@return`を必ず明記する。TypeScriptも`/** ... */`内で同じタグを使う。
- コンストラクタ、アクセサー、privateな補助関数、名前付きのローカル関数、宣言のみの関数も対象とする。短い処理や自明な処理という理由で省略しない。
- 目的は`@brief`に日本語で記載する。引数がある場合は全引数を宣言と同じ名前で`@param`に記載し、戻り値がある場合は内容を`@return`に記載する。
- 無引数の関数には`@param`を付けない。コンストラクタ・デストラクタ・void関数・setterには`@return`を付けない。Promiseを返す関数では、Promiseの完了結果を説明する。
- コメントは対応する宣言・定義の直前に置く。`/**`・`*/`は独立した行とし、各タグも別の行に記載する。宣言側にコメントがあっても定義側でタグを省略せず、`@copydoc`だけで代用しない。
- 完了前に変更対象の全関数を列挙し、署名とコメントを照合する。不足タグ、引数名の不一致、古い引数名、不要な`@return`、説明と処理の不一致を修正してから完了報告する。
- 型チェック・整形・ビルドの成功を文書コメントの確認の代わりにしない。ビルド不要の指示がある場合も、この静的確認は省略しない。確認を行えなかった場合は、その範囲を完了報告に明記する。
