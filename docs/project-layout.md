# uroa-pyの配置と生成先

Web編集器はweb、プラットフォームに依存しないC++はruntime、実行環境固有のホスト・機器・通信はplatformsへ置く。Colabには単一HTML・ノートブック生成とLinux用C++ホストを追加した。Raspberry Pi・Picoは案内のみ。

Colabの追加実装は[Colab対応の作業計画](../platforms/colab/implementation-plan.md)を参照する。計画と実装・実行確認の状態は区別する。

| 内容 | 現在の配置 |
|---|---|
| Web・Python解析・バイトコード生成・Worker | web/ |
| 共有C++ VM・heap・NumPy・bytecode形式・device API | runtime/vm/ |
| 数値カーネルが所有する共通CPU配列 | runtime/tensor/ |
| Tensor IR・数式解析・自動微分・簡約・導出表示・VM接続 | web/diagram/ts/python/tensor/ |
| ディープラーニングのPC用CLI・実行例 | web/scripts/dl-cli.ts・samples/deep-learning/ |
| MNIST読込み・学習・テスト推論の接続 | web/scripts/mnist*.ts・platforms/pc/src/mnist.cpp・samples/deep-learning/mnist/ |
| 共通C++ Protocol・wire型・codec | runtime/protocol/ |
| ブラウザーC++ホスト・Wasmビルド | platforms/browser/ |
| PC用ディープラーニングVMホスト | platforms/pc/include/・platforms/pc/src/ |
| CUDA生成・WSL実行の宣言（実装は未追加） | web/diagram/ts/python/tensor/tensor-cuda.d.ts・web/scripts/dl-cuda.d.ts・platforms/pc/include/tensor_cuda.h・mnist_cuda.h |
| Colab用C++ホスト・Python所有者・配布成果物 | platforms/colab/（成果物はdist/） |
| ESP32の起動・設定 | platforms/esp32/app/diagram-control/ |
| ESP32の機器・BLE・Wi-Fi・transport・Rpc・services | platforms/esp32/lib/ |
| 保存専用の旧Protocol | platforms/esp32/lib/protocol-legacy/ |
| C++規約・clang-format | docs/coding-style.md、ルートの.clang-format |

VMとProtocolはC++標準ヘッダーだけを使う既存のライブラリーで、PlatformIOのlibrary.jsonを保持する。transport・RpcはBLE／Wi-Fiへの依存があるためESP32側に置く。共通インターフェースの追加や他環境向けの実装変更は行っていない。

## 生成物

| 正本 | 生成先 |
|---|---|
| web/diagram/rpc/*.protoと生成器 | Webの8ファイル、runtime/protocolの8ファイル、ESP32のwifi・servicesの4ファイル |
| web/diagram/python/device.pyiと生成器 | Webのdevice-api.json、runtime/vmのdevice_api.generated.h/.cpp |
| platforms/browser/build.py | 指定した出力先のpython-vm.mjs・python-vm.wasm・assets.json等 |
| web/scripts/build-colab.mjs | platforms/colab/distの単一HTML、ノートブック、同梱ソースZIP |
| web/scripts/build-dl-cli.mjs | web/tmp/dl-cli.mjs（Node.js用CLI、Git除外） |

通常の生成・照合はこのリポジトリー内を対象とする。旧--esp32-dir指定は不要であり、RPC生成器は--checkだけを受け取る。Python生成器は既存の個別出力先指定と--json-onlyを保持する。詳細は各生成器のコメントを参照する。

ディープラーニングCLIの操作は[専用案内](../samples/deep-learning/README.md)を参照する。`analyze`でIR・LaTeX・導出HTMLを保存できる。`generate/run`は[dl-vm.ts](../web/scripts/dl-vm.ts)からPCホストと共有VM・CPUカーネルへ接続する。MNISTのデータ入力・学習・結果保存は`mnist`、WSL実行は`mnist --wsl`を使う。WSLでのC++ビルドと少量の実データによる学習・推論は確認済み。全件評価とWindowsネイティブ実行は未確認。

```powershell
# リポジトリーのルートで生成物の読取り照合
node web/diagram/rpc/generate.mjs --check
python web/diagram/python/generate-device-api.py --check

# Webの型・公開ビルド・静的確認
cd web
npm.cmd run verify
```

ESP32のplatformio.iniはruntimeの2ライブラリーへsymlink参照する。残りのESP32ライブラリーとSDK短縮スクリプトはESP32内の相対配置を維持する。現在のdefault_envsは必ずその場で確認し、別環境を指定せずビルドする。

```powershell
cd platforms/esp32/app/diagram-control
pio run -j 1
```

bin/build.ps1はuploadする補助入口なので、ビルド検証では使わない。

ブラウザーVMを更新する場合は、ルートから次を実行する。通常のWebビルドは生成済みWasmを使用する。

```powershell
python platforms/browser/build.py --emsdk <Emscripten-4.0.23のSDK> --output web/public/diagram/runtime/v1
```

元ESP32の追跡ファイル133件をコピーし、全件をコピー直後にbyte比較した。.git・.pio・無視対象のIDE設定は含めない。コピー後の変更は配置に関係するパス・生成先・資料の案内であり、元リポジトリーは変更していない。旧ビルド履歴は過去の証拠であり、現在の確認結果とは区別する。

## ESP32コピー直後の確認結果（2026-12-01）

- コピー元のrevisionは `fa3f83d3a9a88302d96c570722fae1baf470fcdd`。元の133ファイルのSHA-256が作業開始時から変わっていないことを確認した。コピーしたC++の差分は参照先コメントのみで、処理本体・API・通信形式は変更していない。
- RPCはWeb・共通C++・ESP32の20生成物、device APIはJSONとC++2ファイルの照合に成功。生成物の内容はコピー元のまま一致した。
- Webの型チェック・Vite公開ビルド・公開資産／Worker／VMの静的確認が成功。
- 移動後のplatforms/browser/build.pyで共有VMをEmscripten 4.0.23から再ビルドし、python-vm.mjsとpython-vm.wasmが現在の配布資産とbyte単位で一致した。wccfiles.zipは既存資産を使用し、wcc自体は再生成していない。検証の出力先はweb/tmp/import-browser-vmで、publicは変更していない。
- ESP32はplatformio.iniのdefault_envs = supermini_esp32s3だけを `pio run -j 1` でビルド成功。RAM 67,512 / 327,680 byte、Flash 1,112,481 / 1,310,720 byte。ログはweb/tmp/import-esp32-build.log。
- 文書のローカル参照先とgit diff --checkを確認した。新しい管理対象に.pioや入れ子のGit情報は含まれていない。
- 新規の模擬テスト、ブラウザー操作、実BLE／Wi-Fi・実機確認、Uploadは行っていない。Colab・Raspberry Pi・Picoのホストは案内のみで未実装。
