# 旧MkFnのソース解析

解析日：2026-12-02。対象は `D:/usr/prj/mkfn` の保存済みソース。GitのHEADは `3306aa9678a99dbfb2fedcb39046825388237ee5`。

この文書は旧実装を静的に読んだ結果であり、uroa-pyの実装仕様を定めるものではない。旧プロジェクトのビルド、生成器の実行、生成物の再生成、学習、CUDA実行は行っていない。旧ソースは変更していない。

旧リポジトリーには未追跡の生成物・ビルド成果物がある。以下では、生成器の処理と、保存されている生成コードの内容を区別する。生成コードが現在の生成器から完全に再現できることや、各レイヤーが正常に学習することまでは確認していない。

ソースへの相対リンクは、このリポジトリーと `mkfn` が同じ親ディレクトリーにある配置を前提とする。

## 1. 全体像

MkFnは、C#で記述したレイヤーの順伝播を読み取り、逆伝播の数式とC++／CUDAのソースを生成するプログラムである。入力のC#をそのままCLRで実行して演算履歴を記録する方式ではない。

中心となる処理は次の通り。

1. レイヤーのクラス、配列、コンストラクター、`Forward`を独自の構文解析器で読む。
2. 名前解決・型推論を行い、配列の大きさと添字の範囲を調べる。
3. 各配列要素の使用先を調べ、連鎖律から逆伝播の方程式を作る。
4. 添字の置換、記号微分、数式の簡約を行う。
5. 代入文の依存関係から実行順序を決める。
6. 順伝播・逆伝播・パラメーター更新のC++／CUDAコードと、導出過程のMathJaxを生成する。

重要な境界として、旧実装のレイヤー生成器は**出力勾配 `δy` を外部から受け取る**。ネットワーク全体の損失から `δy` を用意する処理は、別の学習コードに置かれている。

```mermaid
flowchart TD
    S[sample/NeuralNetwork.cs] --> P[独自の字句解析・構文解析]
    P --> A[AST・名前解決・型推論]
    A --> F[Forwardの代入文・配列の定義域]
    F --> D[使用先の解析・添字置換・記号微分]
    D --> Q[数式簡約・逆伝播の代入文]
    F --> O[依存関係・実行順序]
    Q --> O
    O --> C[C++生成]
    O --> G[CUDA生成]
    D --> M[MathJaxによる導出の表示]
    Q --> M
    N[学習側：損失計算・出力勾配δy] --> B[生成済みBackwardの呼出し]
    C --> B
    G --> B
```

## 2. 調査した主要ファイル

| ファイル | 主な責務・入口 |
|---|---|
| [Program.cs](../../mkfn/Program.cs) | `MkFn.Singleton`を作り、`MkFn.Main()`を呼ぶ |
| [mkfn.csproj](../../mkfn/mkfn.csproj) | .NET Framework 4.6.1の生成器。コンパイル対象ファイルの一覧 |
| [SyntaxAnalysis.cs](../../mkfn/SyntaxAnalysis.cs) | `Main`、`ReadLexParseSourceFile`、C#サブセットの解析 |
| [LexicalAnalysis.cs](../../mkfn/LexicalAnalysis.cs) | 行ごとの字句解析、コメント除去 |
| [Syntax.cs](../../mkfn/Syntax.cs) | クラス・文・数式・変数参照・LINQの内部表現 |
| [NameResolution.cs](../../mkfn/NameResolution.cs) | 名前解決、数値型・配列要素型の推論 |
| [DeepLearning.cs](../../mkfn/DeepLearning.cs) | `DeepLearning`、`MakePropagation`、配列分類、添字変換、依存解析 |
| [SymbolicComputation.cs](../../mkfn/SymbolicComputation.cs) | `Differential`、`DifferentialLINQ`、`Subst`、`SimplifyExpression` |
| [Helper.cs](../../mkfn/Helper.cs) | 数式の構築、ASTの走査・置換、範囲の操作 |
| [Assertion.cs](../../mkfn/Assertion.cs) | 順伝播の代入・添字に対する前提の表明 |
| [SourceCodeGeneration.cs](../../mkfn/SourceCodeGeneration.cs) | 多次元添字とバッチ添字の平坦化 |
| [output/C.cs](../../mkfn/output/C.cs) | 代入文、総和・積・最大値をC系コードへ展開 |
| [output/CUDA.cs](../../mkfn/output/CUDA.cs) | C++とCUDA両方の生成、ヘッダー、メモリー、パラメーター更新 |
| [output/MathJax.cs](../../mkfn/output/MathJax.cs) | 数式のTeX表現とHTML出力 |
| [sample/NeuralNetwork.cs](../../mkfn/sample/NeuralNetwork.cs) | 利用者が記述するレイヤーの順伝播と組込み関数の宣言 |
| [src/Layer/LayerNET/DeepLearning.cs](../../mkfn/src/Layer/LayerNET/DeepLearning.cs) | レイヤー接続、損失計算、バッチ学習の呼出し順 |
| [src/Layer/Layer/FullyConnectedLayerF.cpp](../../mkfn/src/Layer/Layer/FullyConnectedLayerF.cpp) | 保存済みの全結合層C++生成物 |

