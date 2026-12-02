# MNISTの学習とテスト推論

CUDA版の導入・実行は[Windows 10 / WSL向けCUDA手順](CUDA-WSL.md)を参照する。CUDA用の生成・実行処理は実装済みで、ビルド・GPU実行は未確認。

[全結合層のPython定義](../fc/fully-connected.py)を入力784・出力10で解析し、sigmoid付きの順伝播・二乗誤差・逆伝播をC++へ自動生成する。PCホストがVMの配列へ画像と教師値を設定し、SGDで学習した同じモデルをテストデータで推論する。

## PowerShellからWSLで実行する

Windows側のNode.jsでデータ読込みとコード生成を行い、既定のWSL内の`g++`でC++をビルドして学習・推論する。既存のWindows側の依存・MNISTデータを共用する。WSL側のNode.jsやWeb依存の追加導入は不要。

```powershell
Set-Location D:\usr\prj\uroa-py

# 既定のWSLとg++を確認する
wsl.exe --list --verbose
wsl.exe --exec g++ --version

# TypeScript変更後にWindows側のCLIを更新する
npm.cmd --prefix web run build:dl-cli

# 読込み・生成・WSLでのC++ビルド・学習・テスト推論
node .\web\tmp\dl-cli.mjs mnist --wsl

# 最初に少ない実データで動作確認する場合
node .\web\tmp\dl-cli.mjs mnist --wsl --epochs 1 --train-limit 1001 --test-limit 101
```

Ubuntuに`g++`がない場合だけ、次で導入する。既存のg++があれば実行不要。

```powershell
wsl.exe --exec sudo apt update
wsl.exe --exec sudo apt install --no-install-recommends g++
```

`--data`・`--out`にはWindows側のパスを指定する。CLIが`wslpath`で変換し、同じディレクトリー内にLinux実行ファイル`program`と`result.json`を保存する。WSLの既定ディストリビューションやマウント設定は変更しない。CLIの詳細は[dl-wsl.ts](../../../web/scripts/dl-wsl.ts)と[dl-vm.ts](../../../web/scripts/dl-vm.ts)を参照する。

## PowerShellからWindowsネイティブで実行する

Windows版Node.js 22.12以上と、既存のWeb依存を使う。学習実行にはVisual Studio Installerで「C++によるデスクトップ開発」（MSVC x64/x86とWindows SDK）を導入する。[Microsoftの導入案内](https://learn.microsoft.com/ja-jp/cpp/overview/acquire-msvc)を参照する。VS CodeだけではC++コンパイラーは導入されない。WSL・Python・TensorFlow・PyTorchは使わない。

通常のPowerShellでは登録済みのVisual Studio／Build ToolsからMSVC環境を自動取得する。Developer PowerShell for VSでは設定済みの環境を引き継ぐ。検出できない場合は導入手順を表示する。環境取得の詳細は[dl-msvc.ts](../../../web/scripts/dl-msvc.ts)を参照する。

```powershell
Set-Location D:\usr\prj\uroa-py

# TypeScriptを変更した後にCLIを更新する
npm.cmd --prefix web run build:dl-cli

# 実データの読込み・分割とコード生成まで。C++ビルド・学習は行わない
node .\web\tmp\dl-cli.mjs mnist --generate-only

# 生成・C++ビルド・学習・テスト推論・結果保存
node .\web\tmp\dl-cli.mjs mnist

# 少ない実データで実行。余ったバッチの画像も使う
node .\web\tmp\dl-cli.mjs mnist --epochs 1 --train-limit 1001 --test-limit 101
```

初回は[MNIST公開ミラー](https://github.com/cvdfoundation/mnist)から4個のgzipファイルを取得して、`web/tmp/mnist`へIDX形式で展開する。公式のtrainを学習用60,000件、t10kをテスト用10,000件として扱い、この境界を維持する。ローカルのIDX・gzipを優先し、`--no-download`を指定すればネットワークを使わない。

| オプション | 既定値・意味 |
|---|---|
| `--data directory` | `web/tmp/mnist`。4個のIDXまたはgzipを置く場所 |
| `--out directory` | `web/tmp/dl/mnist`。生成物・実行ファイル・結果の保存先 |
| `--epochs n` | `5`。学習データの反復回数 |
| `--batch n` | `8`。現在は共通VMの128KiBのヒープに収まる1～8件 |
| `--rate value` | `0.5`。SGDの学習率 |
| `--seed n` | `1`。重み初期化と学習用シャッフルの乱数種 |
| `--train-limit n` | `0`は学習用全件。正なら先頭n件だけを使う |
| `--test-limit n` | `0`はテスト用全件。正なら先頭n件だけを使う |
| `--wsl` | C++ビルド・学習・推論に既定のWSLを使う。コンパイラーの既定はg++ |
| `--cxx executable` | 実行先のC++コンパイラー。Windowsではcl.exe、WSLではg++ |
| `--generate-only` | データの読込み・生成までで終了する |
| `--no-download` | 保存済みのIDX・gzipだけを使う |

## 結果と実装

生成先に`control.py`・`tensor_model_vm.h/.cpp`・`main.cpp`・`program.bin`を保存する。学習実行が成功すると`result.json`へ使用件数・学習条件・epochごとの平均損失・テスト正解率と、テスト画像ごとの番号・正解ラベル・予測を保存する。コンソールには進行状況とepochごとの損失・最終正解率を表示し、解析JSONや全予測の本文は出力しない。

データ形式と分割は[mnist-data.ts](../../../web/scripts/mnist-data.ts)、CLI・コード生成の接続は[mnist.ts](../../../web/scripts/mnist.ts)、配列の寿命・バッチ作成・SGD・推論・結果保存は[mnist.cpp](../../../platforms/pc/src/mnist.cpp)を参照する。細部の仕様は各ソースコメントを正本とする。

実データの読込み・分割、MNIST用コード生成、TypeScriptの型チェックとCLIの配布ビルドを確認した。既定のWSLのg++でC++ビルドに成功し、学習1,001件・テスト101件・1 epochで学習と推論を実行した。平均損失0.276191、テスト67/101件正解（約66.3%）、結果JSONの件数・ラベル・予測との一致を確認した。この少量実行の値は、全件学習の精度を示すものではない。全60,000件での学習と10,000件での評価、WindowsネイティブでのC++ビルド・実行は未確認。
