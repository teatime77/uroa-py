# uroa-py 作業案内

教材用Python開発環境。Webは `web/`、共通C++は `runtime/`、実行環境固有のホスト・機器処理は `platforms/`。[配置と生成先](docs/project-layout.md)を参照する。

- 生徒が処理とデータの変化を追える単純な実装を優先する。仮想的な将来対応の抽象層・設定・状態管理は増やさない。
- Web作業は [web/AGENTS.md](web/AGENTS.md) と [Web規約](web/docs/coding-style.md)、C++作業は [C++規約](docs/coding-style.md) と [.clang-format](.clang-format) を読む。ESP32の作業前に [専用案内](platforms/esp32/AGENTS.md) も読む。
- VMとProtocolはruntimeに一組だけ置く。Raspberry Pi・Pico・Colabは各platformへホストと機器処理を追加する。現在は案内のみで実装・動作確認済みではない。
- 既存の作業中の変更を保持する。Gitはルートで一元管理し、履歴・入れ子・サブモジュールの変更は独断で行わない。元のD:/usr/prj/uroa・D:/usr/prj/esp32は変更しない。
- 仕様はソースコメントに記載し、ファイル全体の責務だけを先頭へ置く。共通化のためだけの抽象層は作らない。
- RPCは `web/diagram/rpc`、device APIは `web/diagram/python/device.pyi` が正本。生成器は既定で同じuroa-py内のWeb・runtime・ESP32の生成物を対象とする。生成物を手編集しない。
- Webは `cd web; npm.cmd run verify`。ESP32はplatformio.iniを読み、現在のdefault_envsだけを `pio run -j 1` でビルドする。ビルド・静的確認とブラウザー・通信・実機確認を区別する。新規の模擬テストは要求されるまで追加しない。
- `platforms/esp32/bin/build.ps1` はuploadも行う既存の補助スクリプト。ビルド確認では実行しない。コミット・push・公開・ファームウェア書込みは明示された場合に限る。