`output/CUDA.cs`という名前でも、C++の生成処理を含む。`src/CPP`などの旧生成物ではなく、現在の`MakeSourceCode`が出力する`src/Layer/Layer`・`src/Layer/LayerCUDA`を中心に照合した。

## 3. 起動と入力の読込み

`SyntaxAnalysis.cs`の`Main`は、実行ファイルの配置から`HomeDir`を求め、`sample/NeuralNetwork.cs`を固定の入力として読む。`Program.Main`に渡されたコマンドライン引数で入力ファイルを選ぶ処理はない。

読込み後は次の順で処理する。

1. 基底クラス`Layer`を見つける。
2. 損失を示す名前`E`、範囲関数`Range`、導関数`σ_prime`・`tanh_prime`を取得する。
3. `Layer`のサブクラスをレイヤーとして集める。
4. `ResolveName`を行い、レイヤーごとに`TypeInference`を行う。
5. `DeepLearning()`で各レイヤーの逆伝播とコードを生成する。

`Class.IsSubClass`の実装は`Parent == cls`であり、この選択処理は直接の継承を判定している。

入力には全結合層、畳み込み、MaxPooling、RNN、LSTM、DNCのクラスがある。ただし、入力例の存在は、すべての式が完全に微分できることや、各モデルの実行成功を意味しない。

## 4. 独自C#サブセットと内部表現

`ReadStatement`が読む文は、代入、`return`、`foreach`である。通常のC#コンパイラーとして任意の構文を処理する実装ではない。式には配列参照、関数呼出し、四則演算、配列生成、LINQの集計などを表す構造がある。

| 内部型 | 内容 |
|---|---|
| `Class`・`ArrayType` | クラス、配列の要素型と次元数 |
| `Variable` | 名前、型、親、定義域`Domain`、フィールド分類 |
| `Function` | 仮引数と本体 |
| `Assignment`・`ForEach` | 代入文とループ |
| `Number` | 数値定数 |
| `Reference` | 解決済み変数`VarRef`と添字列 |
| `Apply` | 演算子・関数と引数列 |
| `LINQ` | 束縛変数、選択式`Select`、集計関数`Aggregate` |

式の基底型`Term`には`Value`という係数がある。`Number`では数値そのもの、その他の式では式に掛かる係数として使う。単項負号や減算も、独立した減算ノードを作る代わりに係数の符号を反転して表す。

`Eq`は係数と本体を比較し、`EqBody`は係数を除いた本体を比較する。`Reference`は名前だけでなく、参照する`Variable`と添字で同一性を調べる。`Apply`の比較は引数の順序も見るため、任意の交換則を使った同値判定ではない。`LINQ.EqBody`は同じオブジェクトかを判定する。

名前解決は、式から親をたどり、LINQ変数、`foreach`変数、関数引数、クラスのフィールド・メソッド、基底クラスを調べる。型推論は、配列参照の要素型、数値演算の型の昇格、呼出しの戻り値型などを設定する。

## 5. 配列サイズとフィールドの分類

`SetDomainFromConstructor`は、コンストラクター内の配列への代入の右辺を、その配列の`Domain`として保存する。例えば`w = new float[Y, X]`から、`w`の軸長を表す式`Y, X`を保持する。コンストラクターを実行して数値を観測する処理ではない。

`SetFieldKind`はフィールドを次のように分類する。

| 分類 | 判定・用途 |
|---|---|
| `DomainField` | 配列サイズやループ範囲に使う整数。`X`・`Y`など |
| `CalculatedField` | 入力`x`と、順伝播の代入先。中間値・出力・勾配など |
| `ParameterField` | 上記で分類されず残ったフィールド。全結合層では`w`・`b` |

