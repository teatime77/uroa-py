# ESP32ライブラリーの作業案内

VS Code + PlatformIOで開発する。`lib/`の共有ライブラリーと`app/diagram-control/`を管理する。旧protocolは`lib/protocol-legacy/`へ保存し、現行アプリは新しい`protocol`・`transport`・`rpc`・`services`を使う。共通VMは`../../runtime/vm`、共通Protocolは`../../runtime/protocol`、カメラは`lib/camera`。app/srcは起動と機器名の生成だけを置く。倒立アプリは含めない。

- 本システムは教材であり、生徒が容易に理解できる、できるだけシンプルな設計を最優先する。通信の待ち列・照合・期限を機器ごとに重複させない。追加CRC・自動再送・動的指紋を持たない。
- ESP32専用ライブラリーは`lib/<名前>/library.json`・`README.md`・`include/*.h`・`src/*.cpp`で構成する。
- `.h`には宣言とメンバーの定義、`.cpp`には関数・コンストラクターの実装を書く。削除指定の特殊メンバーと定数はヘッダーに置ける。
- 値を返すだけのアクセサは作らず、公開メンバーで参照する。範囲検査・計算・設定更新・同期を伴う操作はメソッドにする。
- 公開状態は原則として呼出元から参照するだけとし、更新を担当する処理をコメントで示す。`std::atomic`・ロック・接続世代・コールバックの呼出元タスクを維持する。
- 日本語Doxygenコメント、4スペース、ブロックの波括弧、1行1文・1行1変数宣言を守る。[規約](../../docs/coding-style.md)と[.clang-format](../../.clang-format)を参照する。
- ピン・教材の認証情報・制御周期は教材側が決める。秘密情報をコード、README、ログへ新たに記録しない。
- 外部依存を`library.json`に記載し、API・責任・通信形式を変えたらREADMEと設計を更新する。
- ビルドと実機確認を区別する。ビルド成功からBLE/Wi-Fi/I2C/サーボの実動作を推定しない。
- 既存の作業中の変更を保持し、コミット・書き込みは依頼の範囲に従う。

- 教材アプリは`app/<名前>/platformio.ini`・`include/*.h`・`src/*.cpp`・`README.md`で構成する。diagram-controlのBLE/Wi-Fi・停止・カメラ仕様は[アプリREADME](app/diagram-control/README.md)を参照する。

共通のruntimeを含むuroa-py全体を作業対象とする。現在のplatformio.iniのdefault_envsだけをビルドし、Uploadは明示指示がある場合だけ行う。bin/build.ps1はUploadも行うのでビルド検証には使わない。
