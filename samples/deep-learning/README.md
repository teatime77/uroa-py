# ディープラーニングのコマンドライン入口

Pythonの層定義と[実行データ](fc/case.json)をCLIへ渡す。初期例は[全結合層](fc/fully-connected.py)1個、2件のバッチ、二乗誤差で、重み更新・学習ループ・Python VMは含めない。

現在は、活性化関数つきの順伝播式の解析、バッチ化、二乗誤差の平均損失、自動微分、式の簡約、LaTeXと導出HTMLの出力まで実装している。`analyze`で数式を確認できる。`generate`・`run`は`CppKernelGenerator.generate`の未実装エラーで終了コード1となる。通常CLIの単独C++生成・数値実行は今後の作業。VM連携用の生成・実行APIは下記の別経路として実装している。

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

# C++と数式の生成
node .\web\tmp\dl-cli.mjs generate .\samples\deep-learning\fc\case.json

# 生成・C++ビルド・実行
node .\web\tmp\dl-cli.mjs run .\samples\deep-learning\fc\case.json
```

`npm.cmd`を使うため、PowerShellの`npm.ps1`の実行ポリシーを変更する必要はない。Webの依存が未導入の場合は、最初に`npm.cmd --prefix web ci`を実行する。

`--out directory`で出力先、`--cxx executable`でC++コンパイラーの実行ファイルを指定できる。既定の出力先は`web/tmp/dl/fc`で、Git除外。`case.json`内のPythonファイルはJSONからの相対パス、CLIの引数に指定するパスは現在のディレクトリーから解決する。空白を含むパスはPowerShellの引用符で囲む。

今後C++生成を実装した後の`run`は、Windowsでは既定でMSVCの`cl.exe`を使う。Visual StudioのC++開発ツールが使える「Developer PowerShell for VS」で、同じコマンドを実行する。`cl.exe`・リンカー・Windows SDKの環境はそのPowerShellから引き継ぐ。Windows版g++を使用する場合は`--cxx 'C:\path\to\g++.exe'`を指定する。コンパイラーと生成した`program.exe`はWindows上で直接起動し、WSLは起動しない。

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

数式処理の実装後は、`generate`が`model.h`・`model.cpp`・データを設定する`main.cpp`と、順伝播・簡約前後の逆伝播の`.tex`を保存する。`run`は同じ生成後にC++17のデバッグ用ビルド（MSVCは`/Od /Zi`、g++は`-O0 -g`）を行い、順伝播→損失→逆伝播を実行して`result.json`へ出力・損失・勾配を保存する。配列は`shape`と行優先の平坦な`values`で表す。

処理の進行・コンパイラーの出力・エラーは標準エラーへ出す。`run`の計算結果は標準出力にも出す。成功時0、失敗時1で終了する。`analyze`は前回の解析結果、`generate/run`は前回の計算結果を除去し、失敗時は古い結果を使わない。

## 実装の場所と現在の範囲

- [dl-cli.ts](../../web/scripts/dl-cli.ts)：ファイル読込み、各段階の呼出し、保存、コンパイラーとプログラムの起動。
- [dl-case.ts](../../web/scripts/dl-case.ts)：JSONの型・配列形状・float32値の確認。
- [dl-cpp.ts](../../web/scripts/dl-cpp.ts)：実データを設定し、生成済みカーネルを呼び出すmain.cppの作成。
- [tensor-source.ts](../../web/diagram/ts/python/tensor-source.ts)：Pythonの層・順伝播・純粋スカラー関数の解析。
- [tensor-autodiff.ts](../../web/diagram/ts/python/tensor-autodiff.ts)：バッチ化、損失、逆モード自動微分。
- [tensor-simplify.ts](../../web/diagram/ts/python/tensor-simplify.ts)：定数・同類項・総和の簡約と定数伝播。
- [tensor-latex.ts](../../web/diagram/ts/python/tensor-latex.ts)：共通IRのLaTeX・MathML整形。
- [tensor-derivation.ts](../../web/diagram/ts/python/tensor-derivation.ts)：導出の記録とLaTeX・HTMLレポート。
- [tensor-compiler.ts](../../web/diagram/ts/python/tensor-compiler.ts)：公開入口と各段階の接続。C++生成は未実装。
- [tensor.cpp](../../runtime/tensor/src/tensor.cpp)：CPU配列の確保。

## Python VMとの接続API

[tensor-vm.ts](../../web/diagram/ts/python/tensor-vm.ts)の`createTensorVmLayer`で簡約済みの数式から配列とカーネル引数を決め、`TensorVmCompiler`の`createModule`・`analyze`・`generateCpp`・`generateBytecode`を使う。C++生成は[専用生成器](../../web/diagram/ts/python/tensor-vm-cpp.ts)が担当する。Node.jsから`analyze`を使う場合は、`readDeviceApi`で読んだ`web/public/diagram/device/device-api.json`の定義を第3引数へ渡す。

生成したPythonは入力・重み・教師値・保存値・勾配の配列をVM上に確保し、順伝播・損失・逆伝播を`launch`で同期呼出しする。C++は配列の借用領域へ直接読み書きする。ヘッダーは`tensor_model_vm.h`として保存し、対応するC++ソースと[runtime/tensor/src/tensor_vm.cpp](../../runtime/tensor/src/tensor_vm.cpp)をホストへリンクする。VMとtensorの両includeディレクトリーを指定する。

ホストは既存のprint APIを登録し、同じ生成結果の`VmTensorKernelSet`とVMから`VmTensorRuntime`を構築する。`bindTensorRuntime`で登録した後、`startTensor`で同じ集合ハッシュのversion 8イメージを開始し、通常の`tick`で進める。使用後はVMを停止し、`bindTensorRuntime(nullptr)`で解除してからランタイムを破棄する。既存Windows／Colabホストへの自動組込み・起動はまだ追加していない。

既存の`fc/case.json`と同じデータを使って、VM用Python、C++、バイトコードを生成し、型診断0件・3カーネルの呼出し・集合ハッシュの一致を確認した。C++のビルドやVMによる数値計算は行っていない。

PowerShellからWindows版Node.jsでTypeScriptを直接読み込み、既存の`fc/case.json`による`analyze`と、簡約前後のIR・LaTeX・導出HTMLの保存を確認した。HTML内のMathMLのXML構文も確認した。空白を含むWindowsの出力パスも確認済み。CLIのバンドル・C++ビルド・TeXのコンパイルは行っていない。カーネルの数値実行・数値微分との比較・ブラウザー実画面・新規の模擬テストも未確認。上記コマンドで配布CLIを使用する場合は、利用者側でCLIを再ビルドする。