`DeepLearning`は`Forward`直下に`foreach`が1個あることを前提とし、その下の代入文を集める。`AssertForwardAssignment`は、左辺の各添字が囲んでいるループ変数に対応することを表明する。1個の配列に複数の代入定義がある一般的なプログラムを、そのまま解析する設計ではない。

## 6. 逆伝播の式を導く処理

`DeepLearning`は、`DomainField`以外のフィールドに対応する`δ`変数を作る。各フィールドについて、順伝播の右辺でその配列を読む参照を集める。出力`y`のように右辺から使われないフィールドには、ここで逆伝播の代入を作らず、その出力勾配を外部から受け取る。

ある配列要素`v`を使用する代入先を`q`とすると、構築する式は概念的に次の形になる。

$$
\delta v = \sum_{q\text{ uses }v} \delta q\,\frac{\partial q}{\partial v}
$$

単にスカラーの連鎖律を適用するだけでなく、どの添字について総和するかを求める必要がある。中心となるのが`NormalIndexes`と`MakePropagation`である。

1. `NormalIndexes`で、計算する勾配の左辺の標準的な添字を決める。
2. `MakePropagation`で使用先の代入を複製し、元の使用箇所に対応する参照を保持する。
3. 使用箇所の添字を勾配側の添字へ置換する。使用箇所の添字に現れない代入先の軸は、総和の候補にする。
4. `Subst`で置換し、`SimplifyExpression`で微分前の式を整理する。
5. `Differential`で局所的な導関数を作る。
6. 局所的な導関数を簡約し、使用先の勾配を掛け、必要な総和を付ける。
7. 同じ変数への各使用箇所の寄与を加え、もう一度簡約して逆伝播の代入文にする。

つまり簡約は微分後の最後に1回だけではなく、添字置換後、局所微分後、寄与の加算後にも使われている。

`Propagation`は導出途中の式も保持する。`Delta`、`DeltaSubst`、`DeltaSimple`、`RightDiff`、`RightDiffSimple`を使って、置換前後・微分前後・簡約前後をMathJaxで表示する。

## 7. 全結合層での具体例

`sample/NeuralNetwork.cs`の`FullyConnectedLayer.Forward`は、次の2本の順伝播式を持つ。

$$
u_i = \sum_{j=0}^{X-1} x_j w_{ij} + b_i, \qquad y_i=\sigma(u_i)
$$

利用者のレイヤー定義に`Backward`はない。保存済みの`FullyConnectedLayerF.cpp`には、この順伝播に対応する次の逆伝播がある。

$$
\begin{aligned}
\delta u_i &= \delta y_i\,\sigma'(u_i) \\
\delta x_j &= \sum_i \delta u_i w_{ij} \\
\delta w_{ij} &= \delta u_i x_j \\
\delta b_i &= \delta u_i
\end{aligned}
$$

例えば`δx`では、順伝播の`x[j]`を固定すると、その値を使用する出力軸`i`が残るため、`i`について総和する。`δw[i,j]`では重みの2軸を固定でき、1件のデータに対する式にはこの総和が残らない。

生成コードは`Forward`、`Backward`、`UpdateParameter`を別関数にしている。`Backward`でパラメーターを更新せず、先に全層の勾配を計算してから更新する。

## 8. 活性化関数と微分規則

`Differential`にある主な分岐は次の通り。

| 対象 | 旧コードの処理 |
|---|---|
| 数値定数 | 0を返す |
| 変数参照 | 微分対象と`Eq`で一致すれば1、それ以外は0 |
| 加算 | 各引数の微分を加算 |
| 乗算 | 各因子を1個ずつ微分した積を加算 |
| `σ` | `σ_prime(argument)`と引数の微分を掛ける |
| `tanh` | `tanh_prime(argument)`と引数の微分を掛ける |
| `MaxPool` | 特殊な`MaxPoolPrime`式を作る |
| LINQ | `DifferentialLINQ`へ渡す |

`DifferentialLINQ`は参照の添字を対応付けて`Select`を微分する。一般の集計の微分を扱う実装ではなく、総和以外を未実装とする分岐がある。

