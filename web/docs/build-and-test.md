# Webのビルドと確認

Node.js 22.12以降を使う。以下は `uroa-py/web` で実行する。

```powershell
npm.cmd ci
npm.cmd run dev
```

開発・previewとも入口はルートURLまたは `/diagram/index.html`。diagram以外の独立アプリは配信しない。

```powershell
npm.cmd run typecheck  # ブラウザーコードとVite設定の型確認
npm.cmd run verify     # RPC照合 → 型確認 → Vite公開ビルド → 成果物の静的確認
npm.cmd run preview    # distをHTTP配信
```

`build:all` はRPC照合と型チェック、`build` はそれに公開ビルドを加える。`build_all.py` と `tsc-all.bat` はそれぞれbuildとbuild:allを呼ぶ既存の補助入口。型チェックはnoEmitであり、各ライブラリーのlibへJSを生成しない。

静的確認の正本は [check-dist.mjs](../scripts/check-dist.mjs)。HTML/CSSのローカル参照、publicの全ファイルの一致、教材一覧、Worker、VM/コンパイラーのサイズ・SHA-256・ライセンスを確認する。ブラウザー、AI通信、BLE/Wi-Fi、音声、VM実行は別途確認が必要。旧uroaの5アプリ一括テスト入口はこのプロジェクトから削除した。今回、新規の模擬テストは作成・実行していない。

## Colab版

```powershell
npm.cmd run verify:colab
```

RPC照合・型チェック・Colabビルド・成果物の静的確認を行います。`../platforms/colab/dist/uroa-py.ipynb`をColabへアップロードし、3個のコードセルを順に実行します。共有C++ VMのビルドはColab側のC++17コンパイラーを使い、Node.js・Git・HTTPサーバーはColab側には不要です。

[build-colab.mjs](../scripts/build-colab.mjs)が資産とソースを内包し、[check-colab.mjs](../scripts/check-colab.mjs)がHTMLのJS構文、外部資産参照、UTF-8、ノートブックとZIP・正本ソースの一致を確認します。この確認はColabのブラウザー操作を実施したことにはなりません。[操作と制限](../../platforms/colab/README.md)を参照してください。

## RPCとdevice API

RPC生成・照合はWebと、同じuroa-py内のruntime/protocol・ESP32の生成物を一組で対象にする。

```powershell
npm.cmd run generate:rpc
npm.cmd run check:rpc
node diagram/rpc/generate.mjs --check
```

機器APIの生成器はPython 3.8以降の標準ライブラリーを使う。環境にあるPythonを指定する。

```powershell
python diagram/python/generate-device-api.py --check
```

既定はWebのJSONとruntime/vmのC++2ファイル。--checkを外すと生成物を更新する。RPCの旧--esp32-dirは廃止し、同じプロジェクト内の固定配置を使用する。Pythonの--json-onlyと個別出力先指定は保持する。

## ブラウザーVM資産

通常のWebビルドは生成済み資産を使い、C++ VMを再ビルドしない。VMの更新時は同じプロジェクトの `platforms/browser/build.py` を使用する。

```powershell
python ../platforms/browser/build.py --emsdk <Emscripten-4.0.23のSDK> --output D:/usr/prj/uroa-py/web/public/diagram/runtime/v1
```

wccも再生成する場合は同スクリプトへ固定ソースの `--xcc` を渡す。固定commitは `assets.json` と `browser-abi.ts` を参照する。`.mjs`・`.wasm`・`wccfiles.zip` とmanifestを一組で更新し、`node scripts/collect-browser-licenses.mjs`、`npm.cmd run verify` を実行する。今回VMの再ビルドはしていない。

movie・game・WebGPUの再生ブロックと専用資産・WebGPU教材生成ツールは削除済み。Python VM用のC／Wasm生成とPlotBlockのPlotlyは別機能として維持する。

## 2026-12-01の確認

削除前の型チェックは成功。初回公開ビルドはGit除外されていた `public/diagram/data` の欠落で失敗した。不足する教材JSONだけを元uroaから補った後、変更前のverifyが成功した。

独立化後の実行結果・削減量・残る依存は [独立化の記録](web-independence.md) を参照する。ブラウザー操作・実通信・実機・公開は未実施。
