# Windows 10のWSLでCUDA版MNISTを実行する

CUDA版のソース生成・GPU配列・SGD・MNIST接続を実装した。ユーザーのGTX 1070・CUDA 12.8環境で、学習60,000件・5 epoch・テスト10,000件の実行と9,202件正解（92.02%）を確認済み。CPU版との数値比較は未確認。この作業でドライバーやToolkitの導入は行っていない。

## 1. WindowsとGPUを確認する

この手順はWindows 10 22H2、WSL 2、x64版Ubuntu 22.04または24.04を想定する。`winver`でWindowsの版を確認する。Windows 10の後期更新版はWSLでのCUDAを利用できる。[Microsoftの説明](https://learn.microsoft.com/en-us/windows/ai/directml/gpu-cuda-in-wsl)

NVIDIA製の対応GPUが必要。GPUとToolkitの対応は[NVIDIAのWSLガイド](https://docs.nvidia.com/cuda/archive/12.8.1/wsl-user-guide/index.html)を確認する。以下はCUDA 12.8を選ぶ例で、Toolkitの版は実際のGPU・Windowsドライバー・Ubuntuに合わせて選ぶ。CUDA 13系は対応GPUが異なるため、無条件に最新版へ置き換えない。

Windows側へGPUに対応する[NVIDIAドライバー](https://www.nvidia.com/drivers/)を導入し、必要ならWindowsを再起動する。WSLはWindows側のドライバーを使うため、WSL内へLinux用NVIDIAドライバーを入れない。[NVIDIAの説明](https://docs.nvidia.com/cuda/archive/12.8.1/wsl-user-guide/index.html)

## 2. WSL 2とGPUの認識を確認する

PowerShellで実行する。

```powershell
wsl.exe --list --verbose
wsl.exe --update
wsl.exe --exec /usr/lib/wsl/lib/nvidia-smi
```

使用するUbuntuのVERSIONが`2`であること、GPUが表示されることを確認する。VERSIONが`1`の場合は、そのディストリビューション名を指定して変換する。例えば`wsl.exe --set-version Ubuntu-24.04 2`。このCLIは既定のディストリビューションを使うため、複数ある場合は意図したものが既定か確認する。[WSLコマンド](https://learn.microsoft.com/en-us/windows/wsl/basic-commands)

`nvidia-smi`の「CUDA Version」はドライバー側の対応版であり、nvccの導入済み版を示す値ではない。ここでGPUを認識できない場合はToolkitを追加する前に、WindowsドライバーとWSL 2の設定を確認する。

## 3. Ubuntuへ必要なCUDA開発パッケージを導入する

PowerShellで`wsl.exe`を実行し、以降のコマンドはUbuntu内で実行する。まずUbuntuの版とg++を確認する。

```bash
cat /etc/os-release
g++ --version
```

必要な場合だけ、取得用ツールとg++を追加する。

```bash
sudo apt-get update
sudo apt-get install --no-install-recommends wget ca-certificates g++
```

[NVIDIAのWSL用リポジトリー手順](https://docs.nvidia.com/cuda/archive/12.8.1/cuda-installation-guide-linux/index.html#network-repo-installation-for-wsl)に従い、署名用keyringを登録する。

```bash
mkdir -p ~/cuda-setup
cd ~/cuda-setup
wget https://developer.download.nvidia.com/compute/cuda/repos/wsl-ubuntu/x86_64/cuda-keyring_1.1-1_all.deb
sudo dpkg -i cuda-keyring_1.1-1_all.deb
sudo apt-get update
```

今回使うのはnvcc、CUDA Runtimeのヘッダー・リンクライブラリーと、それらの依存パッケージ。容量を確認するには、次を実行し、追加されるパッケージ・ダウンロード量・ディスク使用量を確認する。`--assume-no`なのでインストールは開始しない。

```bash
sudo apt-get install --assume-no --no-install-recommends cuda-nvcc-12-8 cuda-cudart-dev-12-8
```

確認後に導入する。

```bash
sudo apt-get install --no-install-recommends cuda-nvcc-12-8 cuda-cudart-dev-12-8
/usr/local/cuda-12.8/bin/nvcc --version
```

これらのパッケージは[NVIDIAの配布リポジトリー](https://developer.download.nvidia.com/compute/cuda/repos/wsl-ubuntu/x86_64/)にある。cuBLAS・cuDNN・Nsight・Docker・Windows側のVisual Studioは今回のコードでは使わない。CUDA 12系で`cuda`・`cuda-12-x`・`cuda-drivers`を選ぶとLinux用ドライバーが追加される場合があるため、この手順では指定した開発パッケージだけを選ぶ。[NVIDIAの注意事項](https://docs.nvidia.com/cuda/archive/12.8.1/wsl-user-guide/index.html)

g++の版がnvccの対応範囲外というエラーが出た場合は、選んだToolkitの[ホストコンパイラー対応表](https://docs.nvidia.com/cuda/archive/12.8.1/cuda-installation-guide-linux/index.html#host-compiler-support-policy)とUbuntuの版を照合する。`--allow-unsupported-compiler`で検査を回避する前提にはしていない。

対応する別のg++を導入して使う場合は、CLIの`--cxx /usr/bin/g++-12`のような指定がnvccの`-ccbin`へ渡される。

## 4. PowerShellからCUDA版を使う

Ubuntuから`exit`でPowerShellへ戻る。Windows版Node.jsと既存のWeb依存を使う。

```powershell
Set-Location D:\usr\prj\uroa-py

# ソース変更後にCLIを更新する
npm.cmd --prefix web run build:dl-cli

# データ読込みとソース生成のみ。nvcc・GPU・ビルドは使わない
node .\web\tmp\dl-cli.mjs mnist-cuda --generate-only

# 少量の実データでCUDAビルド・学習・推論を確認する
node .\web\tmp\dl-cli.mjs mnist-cuda --nvcc /usr/local/cuda-12.8/bin/nvcc --epochs 1 --train-limit 1001 --test-limit 101

# 全件で学習・テスト推論する
node .\web\tmp\dl-cli.mjs mnist-cuda --nvcc /usr/local/cuda-12.8/bin/nvcc
```

CUDA用の既定保存先は`web/tmp/dl/mnist-cuda`。CPU用の既定保存先`web/tmp/dl/mnist`とは分けている。`--data`・`--out`・`--epochs`・`--batch`・`--rate`・`--seed`・使用件数の指定は[CPU版と共通](README.md)。`--device 0`でCUDAデバイス番号、`--nvcc`でWSL内のnvccの実行ファイルを指定する。nvccの既定値は`/usr/local/cuda/bin/nvcc`なので、そのリンクがない構成では上のように版付きパスを指定する。

`tensor_model_cuda.h/.cu`と`main_cuda.cpp`を追加生成し、WSL内のnvccで`program-cuda`を作る。CPU初期化用ソースと`program.bin`も同じ生成結果から作る。実行結果はCPU版と同じ形式の`result.json`へ保存する。

## 実装と確認範囲

GTX 1070はCompute Capability 6.1のGPU。[NVIDIAのGPU一覧](https://developer.nvidia.com/cuda/gpus/legacy)に対応が記載されている。CUDA 12.8の旧GPU向け非推奨通知は将来のコンパイル対応に関するもので、今回の学習失敗を示すものではない。ビルド時は`-arch=native`を維持し、`-Wno-deprecated-gpu-targets`でこの通知だけを抑制する。[nvccオプション](https://docs.nvidia.com/cuda/archive/12.8.1/cuda-compiler-driver-nvcc/index.html#wno-deprecated-gpu-targets-wno-deprecated-gpu-targets)

CUDA 13.0ではPascal向けのオフラインコンパイル対応が削除されているため、GTX 1070では動作確認したCUDA 12.8を使う。[CUDA 13.0リリースノート](https://docs.nvidia.com/cuda/archive/13.0.0/cuda-toolkit-release-notes/)

- [tensor-cuda.ts](../../../web/diagram/ts/python/tensor/tensor-cuda.ts)：同じ簡約済みIRからCUDAを生成する。
- [tensor_cuda.cu](../../../platforms/pc/src/tensor_cuda.cu)：GPU領域、転送、起動、SGD、同期を扱う。
- [mnist_cuda.cu](../../../platforms/pc/src/mnist_cuda.cu)：GPUに重み・中間値・勾配を保持し、共通のMNISTループへ接続する。
- [dl-cuda.ts](../../../web/scripts/dl-cuda.ts)：CUDA用CLI、WSLの環境確認、nvccビルド・起動を扱う。

初期版は1出力要素を1スレッドで計算し、総和は各スレッド内で直列に評価する。CPU比較用のデバッグ設定を使い、VMの固定配列を共用するためバッチ上限も現在は8件。生成器は式の右辺で使う出力軸の添字だけを復元し、定数式の未使用変数は生成しない。GPUでの高速化やCPUとの精度の一致を測定したものではない。warning修正後のCUDAビルド・学習はまだ再実行していない。