活性化関数は、任意のメソッド本体を読み込んでその導関数まで自動生成しているわけではない。`σ`・`tanh`を名前で識別し、フレームワーク側が用意した導関数へ接続する。レイヤーの利用者は、活性化関数を含む順伝播だけを書けばよい。

`sample/NeuralNetwork.cs`では`σ_prime(z) = σ(z) * (1 - σ(z))`を定義している。生成時の`ASCII`変換で`σ`を`sigmoid`へ変換し、C++の[実行補助関数](../../mkfn/src/Layer/Layer/MkFn.cpp)とCUDAの[実行補助ヘッダー](../../mkfn/src/Layer/LayerCUDA/MkFn.h)に`sigmoid`・`sigmoid_prime`の実体がある。

一方、入力側の`exp`・`tanh`・`tanh_prime`などには0を返す仮の本体もある。これらを通常のC#として実行することと、生成器が名前・型を読むことは別である。今回確認したCPU補助実装でシグモイドの実体は確認できたが、それだけで他の活性化関数の実行経路も完成しているとは判断しない。

## 9. 数式簡約の構成

`SimplifyExpression`は式を走査し、関数適用の引数を再帰的に簡約する。加算・乗算は次の手順で整理する。

1. 同じ演算の入れ子を引数列へ展開する。
2. `EqBody`が一致する項を探し、係数をまとめる。
3. 加算では係数0の項を除く。
4. 乗算では係数をまとめ、その積が0なら0にする。係数として取り込んだ定数因子を除く。
5. 引数が1個なら、その項を直接返す。

この構造により、加算の0除去、定数の集約、`a+b+2*b`のような同類項の係数の加算を扱う。微分で発生する0や1を整理してからコード生成する点が重要である。

ただし、これは汎用の数式処理系ではない。交換則による引数の正規化、任意の分配・因数分解、定義域を調べる高度な処理、浮動小数点の特殊値まで保存する変形は確認していない。また、実装には移植前に確認すべき箇所がある。第14節に具体例を記す。

## 10. 依存関係とC++／CUDA生成

`AssignmentDependency`は、代入先の変数から代入文への表を作り、右辺が読む変数から代入文間の依存関係を求める。`SortAssignment`は、依存する代入を処理済みのものから取り出す。全結合層の順伝播では、`u`を計算してから`y`を計算する順になる。

### C++

`CppMakeForwardBackward`は、整列済みの代入文ごとに出力の添字を走るループとバッチループを生成する。外側には`#pragma omp parallel for`を出力するため、旧生成物は単なる直列ループだけではなくOpenMPを使う形である。実際に並列化されるかはビルド条件にも依存し、今回は確認していない。

`StatementCode`はLINQの総和を、0で初期化する作業変数と加算ループへ展開する。積は1からの乗算、最大値は最小値相当の初期値からの比較・添字保存へ変換する。生成コードには元のC#式をコメントとして残す。

### CUDA

`CudaMakeForwardBackward`は、基本的に代入文ごとにカーネルと起動関数を作る。`MakeKenel`はバッチ位置を`threadIdx.x`、出力の添字を`blockIdx.x/y/z`へ対応付ける。起動時のスレッド数は`BatchSize`である。

`MakeStartKenel`は、依存する代入の完了イベントを`cudaStreamWaitEvent`で待ち、対応するストリームでカーネルを起動し、終了イベントを記録する。`Forward`・`Backward`は各起動関数を呼ぶ。全演算を1カーネルへ融合する方式ではない。

このGPU配置にはブロックあたりのスレッド数など実機側の制約が関係する。任意のバッチサイズで起動できることまでは、生成器の記述だけから保証できない。

### 出力先

`MakeAllSourceCode`はCUDAのfloat・double、C++のfloat・doubleを生成する。`OutputVariation`でクラス名の接尾辞や`float`文字列を置換する。

| 種別 | 通常の出力先 | 全結合層の例 |
|---|---|---|
| C++ | `src/Layer/Layer/` | `FullyConnectedLayerF.h/.cpp`、`FullyConnectedLayerD.h/.cpp` |
| CUDA | `src/Layer/LayerCUDA/` | `FullyConnectedLayerCudaF.h/.cu`、`FullyConnectedLayerCudaD.h/.cu` |
| MathJax | `html/` | `FullyConnectedLayer.html` |

`Z:/`が存在すると別の開発用パスへ出力する分岐もある。旧生成器を実行するとソース・HTMLを書き込むため、この解析では実行していない。

