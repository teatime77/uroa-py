# ディープラーニングのコマンドライン入口

MNISTの学習とテスト推論は[MNIST専用案内](mnist/README.md)を参照する。`mnist`でWindowsネイティブ、`mnist --wsl`でWSLのC++実行経路を使える。以下は1バッチの数式解析・生成の案内。

Pythonの層定義と[実行条件](fc/case.json)をCLIへ渡す。初期例は[全結合層](fc/fully-connected.py)1個、2件のバッチ、二乗誤差で、生成したCPUカーネルをPython VMから呼ぶ。重み更新・学習ループは含めない。

順伝播式の解析、バッチ化、平均損失、自動微分、式の簡約、導出表示と、VM用コード生成・実行への接続を実装している。`analyze`で数式を確認し、`generate`でVM用コードを保存する。`run`はC++ビルドとVM実行まで行う。学習データの設定と数値結果の出力は後続作業で、現在はVMが初期値0の配列を確保する。C++ビルドと数値実行は未確認。

サンプルの`sigmoid`は解析器の組込み関数であり、このPythonファイル自体をCPythonで実行する入口ではない。`exp`・`tanh`・`relu`も使用できる。モジュール直下に四則演算と組込み関数の単一`return`で定義した純粋スカラー関数も、呼出し位置に展開して自動微分する。利用者が逆伝播を定義する必要はない。

## 使い方

Windows版Node.js 22.12以上を使い、PowerShellから直接実行する。WSLは使わない。現在の`analyze`にはNode.jsだけが必要で、Python・NumPy・C++コンパイラーのインストールは不要。

```powershell
Set-Location D:\usr\prj\uroa-py

# 導入済みのweb依存を使ってCLIを作る。CLI・共通コード変更後に再実行する。
npm.cmd --prefix web run build:dl-cli

# ヘルプ
node .\web\tmp\dl-cli.mjs --help

# 順伝播・損失・簡約前後の逆伝播と導出表示を保存（C++生成・ビルドはしない）
node .\web\tmp\dl-cli.mjs analyze .\samples\deep-learning\fc\case.json

# 生成した導出HTMLをブラウザーで開く
Invoke-Item .\web\tmp\dl\fc\derivation.html

# VM用Python・C++・バイトコードの生成（ビルドしない）
node .\web\tmp\dl-cli.mjs generate .\samples\deep-learning\fc\case.json

# 生成・C++ビルド・実行
node .\web\tmp\dl-cli.mjs run .\samples\deep-learning\fc\case.json
```

`npm.cmd`を使うため、PowerShellの`npm.ps1`の実行ポリシーを変更する必要はない。Webの依存が未導入の場合は、最初に`npm.cmd --prefix web ci`を実行する。

`--out directory`で出力先、`--cxx executable`でC++コンパイラーの実行ファイルを指定できる。既定の出力先は`web/tmp/dl/fc`で、Git除外。`case.json`内のPythonファイルはJSONからの相対パス、CLIの引数に指定するパスは現在のディレクトリーから解決する。空白を含むパスはPowerShellの引用符で囲む。

`run`は、Windowsでは既定でMSVCの`cl.exe`を使う。Visual Studio Installerで「C++によるデスクトップ開発」（MSVCとWindows SDK）を導入する。通常のPowerShellでは[dl-msvc.ts](../../web/scripts/dl-msvc.ts)が登録済みの開発環境を自動取得し、Developer PowerShell for VSでは親の環境を引き継ぐ。Windows版g++を使用する場合は`--cxx 'C:\path\to\g++.exe'`を指定する。コンパイラーと生成した`program.exe`はWindows上で直接起動し、WSLは起動しない。

`analyze`は次のファイルを保存する。本文はコンソールへ出さず、進行状況と保存先だけを表示する。入力データを使った数値計算は行わない。

| ファイル | 内容 |
|---|---|
| `analysis.json` | 順伝播、平均損失、簡約前後の逆伝播IRと導出記録 |
| `forward.tex`・`loss.tex` | 順伝播と平均損失のLaTeX数式 |
| `backward-before.tex`・`backward-after.tex` | 簡約前後の逆伝播のLaTeX数式 |
| `derivation.tex` | 使用箇所ごとの連鎖律・局所微分・添字変換、寄与の合計と最終簡約の導出 |
| `derivation.html` | 同じ導出を数式として表示し、各段階のLaTeXも展開・コピーできるHTML |

HTMLの表示にはブラウザー標準のMathMLを使い、MathJax・外部CDN・HTTPサーバーを必要としない。`.tex`はLaTeX本文の断片であり、日本語の見出しを含む`derivation.tex`は日本語対応の文書へ取り込む。TeXのコンパイルはCLIでは行わない。

`analysis.json`の`tensors`・`indices`はIDの一覧で、`program`内の変数・添字はそのIDで参照する。同名でも別の添字なら別IDとなる。入力・重み・バイアスの勾配は`program.differentiated.gradients`、簡約後の式は`program.simplified.backward`からたどれる。簡約は共通IRのまま行い、元のIRも残す。

