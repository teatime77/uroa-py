# Webのビルドと確認

Node.js 22.12以降を使う。以下は `uroa-py/web` で実行する。

```powershell
npm.cmd ci
npm.cmd run dev
```

開発・previewとも入口はルートURLまたは `/diagram/index.html`。diagram以外の独立アプリは配信しない。

```powershell
npm.cmd run typecheck  # ブラウザーコード、Vite設定、WebGPU生成ツールの型確認
npm.cmd run verify     # RPC照合 → 型確認 → Vite公開ビルド → 成果物の静的確認
npm.cmd run preview    # distをHTTP配信
```

`build:all` はRPC照合と型チェック、`build` はそれに公開ビルドを加える。`build_all.py` と `tsc-all.bat` はそれぞれbuildとbuild:allを呼ぶ既存の補助入口。型チェックはnoEmitであり、各ライブラリーのlibへJSを生成しない。

静的確認の正本は [check-dist.mjs](../scripts/check-dist.mjs)。HTML/CSSのローカル参照、publicの全ファイルの一致、教材一覧、Worker、VM/コンパイラーのサイズ・SHA-256・ライセンスを確認する。ブラウザー、外部CDN、Firebase、BLE/Wi-Fi、GPU、VM実行は別途確認が必要。旧uroaの5アプリ一括テスト入口はこのプロジェクトから削除した。今回、新規の模擬テストは作成・実行していない。

## RPCとdevice API

通常のRPC生成・照合はWebだけを対象にする。

```powershell
npm.cmd run generate:rpc
npm.cmd run check:rpc
node diagram/rpc/generate.mjs --check --esp32-dir D:/usr/prj/esp32
```

機器APIの生成器はPython 3.8以降の標準ライブラリーを使う。環境にあるPythonを指定する。

```powershell
python diagram/python/generate-device-api.py --check
python diagram/python/generate-device-api.py --check --esp32-dir D:/usr/prj/esp32
```

既定はWebのJSONのみ。C++を対象にする場合はESP32ルートを明示する。`--check` を外すと生成先を更新するので、別リポジトリーを変更する作業でのみ行う。RPCの旧 `--esp32` 指定は相対位置を推測してしまうため、`--esp32-dir` へ置き換えた。

## ブラウザーVM資産

通常のWebビルドは生成済み資産を使い、C++ VMを再ビルドしない。VMの更新時は別ESP32リポジトリーの `app/diagram-control/browser/build.py` を使用する。

```powershell
python D:/usr/prj/esp32/app/diagram-control/browser/build.py --emsdk <Emscripten-4.0.23のSDK> --output D:/usr/prj/uroa-py/web/public/diagram/runtime/v1
```

wccも再生成する場合は同スクリプトへ固定ソースの `--xcc` を渡す。固定commitは `assets.json` と `browser-abi.ts` を参照する。`.mjs`・`.wasm`・`wccfiles.zip` とmanifestを一組で更新し、`node scripts/collect-browser-licenses.mjs`、`npm.cmd run verify` を実行する。今回VMの再ビルドはしていない。

WebGPU教材の生成ソースは `scripts/webgpu/sims`、生成器は `scripts/webgpu/cli.ts`。生成先は `public/webgpu/engines/physics` または `public/webgpu/wgsl`。既存のTypeScript実行環境でCLIを使い、生成後にverifyを行う。

## 2026-12-01の確認

削除前の型チェックは成功。初回公開ビルドはGit除外されていた `public/diagram/data` の欠落で失敗した。不足する教材JSONだけを元uroaから補った後、変更前のverifyが成功した。

独立化後の実行結果・削減量・残る依存は [独立化の記録](web-independence.md) を参照する。ブラウザー操作・実通信・実機・公開は未実施。