## 11. バッチ配置とメモリーの所有

元のレイヤー定義にはバッチ軸がない。生成時に`CalculatedField`へバッチ軸を追加する。`OffsetFromIndexes`は元の多次元添字を平坦化した後、計算値について次の位置を使う。

```text
計算値・勾配：元の要素位置 * BatchSize + batchIndex
共有パラメーター：元の要素位置
```

全結合層では`x[j * B + n]`、`u[i * B + n]`、`y[i * B + n]`となる。バッチ軸が最も内側で、uroa-pyの現在の宣言にある行優先の`[B,X]`とは配置が異なる。

`w[i,j]`と`b[i]`はバッチ間で共有するが、`δw[i,j]`と`δb[i]`はバッチごとに保存する。したがって、旧生成物の重み勾配の作業領域は`Y * X * B`要素であり、集計後の`Y * X`要素だけを持つ設計ではない。

生成器の`created_flds`からは入力`x`と出力勾配`δy`を除外する。これらは外部から渡す。重みなどは生成コンストラクター側で確保し、計算値・勾配のバッチ領域は`Allocate`、対応する解放は`Free`を生成する。共有パラメーターの解放などはデストラクター側にある。

`AllocateConnectLayers`は、次層の入力を前層の出力へ、前層の出力勾配を次層の入力勾配へ接続する。レイヤー間の受渡しに同じ配列を使う構成である。

## 12. 学習側の損失・逆伝播・更新

`src/Layer/LayerNET/DeepLearning.cs`の`UpdateMiniBatch`は次の順に呼び出す。

1. 入力データを設定する。
2. 先頭から全レイヤーの`Forward`を呼ぶ。
3. 最終出力を読み出す。
4. `CostDerivative`と`Cost`を計算する。
5. 最終層の`δy`へ`cost_derivative`を渡す。
6. 末尾から全レイヤーの`Backward`を呼び、同期する。
7. 各レイヤーの`UpdateParameter`を呼ぶ。

この経路の`CostDerivative`は`y-t`を計算する。`Cost`はその二乗和を出力要素数全体`N=B*Y`で割る。

$$
C_{\mathrm{display}} = \frac{1}{N}\sum_k(y_k-t_k)^2,
\qquad \delta y_k\text{ に渡す値}=y_k-t_k
$$

この2つは、表示する平均二乗誤差とその厳密な導関数`2*(y-t)/N`という対応にはなっていない。旧コードの値をそのまま記録したもので、今回の解析で係数を補正して解釈していない。

生成した`UpdateParameter`は、バッチごとの勾配を合計して次の更新をする。確認した全結合層の更新にはバッチ件数での除算がない。

$$
w_{ij}\leftarrow w_{ij}-\eta\sum_n\delta w_{ij,n},
\qquad b_i\leftarrow b_i-\eta\sum_n\delta b_{i,n}
$$

同じ学習ソースにはsoftmaxと交差エントロピー相当の計算をまとめた`SoftMax`もあるが、上記の`UpdateMiniBatch`は`CostDerivative`と`Cost`を呼ぶ。関数が存在することと、この経路で使われていることを区別する必要がある。

## 13. 時間軸・畳み込み・最大値の特殊処理

`MakePropagation`には、単純な全結合層以外を扱うための処理もある。

- 時刻添字`t-1`を読む参照から、逆向きの使用先を表す`t+1`の式を作る。
- 畳み込みの`x[i+p,...]`から、入力位置を固定した`i0-p`のような添字へ置換する。総和範囲は元の範囲と有効な範囲の共通部分で求める。
- MaxPoolingでは最大値の位置を保存する配列を追加し、`MaxPoolPrime`の式を使って勾配を戻す。

これは任意の添字式や任意の制御フローを逆変換する汎用処理ではない。条件分岐・表明・例外によって、対応する添字の形が限定されている。

## 14. 未対応箇所と移植前に確認する点

以下は静的読解で確認した制約または懸念であり、実行による再現結果ではない。

