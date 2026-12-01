# uroa-py

ブロック編集、Pythonの編集・解析・バイトコード生成、ブラウザーのC++ VM実行、ESP32への転送・実行・デバッグを扱う教材用開発環境です。

```text
uroa-py/
├─ web/                   # 編集・解析・生成・ブラウザーUI
├─ runtime/
│  ├─ vm/                 # 共有C++ VM・heap・bytecode形式・NumPy・device API
│  └─ protocol/           # C++の共通通信型・codec・生成物
├─ platforms/
│  ├─ browser/            # 既存EmscriptenホストとWasmビルド
│  ├─ esp32/              # PlatformIOアプリ・機器・BLE/Wi-Fi・サービス
│  ├─ raspberry-pi/       # 追加先の案内のみ（未実装）
│  ├─ pico/               # Raspberry Pi Picoの追加先（未実装）
│  └─ colab/              # 単一HTML・ノートブック生成、Linux用C++ホスト
└─ docs/                  # 全体構成・C++規約
```

同じVMを各環境のホストから使う配置です。Colab用の単一HTML・ノートブック生成とC++ホストを追加しています。Linux上のビルド・VM実行と、Colabでの画面操作は別に確認します。Raspberry Pi・Picoは追加先の案内のみです。

Webの起動:

```powershell
cd web
npm.cmd ci
npm.cmd run dev
```

ESP32は `platforms/esp32/app/diagram-control` をPlatformIOで開きます。ビルドは現在のplatformio.iniのdefault_envsを使います。共有VMとProtocolをruntimeから参照するため、このプロジェクト全体を取得してください。

- [作業案内](AGENTS.md)
- [配置と生成先](docs/project-layout.md)
- [Webの起動・ビルド](web/README.md)
- [ESP32の構成](platforms/esp32/README.md)
- [ESP32のビルド](platforms/esp32/docs/build-and-test.md)
- [ブラウザー用ホスト](platforms/browser/README.md)
- [Colabの生成と使い方](platforms/colab/README.md)

元の `D:/usr/prj/esp32` の追跡ファイル133件をコピーし、.git・.pio・ローカルIDE設定は持ち込んでいません。元リポジトリーとGit履歴は変更せず、uroa-pyルートの.gitで管理します。コミット・push・公開・ファームウェア書込みはしていません。