`generate`が保存するのは`control.py`・`tensor_model_vm.h`・`tensor_model_vm.cpp`・`main.cpp`・`program.bin`。`run`は同じ生成後にC++17のデバッグ用ビルド（MSVCは`/Od /Zi`、g++は`-O0 -g`）を行い、VMから順伝播→損失→逆伝播を呼ぶ。`case.json`の入力・重み・教師値の数値はまだ設定せず、`result.json`も作らない。コード生成APIの詳細は[dl-vm.ts](../../web/scripts/dl-vm.ts)を参照する。

処理の進行・コンパイラーの出力・エラーは標準エラーへ出す。成功時0、失敗時1で終了する。`analyze`は前回の解析結果、`generate/run`は前回の計算結果を除去し、失敗時は古い結果を使わない。

## 実装の場所と現在の範囲

- [dl-cli.ts](../../web/scripts/dl-cli.ts)：ファイル読込み、各段階の呼出し、保存、コンパイラーとプログラムの起動。
- [dl-case.ts](../../web/scripts/dl-case.ts)：JSONの型・配列形状・float32値の確認。
- [dl-vm.ts](../../web/scripts/dl-vm.ts)：VM用Python・C++・バイトコード生成と、保存・ビルド・起動。
- [tensor_program.cpp](../../platforms/pc/src/tensor_program.cpp)：共有VMとCPU集合の登録・同期実行・停止。
- [dl-cpp.ts](../../web/scripts/dl-cpp.ts)：従来のVMを使わないC++経路用。現在のCLIからは呼ばない。
- [tensor-source.ts](../../web/diagram/ts/python/tensor/tensor-source.ts)：Pythonの層・順伝播・純粋スカラー関数の解析。
- [tensor-autodiff.ts](../../web/diagram/ts/python/tensor/tensor-autodiff.ts)：バッチ化、損失、逆モード自動微分。
- [tensor-simplify.ts](../../web/diagram/ts/python/tensor/tensor-simplify.ts)：定数・同類項・総和の簡約と定数伝播。
- [tensor-latex.ts](../../web/diagram/ts/python/tensor/tensor-latex.ts)：共通IRのLaTeX・MathML整形。
- [tensor-derivation.ts](../../web/diagram/ts/python/tensor/tensor-derivation.ts)：導出の記録とLaTeX・HTMLレポート。
- [tensor-compiler.ts](../../web/diagram/ts/python/tensor/tensor-compiler.ts)：数式処理の公開入口。VMを使わない旧C++生成経路は未実装。
- [tensor.cpp](../../runtime/tensor/src/tensor.cpp)：CPU配列の確保。

## Python VMとの接続API

[tensor-vm.ts](../../web/diagram/ts/python/tensor/tensor-vm.ts)の`createTensorVmLayer`で簡約済みの数式から配列とカーネル引数を決め、`TensorVmCompiler`の`createModule`・`analyze`・`generateCpp`・`generateBytecode`を使う。C++生成は[専用生成器](../../web/diagram/ts/python/tensor/tensor-vm-cpp.ts)が担当する。Node.jsから`analyze`を使う場合は、`readDeviceApi`で読んだ`web/public/diagram/device/device-api.json`の定義を第3引数へ渡す。

生成したPythonは入力・重み・教師値・保存値・勾配の配列をVM上に確保し、順伝播・損失・逆伝播を`launch`で同期呼出しする。C++は配列の借用領域へ直接読み書きする。ヘッダーは`tensor_model_vm.h`として保存し、対応するC++ソースと[runtime/tensor/src/tensor_vm.cpp](../../runtime/tensor/src/tensor_vm.cpp)をホストへリンクする。VMとtensorの両includeディレクトリーを指定する。

PCホストの登録・起動・停止は[tensor_program.cpp](../../platforms/pc/src/tensor_program.cpp)を参照する。CLIからWindows上で生成・ビルド・起動する経路は追加済み。Colabへの自動組込みはまだ追加していない。

既存の`fc/case.json`と同じデータを使って、VM用Python、C++、バイトコードを生成し、型診断0件・3カーネルの呼出し・集合ハッシュの一致を確認した。C++のビルドやVMによる数値計算は行っていない。

PowerShellからWindows版Node.jsでTypeScriptを直接読み込み、既存の`fc/case.json`による`analyze`と、簡約前後のIR・LaTeX・導出HTMLの保存を確認した。HTML内のMathMLのXML構文も確認した。空白を含むWindowsの出力パスも確認済み。CLIのバンドル・C++ビルド・TeXのコンパイルは行っていない。カーネルの数値実行・数値微分との比較・ブラウザー実画面・新規の模擬テストも未確認。上記コマンドで配布CLIを使用する場合は、利用者側でCLIを再ビルドする。