| 箇所 | 観察した内容 |
|---|---|
| 微分の演算範囲 | 除算は構文解析できるが、`Differential`に`DivFnc`の微分分岐がない。構文対応と微分対応は別である |
| 任意の関数 | `exp`などの一般関数を、その関数本体から微分する処理は確認できない。未知の関数は表明失敗・nullに至る分岐がある |
| 明示的な未実装 | `Mat`・`Row`・`C`の微分は、未実装コメント付きで0を返す。DNCなどの式を完全対応とみなせない |
| LINQの微分 | 添字の対応付けに件数の前提があり、総和以外を未実装とする分岐もある |
| 同じ参照の複数使用 | `DeepLearning`に、同じ代入文内で同じ変数参照を使う場合の未解決コメントがある。参照の出現単位と式の微分単位の対応は要確認 |
| 乗算の簡約 | `SimplifyExpression`の同一本体の集約は、乗算でも係数を掛けて一方の項を削除する。指数を増やす処理がなく、`a*a`を`a`へ縮める経路が読み取れる。移植時にこの分岐をそのまま採用しない |
| 係数付き参照の微分 | `Differential`は参照を係数込みの`Eq`で比較する。一方、負号は参照の`Value`へ入る。係数を除いた同一性と係数の微分への反映は、別途確認が必要 |
| 依存関係の循環 | `SortAssignment`は処理できない残りをデバッグ出力してループを抜ける。完備した利用者向け診断ではない |
| エラー検査 | 前提の多くが`Debug.Assert`で書かれている。Releaseビルドでも同じ検査が働くとは扱わない |

これらの観察は、保存済みの全結合層生成コードに逆伝播式がある事実とは両立する。生成物があることを、微分・簡約器があらゆる入力に対して正しいことの根拠にはしない。

## 15. uroa-pyの再設計で参照する境界

旧実装から引き継ぐ中心は、順伝播の記述、添字と使用先の解析、連鎖律、式の簡約、生成コードの確認という流れである。全結合層の逆伝播本体を別途手書きする必要はない。

一方、旧実装とuroa-pyで検討中の宣言には次の違いがある。

| 項目 | 旧MkFn | 現在のuroa-py宣言案 |
|---|---|---|
| 入力言語 | C#のレイヤークラス | Pythonの層クラスの`__init__`と`forward` |
| 微分の入口 | レイヤーの出力勾配`δy`を外部から受け取る | 外部出力勾配からの逆伝播と、スカラー損失の勾配1を同じ処理で扱う宣言 |
| 活性化 | `σ`・`tanh`の導関数へ組込み規則で接続 | 活性化の呼出しと導関数を数式IRで扱う宣言 |
| バッチ軸 | 元の要素位置の後ろに追加 | 1件分の式へ先頭のバッチ軸を追加し、行優先配置へ変換する宣言 |
| パラメーター勾配 | バッチ別に保存して更新時に総和 | バッチで集計した勾配を保存する宣言 |
| 損失の正規化 | 表示用の平均と、残差を渡す微分が分離 | `sum((y-t)^2)/(2*B)`とその微分を統一する宣言 |
| CPU実行 | OpenMP付きC++生成 | 最初は直列C++をCUDAの比較基準にする宣言 |
| モデル固有のデータ | 層のフィールドと勾配の宣言も生成 | Pythonの層定義と微分結果から、配列メンバーとカーネルを生成する宣言 |
| 実装状態 | 生成器と保存済み生成物がある | CLI、CPU配列、解析・微分・簡約、LaTeX・導出HTMLの出力を実装済み。C++生成・数値実行は未実装 |

uroa-py側の参照先は、[数式IR](../web/diagram/ts/python/tensor/tensor-ir.ts)、[解析・微分・生成の入口](../web/diagram/ts/python/tensor/tensor-compiler.ts)、[共通C++配列の宣言](../runtime/tensor/include/tensor.h)、[CLIの操作案内](../samples/deep-learning/README.md)。これらの仕様はそれぞれのソースコメントを正本とし、この文書は旧ソースとの対応を読むために使う。

## 16. 確認範囲

- 生成器の入口から、解析、添字変換、記号微分、簡約、依存解析、C++／CUDA・HTML出力までを静的に追った。
- 全結合層について、入力の順伝播式、生成器の処理、保存済みC++の順伝播・逆伝播・更新を照合した。
- 別プロジェクトの学習側から、出力勾配の設定、レイヤー接続、更新順序を確認した。
- ビルド・生成器実行・生成物の再現確認・数値微分との比較・学習・CPU／CUDA実行は行っていない。
- 初回のソース解析では本書だけを追加した。その後、uroa-pyの宣言見直しとCLI追加に合わせて第15節の対応表と参照先を更新した。旧MkFnは変更していない。
