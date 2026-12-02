# Python VMを活用した自動微分・ディープラーニングフレームワークのアーキテクチャ

以前自作した数式の自動微分を利用したディープラーニングのフレームワークMkFnを、Python VMと統合する場合、PyTorchの使いやすさ、JAXの計算グラフ変換、tinygradの軽量なコンパイラ設計を組み合わせたアーキテクチャがおすすめである。

CUDAとWebGPUを別々に実装するのではなく、共通の中間表現（IR）から各GPU向けのコードを生成する。ESP32まで対象に含めるなら、学習と推論で同じ計算グラフを利用し、デバイスに応じたコードを生成する。

## 1. 以前のMkFnの設計を継承する

[MkFnの記事（Qiita）](https://qiita.com/teatime77/items/f46dd34a19b7052583ed)

2017年に開発されたMkFnは次の構成を持つ。

- C#でニューラルネットワークの順伝播を記述
- ソースコード解析、名前解決、型推論
- 配列のサイズと変数間の依存関係の解析
- 逆伝播の数式の自動生成
- 数式の簡約化
- C++・CUDAのソースコード生成
- MathJaxによる数式の可視化

MLP、CNN、RNN、LSTMの基本的な動作まで実装されていた。この方式は現在の機械学習コンパイラにも通じる。今回はC#の代わりにPythonサブセットを利用でき、構文解析器や抽象構文木（AST）を共用できる。

## 2. おすすめの全体アーキテクチャ

```mermaid
flowchart TD
    P[Pythonサブセット] --> A[Parser / AST・名前解決・型推論]
    A --> B[Bytecode]
    B --> VM[Python VM: 制御・入出力・学習ループ]
    A --> T[Tensor IR: 数式・計算グラフ]
    T --> D[自動微分]
    D --> O[グラフ最適化・数式簡約・演算融合]
    O --> I[Index IR]
    I --> K[Kernel IR: ループ・並列化・メモリ操作]
    K --> C[CUDA: NVIDIA GPU]
    K --> W[WGSL: WebGPU]
    K --> N[C++ / WASM: CPU]
    K --> E[C++: ESP32]
    C --> R[共通実行ランタイム]
    W --> R
    N --> R
    E --> R
    VM --> R
```

重要なのは、Python VMを使ってニューラルネットワークの全演算を逐次実行するのではなく、**Python VMと数値計算コンパイラを分離すること**である。Python VMは学習処理全体を制御し、重い数値計算はコンパイルされたカーネルに任せる。

## 3. Pythonによるニューラルネットワークの記述

### 方法A：数式に近い記述（MkFn方式）

```python
@tensor_function
def forward(x, w, b):
    for i in range(Y):
        u[i] = sum(x[j] * w[i, j] for j in range(X)) + b[i]
        y[i] = sigmoid(u[i])
    return y
```

$$u_i=\sum_{j=0}^{X-1}x_jw_{ij}+b_i$$

$$y_i=\sigma(u_i)$$

コンパイラがコードを解析して逆伝播の数式を生成する。既存のフレームワークにない新しい演算も自由に定義できる。

### 方法B：テンソル演算による記述（PyTorch・JAX方式）

```python
@tensor_function
def forward(x, w, b):
    u = w @ x + b
    return sigmoid(u)
```

内部では方法Aと同等の計算を表現する。一般の利用者は方法B、新しいアルゴリズムの研究には方法Aを使用する。**方法Bの演算そのものを方法Aで定義できるようにする**と、フレームワーク全体を小さく保てる。

## 4. 中間表現（IR）を3段階に分ける

| 中間表現 | 表現する内容 | 主な処理 |
|---|---|---|
| Tensor IR | テンソル演算 | 自動微分、形状推論 |
| Index IR | 添字付き数式、総和 | 数式簡約、添字変換 |
| Kernel IR | ループ、並列処理、メモリ | GPU向け最適化、コード生成 |

### 4.1 Tensor IR

```python
y = relu(w @ x + b)
```

```mermaid
flowchart TD
    w --> MatMul
    x --> MatMul
    MatMul --> Add
    b --> Add
    Add --> ReLU --> y
```

内部データ構造の例：

```python
class TensorNode:
    op: Op
    inputs: list[TensorNode]
    shape: list[int]
    dtype: DType
    attrs: dict
```

この段階ではメモリ上の配置やGPUのスレッド数を考慮しない。

### 4.2 Index IR

テンソル演算を添字付きの数式に変換する。

```python
u[i] = sum(w[i, j] * x[j], j) + b[i]
y[i] = max(0, u[i])
```

| 演算 | 意味 |
|---|---|
| Constant | 定数 |
| Variable | 変数 |
| Index | 添字 |
| Load | 配列要素の参照 |
| Add / Mul / Div | 算術演算 |
| Exp / Log / Sqrt | 数学関数 |
| Select | 条件による値の選択 |
| ReduceSum | 総和 |
| ReduceMax | 最大値 |

このIndex IRが以前のMkFnの数式処理部分に相当する。通常のレイヤーはTensor IRレベルで微分し、ユーザーが定義した新しい演算はIndex IRレベルで微分する構成が考えられる。

### 4.3 Kernel IR

Index IRを実行可能な処理に変換する。

```python
i = global_id(0)
if i < Y:
    s = 0.0
    for j in range(X):
        s += w[i, j] * x[j]
    y[i] = max(0.0, s + b[i])
```

Kernel IRではスレッドID、ループ、条件分岐、メモリの読み書き、スレッドグループ内共有メモリ、バリア同期、アトミック演算を扱う。CUDAやWGSLを直接生成するより、この中間表現を経由することで最適化処理を共通化できる。

## 5. 自動微分の設計

PyTorchのように実行時の演算履歴を記録する方式だけでなく、MkFnと同様に**コンパイル時に逆伝播の計算グラフを生成する方式**を中心にする。

### Reverse-mode AD

順伝播：

$$u=Wx+b$$
$$y=\sigma(u)$$
$$L=\frac12\sum_i(y_i-t_i)^2$$

生成される逆伝播：

$$\delta y_i=y_i-t_i$$
$$\delta u_i=\delta y_i\,\sigma'(u_i)$$
$$\frac{\partial L}{\partial w_{ij}}=\delta u_i x_j$$
$$\frac{\partial L}{\partial x_j}=\sum_i w_{ij}\delta u_i$$
$$\frac{\partial L}{\partial b_i}=\delta u_i$$

```mermaid
flowchart LR
    subgraph F[順伝播]
    A[x, W, b] --> B[u = Wx + b] --> C[y = sigmoid u] --> D[L]
    end
    subgraph G[逆伝播]
    E[delta L = 1] --> H[delta y] --> I[delta u] --> J[delta x, delta W, delta b]
    end
    D --> E
```

逆伝播も順伝播と同じIRで表現する。逆伝播に対しても同じ最適化やコード生成を適用でき、生成した逆伝播をさらに微分することで高階微分にも発展させられる。

将来のAPI：

```python
grad(f)
value_and_grad(f)
jacobian(f)
hessian(f)
jvp(f)
vjp(f)
```

ディープラーニングだけでなく、ロボットの逆運動学、物理シミュレーション、微分方程式の学習、最適制御にも利用できる。

## 6. CUDAとWebGPUのコード生成

| Kernel IR | CUDA | WGSL |
|---|---|---|
| global_id | blockIdx × blockDim + threadIdx | global_invocation_id |
| local_id | threadIdx | local_invocation_id |
| group_id | blockIdx | workgroup_id |
| shared memory | `__shared__` | `var<workgroup>` |
| barrier | `__syncthreads()` | `workgroupBarrier()` |
| buffer | デバイスポインタ | storage buffer |

共通の入力：

```python
@kernel
def add(a, b, c, n):
    i = global_id(0)
    if i < n:
        c[i] = a[i] + b[i]
```

CUDA生成結果：

```cpp
__global__ void add(float* a, float* b, float* c, int n) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < n)
        c[i] = a[i] + b[i];
}
```

WGSL生成結果：

```wgsl
@group(0) @binding(0)
var<storage, read> a: array<f32>;
@group(0) @binding(1)
var<storage, read> b: array<f32>;
@group(0) @binding(2)
var<storage, read_write> c: array<f32>;

@compute @workgroup_size(256)
fn add(@builtin(global_invocation_id) id: vec3<u32>) {
    let i = id.x;
    if (i < arrayLength(&c)) {
        c[i] = a[i] + b[i];
    }
}
```

WGSL側では出力バッファの要素数が `n` と等しいと仮定する。CUDA固有のTensor CoreやWebGPUのデバイスごとの制約などがあるため、すべてを完全に共通化するのではなく、共通IRにバックエンド固有の最適化を追加できるようにする。

## 7. カーネルの融合（Kernel Fusion）

GPUを使う場合、自動微分と同じくらい重要になるのがカーネルの融合である。

```python
a = x * w
b = a + bias
y = relu(b)
```

融合前：3カーネル、2中間バッファ。

```mermaid
flowchart LR
    Mul --> A[中間バッファ] --> Add --> B[中間バッファ] --> ReLU
```

融合後：1カーネル、中間バッファ不要。

```python
y[i] = max(0.0, x[i] * w[i] + bias[i])
```

GPUのメモリに中間結果を書き込む必要がなくなり、カーネルの起動回数も減る。数式の簡約化や代入式の展開と相性がよく、MkFnで実装した数式処理の経験を活かせる。ただし、行列積や総和などを含む演算では、単純に融合するとかえって遅くなることもある。

## 8. Python VMとのメモリ管理の統合

値スタックとデータスタックを使うPython VMのメモリ管理方式は通常の数値計算に適している。ただしGPU上のテンソルには別のメモリ管理を用意する。

```mermaid
flowchart TD
    V[値スタック: 数値・参照・テンソルID] --> T[Tensor Manager]
    D[データスタック: 構造体・ローカル配列] --> T
    T --> C[CPU Memory]
    T --> G[CUDA Memory]
    T --> W[WebGPU Buffer]
```

```cpp
struct Tensor {
    DType dtype;
    Device device;
    int ndim;
    int* shape;
    int* strides;
    int buffer_id;
    size_t offset;
};
```

GPUのバッファはPythonの関数を抜けた時点で直ちに解放できるとは限らない。GPUが非同期で計算を続けている場合があるためである。

| データ | メモリ管理方式 |
|---|---|
| Pythonの数値 | 値スタック |
| ローカル構造体・配列 | データスタック |
| ニューラルネットワークの重み | 永続バッファ |
| 順伝播・逆伝播の中間テンソル | 生存区間解析による再利用 |
| GPUバッファ | バッファプールと実行完了管理 |

計算グラフをコンパイルする方式なら、中間テンソルがどこで不要になるかを事前に解析できる。そのため、テンソルのメモリ管理に必ずしも汎用的なGCを導入する必要はない。

## 9. 学習処理全体をコンパイルする

最初はPython VMで学習ループを実行すれば十分だが、将来的には学習の1ステップ全体をコンパイルできるようにすると効率的である。

```python
@jit
def train_step(w, b, x, t, lr):
    def loss(w, b):
        y = sigmoid(w @ x + b)
        return mean((y - t) ** 2)

    l, (dw, db) = value_and_grad(loss, (0, 1))(w, b)
    w = w - lr * dw
    b = b - lr * db
    return w, b, l
```

Python VM側：

```python
for epoch in range(100):
    for x, t in dataset:
        w, b, loss = train_step(w, b, x, t, 0.01)
```

`train_step` のコンパイル時には順伝播、損失関数の計算、逆伝播、勾配の計算、重みの更新をまとめて最適化できる。GPUからCPUへのデータ転送も必要な場合だけにする。JAXの計算グラフ生成とJITコンパイルが参考になる。

## 10. ESP32への展開

```mermaid
flowchart TD
    C[PC / Colab: CUDAで学習] --> M[学習済みモデル: 計算グラフ＋重み]
    W[ブラウザ: WebGPUで学習] --> M
    M --> I[推論専用コンパイラ: 定数畳み込み・演算融合・量子化・メモリ配置]
    I --> E[ESP32: C++]
    I --> B[ブラウザ: WGSL]
    I --> P[PC: CUDA / C++]
```

ESP32の場合は学習済みモデルの推論用C++コードを生成する。入力サイズが固定なら、必要なメモリ量をコンパイル時に計算し、作業用メモリを静的に確保できる。

ArUcoマーカー検出用CNNや二足歩行ロボットの強化学習モデルにも利用できる。ESP32側に大規模なディープラーニング用ライブラリを搭載せずに済むのが利点である。

## 11. 参考にするとよい既存フレームワーク

| フレームワーク | 参考にする部分 | 優先度 |
|---|---|---|
| [tinygrad](https://github.com/tinygrad/tinygrad) | 軽量なIR、最適化、GPUコード生成 | 最優先 |
| [JAX](https://github.com/jax-ml/jax) | 自動微分、関数変換、JIT | 高 |
| [Autodidax](https://docs.jax.dev/en/latest/autodidax.html) | JAXのコア機能の自作方法 | 高 |
| [Triton](https://github.com/triton-lang/triton) | GPUカーネル言語、並列化 | 高 |
| [Apache TVM](https://github.com/apache/tvm) | テンソル演算の最適化 | 中 |
| [MLIR](https://mlir.llvm.org/) | 多段階の中間表現 | 中 |
| [micrograd](https://github.com/karpathy/micrograd) | 最小構成の自動微分 | 中 |

特にtinygradは、低レベルの演算グラフを構築し、スケジューラでカーネルに分割し、RendererとCompilerを通じてデバイス用のコードに変換する構成であり、今回の目的に近い参考資料である。

## 12. おすすめの開発手順

| 段階 | 開発内容 | 詳細 |
|---|---|---|
| 1 | Tensor IRとCPU実行 | float32、多次元配列、基本演算、行列積、総和 |
| 2 | 自動微分・導出表示 | 逆伝播式の生成、数式簡約、LaTeXによる段階表示、MLPの学習 |
| 3 | Index IR・Kernel IR | 添字付き数式、ループ変換、並列化 |
| 4 | WebGPU・CUDA | WGSLとCUDAの生成、GPUバッファ管理 |
| 5 | 最適化 | カーネル融合、メモリ再利用、コンパイル結果のキャッシュ |
| 6 | ニューラルネットワークの拡張 | CNN、Attention、Transformer、Adam |
| 7 | ESP32への展開 | 推論専用C++生成、int8量子化、静的メモリ確保 |

CPU実行版を残しておくと、CUDAやWebGPUで生成したコードの正しさを検証するための基準実装として利用できる。自動微分については数値微分やPyTorchとの比較テストも用意する。

現在は、活性化関数つき全結合層のPython順伝播式から、バッチ化・平均二乗誤差・逆伝播IRを作り、簡約と導出表示まで実装している。解析は[tensor-source.ts](../web/diagram/ts/python/tensor/tensor-source.ts)、変換と微分は[tensor-autodiff.ts](../web/diagram/ts/python/tensor/tensor-autodiff.ts)、公開入口は[tensor-compiler.ts](../web/diagram/ts/python/tensor/tensor-compiler.ts)を参照する。`analyzeLayerBatch`は外部出力勾配から、`analyzeTrainingBatch`は平均損失から逆伝播を作る。層固有の逆伝播式は手書きしない。

[CLIのanalyze](../samples/deep-learning/README.md)で簡約前後のIR、LaTeX、導出HTMLを確認できる。簡約は[tensor-simplify.ts](../web/diagram/ts/python/tensor/tensor-simplify.ts)、数式整形は[tensor-latex.ts](../web/diagram/ts/python/tensor/tensor-latex.ts)が担当する。VM用C++生成とCPU実行への接続も実装し、後述のMNISTでWSLのC++ビルド・学習・推論まで確認した。数値微分との比較はまだ行っていない。

Python VMへの接続は[tensor-vm.ts](../web/diagram/ts/python/tensor/tensor-vm.ts)、[tensor-vm-cpp.ts](../web/diagram/ts/python/tensor/tensor-vm-cpp.ts)、[tensor_vm.cpp](../runtime/tensor/src/tensor_vm.cpp)に実装した。固定配列の対応、Python制御コードへの変換、VM接続用C++生成、version 8のネイティブ検証・開始、CPUカーネルの同期呼出しを扱う。通常のネイティブ入口はversion 7のままで、登録したCPU集合を使う場合だけstartTensorを使う。既存のブラウザー用KernelApiも維持している。

既存の全結合層サンプルについて、VM用Python・C++ソース・バイトコードの生成、型解析、集合ハッシュの対応を確認した。MNIST用に入力784・出力10とした実行確認は後述する。Colabへの組込みと、VMを使わない単独C++生成は別の作業である。

PCのVM実行経路は[dl-vm.ts](../web/scripts/dl-vm.ts)、C++ホストは[tensor_program.cpp](../platforms/pc/src/tensor_program.cpp)に実装した。既存CLIのgenerate/runからコード生成・保存、Windows用ビルド、VM実行へ接続した。学習データの設定と数値結果の取得・出力は後続作業とし、現在は初期値0の配列で呼出しを行う。APIの詳細と未対応範囲はソースコメントを参照する。

MNISTのデータ入力・SGD学習・テスト推論は、別の`mnist`コマンドとして接続した。[実行手順](../samples/deep-learning/mnist/README.md)、[読込みと分割](../web/scripts/mnist-data.ts)、[CLIと生成](../web/scripts/mnist.ts)、[PCホスト](../platforms/pc/src/mnist.cpp)を参照する。既存の全結合層の順伝播式から生成したカーネルを使う。WSLのg++によるビルド、学習1,001件・テスト101件・1 epochの学習と推論、結果JSONの保存と内容の一致を確認した。全件での学習・評価とWindowsネイティブ実行は未確認。

`mnist --wsl`でWindowsのNode.js・データ保存先を共用し、C++ビルド・学習・推論を既定のWSL内で行う経路を追加した。パス変換と実行の契約は[dl-wsl.ts](../web/scripts/dl-wsl.ts)と[dl-vm.ts](../web/scripts/dl-vm.ts)を参照する。

CUDA生成は[tensor-cuda.ts](../web/diagram/ts/python/tensor/tensor-cuda.ts)、GPU配列・転送・起動・SGDは[tensor_cuda.cu](../platforms/pc/src/tensor_cuda.cu)、MNIST接続は[mnist_cuda.cu](../platforms/pc/src/mnist_cuda.cu)、WSL内のnvccビルド・実行は[dl-cuda.ts](../web/scripts/dl-cuda.ts)に実装した。同じ簡約済みIRからCPU比較用とCUDA用を生成し、GPUに重み・保存値・勾配を保持する。データ処理と評価はCPU版と共用する。`mnist-cuda`をCLIへ接続し、型チェックと実データからのソース生成まで確認した。今回、ビルド・GPU実行・変更後のCPU実行・数値比較は行っていない。[Windows 10のWSL向け導入・実行手順](../samples/deep-learning/mnist/CUDA-WSL.md)を参照する。

## 13. 数式処理・可視化を独立した機能にする

MkFnの[畳み込み層の導出例](../../mkfn/html/ConvolutionalLayer.html)と同様に、順伝播式から自動微分で逆伝播式を導き、式を簡約するまでの過程をLaTeXで表示する。最終式だけでなく途中の導出を、微分器・簡約器の実装と同時に開発する。

### 13.1 導出表示の開発計画

| 段階 | 作業 | 完了時に確認すること |
|---|---|---|
| 1 | 導出記録とLaTeX／HTML整形を実装する | 実装済み。HTMLはブラウザー標準のMathMLで表示する |
| 2 | 微分器・簡約器に導出の記録を追加する | 実装済み。各使用箇所の連鎖律・局所微分・添字変換、寄与の合計と最終簡約を追える |
| 3 | CLIで導出レポートを保存する | 実装済み。analyzeでderivation.tex・derivation.htmlを保存する |
| 4 | Web画面から同じレポートを表示する | CLIと同じ記録から段階ごとの数式を閲覧できる |

現在記録する過程は、使用箇所ごとの連鎖律と局所微分、勾配の添字への対応付けと総和、複数の寄与の合計、その最終簡約とする。中間値を参照する式は維持し、一般的な定義式の展開や実施していない簡約段階は記録しない。最終の逆伝播一覧は、今後C++生成へ渡す数式と対応させる。

途中の式は各変換時に記録し、最終式から後で推測して作らない。最初は全結合層と活性化関数・損失を対象とし、旧例の畳み込みの添字変換は畳み込み対応時に追加する。

記録形式と各APIの正本は[tensor-derivation.ts](../web/diagram/ts/python/tensor/tensor-derivation.ts)のコメントに置く。MathJaxを同梱する案から、追加資産を必要としないMathML表示に変更した。HTMLを直接開いて数式を閲覧し、併記したLaTeXをコピーできる。外部CDNやHTTPサーバーは使わない。

### 13.2 その他の可視化

```python
show_graph(forward)
show_math(forward)
show_math(grad(loss))
show_kernel(forward, target="cuda")
show_kernel(forward, target="wgsl")
show_memory_plan(train_step)
```

ブラウザ上で次の情報を確認できるようにする。

- 順伝播・逆伝播の数式
- 計算グラフ
- 各テンソルの形状と値
- 生成したCUDA・WGSLのコード
- カーネルごとの実行時間
- GPUのメモリ使用量
- 最適化前後の中間表現

既存フレームワークのブラックボックス化を避けたいというMkFnの当初の開発目的にも合っている。

## 14. ディープラーニング専用にしない

汎用的な微分可能数値計算フレームワークとして設計する。

| 応用分野 | 利用する機能 |
|---|---|
| ディープラーニング | 自動微分・GPU計算 |
| ロボットの逆運動学 | ヤコビ行列・最適化 |
| 強化学習 | 並列シミュレーション・勾配計算 |
| 画像処理 | GPUカーネル |
| 物理シミュレーション | 数値積分・並列計算 |
| 格子ゲージ理論 | GPU並列演算・作用の微分 |
| Hamiltonian Monte Carlo | ポテンシャルの勾配計算 |
| 微分可能物理 | シミュレーションの自動微分 |

Python VMに以下の3種類の関数を導入する。

```python
# 通常のVMで実行する関数
def control_robot():
    ...

# GPUなどで並列実行する関数
@kernel
def image_filter():
    ...

# 自動微分・最適化が可能な数値計算関数
@tensor_function
def energy():
    ...
```

`@tensor_function` から `@kernel` に相当する処理を自動生成する。これらのデコレータは提案する新しい言語仕様であり、既存のPython VMに実装済みと仮定しているわけではない。コード例は設計の説明用であり、そのまま実行できることを保証するものではない。MkFnの現時点のソース解析は[旧MkFnのソース解析](mkfn-source-analysis.md)を参照する。

**Python VMを中心として、汎用プログラミング・GPU並列計算・自動微分の3つを統合する。ディープラーニングのフレームワークは、その上に構築するライブラリの一つという位置づけにする。**
