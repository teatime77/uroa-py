# ブラウザ用Python VMのビルド

2026-12-01: uroa-py内へ配置を統合した。現在の配置・生成・ビルド手順は[全体案内](../../docs/project-layout.md)を参照する。以下に現在のホストとビルド手順を示す。

既存C++ VMをEmscriptenでWasm化し、Web側のPythonBlockから実行する。数値カーネル用のwcc資産も、固定ソースから開発環境で生成する。

共通VMのSnapshot書込みは[wire.proto](../../web/diagram/rpc/wire.proto)の生成codecを使うため、[build.py](build.py)は`runtime/protocol/src/uroa_wire.generated.cpp`と対応ヘッダーもビルドへ含める。Node.jsやProtobufはVMの実行時には不要。

ブラウザではPythonBlockの実行先で「ブラウザ」を選ぶ。Openから`numeric-kernel.py`を読み込み、StartでC生成・Wasmコンパイル・VM実行を開始する。`print("hello world")`のような文字列出力はPythonBlockへ改行付きで表示する。完了後は出力に続けて大域変数と配列の値を表示する。Stopは計算から戻った後にVMを停止する。

現在のブラウザ実行は通常のVM命令、自作NumPy、数値カーネルを対象とし、ブラウザの意味解析ではESP32機器APIを拒否する。行ブレークポイントの操作はESP32向けの既存機能であり、ブラウザでStartするときは解除する。

RPCは第3段階まで実装し、[BrowserRemoteRuntime](../../web/diagram/ts/python/browser-runtime.ts)がRemoteの受付を維持する。図にブラウザ用・ESP32用のPythonBlockを各1個置き、Openで`rpc-notify-browser.py`・`rpc-notify-esp32.py`を読み込む。対応版ファームウェアへBLE接続し、ESP32側のStartで一組を開始、どちらかのStopで停止する。現在は戻り値なし・整数0〜1引数だけで、Future更新・配列・Wi-Fi配送は後続段階。通信は[rpc-protocol.ts](../../web/diagram/ts/ble-wifi/rpc-protocol.ts)、メソッド実行は[host.cpp](host.cpp)と[共通VM](../../runtime/vm/include/bytecode_vm.h)、Workerは[browser-abi.ts](../../web/diagram/ts/python/browser-abi.ts)の仕様コメントを参照する。ブラウザ・実通信・実機の動作確認は未実施。

## 開発環境での資産生成

WindowsとPython、[公式Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html)を使う。Emscriptenは`4.0.23`、wccはコミット`659a1773f20499864a8c3fdc7cd25cb506092bc1`に固定する。

SDKのフォルダーで次を実行する。設定はそのSDKフォルダーに保持する。

```powershell
./emsdk.bat install 4.0.23
./emsdk.bat activate 4.0.23
```

wccの[固定ソース](https://github.com/tyfkda/xcc/tree/659a1773f20499864a8c3fdc7cd25cb506092bc1)を展開し、uroa-pyのルートで次を実行する。パスは取得先に合わせる。

```powershell
python platforms/browser/build.py --emsdk C:/tools/emsdk --xcc C:/tools/xcc-659a1773f20499864a8c3fdc7cd25cb506092bc1 --output web/public/diagram/runtime/v1
```

`--xcc`を省略すると、既存のwcc資産を保ったままVMを再生成する。ビルド処理はEmscripten製の一時コンパイラーを用意し、wcc自身で標準ライブラリーと配布用`cc.wasm`を生成する。上流の`lib_list.json`と同じコンパイラー・ヘッダー・ライブラリーを`wccfiles.zip`へ格納する。

生成先にはVMのJS/Wasm、wcc資産、固定点とSHA-256を持つ`assets.json`、ライセンスを置く。Web側で固定依存をインストールし、告知と公開成果物を生成する。

```powershell
cd web
npm.cmd ci
node scripts/collect-browser-licenses.mjs
npm.cmd run verify
```

`verify`はWebの型・公開ビルドと、Worker・資産・固定版・ハッシュ・ライセンスの静的確認を行う。ブラウザでの実行確認は別に行う。

## 実装と仕様の参照先

- [host.cpp](host.cpp)：VMのC接続、引数・配列形式・共有の確認、同期呼出し。
- [browser-runtime.ts](../../web/diagram/ts/python/browser-runtime.ts)：PythonBlockの開始・停止とWorkerの所有。
- [browser-vm-worker.ts](../../web/diagram/ts/python/browser-vm-worker.ts)：VMと計算用Wasmの同居、配列コピーと実行。
- [browser-kernel-worker.ts](../../web/diagram/ts/python/browser-kernel-worker.ts)：wccとBinaryenの直列実行。
- [browser-abi.ts](../../web/diagram/ts/python/browser-abi.ts)：Workerの型と資産の照合。
- [bytecode.ts](../../web/diagram/ts/python/bytecode.ts)：ブラウザ専用version 8生成。

ブラウザ用命令とVMの接続は`__EMSCRIPTEN__`ビルドに限定する。ESP32の通常ビルドと既存の転送入口はversion 7を使う。
