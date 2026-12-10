# Python移行計画

作成日：2026年12月10日

本書は、TypeScriptで実装してきた言語処理・数式処理・コード生成をPythonへ移すための作業計画である。移行対象、TypeScript・C++との分担、実施順序と完了条件をまとめる。字句解析・構文解析・通常プロファイルの名前解決・型推論と、ソース・専用宣言によるimportをCPython向けに実装した。Webからの切替・コード生成・Formal専用解析は未着手である。

DB・自動証明・業務アプリケーションの開発方針は[Formal開発計画](formal/formal_development_plan.md)を参照する。本書はその開発順序や言語意味論を置き換えず、共通の言語処理基盤をPythonで開発するための計画とする。[現在の配置](project-layout.md)と[Python VMの説明](python-vm-overview.md)は移行前の構成を含む。各段階の切替時に関連文書を更新する。

## 1. 目的と基本方針

これまでは、アプリケーションとPython処理系の大部分をTypeScriptで実装し、Pythonは主に小さい教材プログラムに利用してきた。今後はDBシステムと自動証明システムをPythonで開発するため、それらが利用する字句解析・構文解析・意味解析・コード生成もPythonへ集める。

- Pythonは、言語の意味を判断・変換する処理、DB、自動証明、記号処理、C/C++・CUDAソース生成を担当する。
- TypeScriptは、ブラウザーの画面、入力、描画、BLE、WebGPU、Worker、Wasmへの接続と、その場で必要な小さな処理を担当する。
- 共通C++ VM・ProtocolとCPU/CUDAの実行本体はC++に置く。Python移行を理由にVMや通信形式を作り直さない。
- 最初はCPythonで移行先を開発する。自作Pythonでコンパイラ自身を実行することは、初期移行の前提にしない。
- DB・証明系は必要な機能から並行して開発する。すべての教材機能や数値処理の移行完了を待たせない。
- 移行と新しい言語機能の追加を区別する。構文・数値モデル・メモリー管理の変更は別の課題として扱う。
- 生徒が処理とデータの変化を追える単純な実装を優先する。汎用プラグイン基盤、不要な設定層、二重の状態管理は追加しない。

本書は将来の作業を記載する。実装時の入出力・形式・制約の正本は、対応するソースの宣言・定義付近のコメントに置く。

現在の作業範囲は字句解析・構文解析・変数参照の解決・型推論までとする。実装の単純さを最優先し、TypeScript版の直接的な移植を基本とする。コード生成器の移植、コンパイラ自身のVM実行、形式検証への対応はこの作業に含めない。`keyword`・`re`・`json`・`enum`・`pathlib`の置換は後回しにする。

Python版フロントエンドは`python/uroaCompiler/`に置く。教材向けの構文範囲を超えるソースは、CPythonの`ast`で読み取り、`sourceParser.py`で位置付き構文木に対応付け、`sourceSemantic.py`で参照解決と型推論を行う。コンパイラ自身が使うデコレーター・継承・複合型注釈・内包表記・例外処理をこの経路で扱う。標準ライブラリの宣言は`stubs/*.pyi`に置き、解析対象をimport・実行しない。この経路の結果は静的解析専用であり、VM用コード生成やコンパイラ自身のVM実行への対応を意味しない。

## 2. 現在の構成と移行後の分担

現在は、[PythonBlock](../web/diagram/ts/python/python-block.ts)からTypeScriptの解析器・生成器を呼び出し、その結果をブラウザーWorker、ESP32、Colabへ渡している。PC用CLIも同じTypeScriptの解析・生成モジュールを使用する。

移行後は、次の流れを基本とする。Python処理をブラウザーから呼ぶ方法は第4節で検討する。

```text
Pythonソース・API定義・実行先の指定
    ↓
Python：字句解析 → 構文解析 → 意味解析
    ├─ Formal：必要な静的解析・証明課題生成
    └─ 生成：バイトコード・C/C++・CUDA・デバッグ情報・表示用データ
             ↓
TypeScript：画面表示・ブラウザー内コンパイル・Worker・機器転送
Python等のホスト処理：PC/Colabのビルド・実行への接続
             ↓
C++：共通VM・CPUカーネル・CUDAカーネル・機器処理
```

### 2.1 Pythonへ移す機能

以下のパスは、特記しない限り`web/diagram/ts/`からの相対パスである。

| 機能 | 現在の主なファイル | 移行先の責務 |
|---|---|---|
| 字句解析 | `python/lex.ts` | 位置・インデント・論理改行を持つトークン列の生成 |
| 構文解析・構文木・ソース表現生成 | `python/parser.ts`、`syntax.ts` | 言語プロファイルに従う構文木の生成・操作 |
| 名前解決・型推論・型検査 | `python/semantic.ts`、`global-scope.ts` | 名前・型・変数配置・実行先制約の解析 |
| 組込みモジュールの定義解釈・引数対応 | `python/module-api.ts` | API定義の解釈、位置・キーワード引数の対応 |
| Formal解析 | `python/formal-*.ts`、`ownership.ts` | 宣言・本体・所有権・初期化の解析。今後のVCGと接続 |
| アセンブリ・バイトコード生成 | `python/bytecode.ts` | 解析結果から既存VM用のコードを生成 |
| 数値カーネルの検査・IR・C生成 | `python/kernel.ts`、`kernel-ir.ts`、`kernel-c.ts` | 静的制約の検査から中間表現・C・登録情報の生成まで |
| Remoteのコンパイル | `python/remote.ts` | 公開署名の収集、代理型、ブラウザー側・ESP32側の成果物の生成 |
| Tensor解析・微分・簡約 | `python/tensor/tensor-source.ts`、`tensor-ir.ts`、`tensor-autodiff.ts`、`tensor-simplify.ts`、`tensor-compiler.ts` | 数式IRの構築・変換 |
| TensorのVM接続用コード・C++・CUDA生成 | `python/tensor/tensor-vm.ts`、`tensor-vm-cpp.ts`、`tensor-cuda.ts` | 制御用バイトコードと数値カーネルの生成 |
| 数式整形・導出記録・静的レポート生成 | `python/tensor/tensor-latex.ts`、`tensor-derivation.ts` | LaTeX・MathML・静的HTMLと導出データの生成 |

構文木・型・IRはPython側で保持する。解析の各段階でPythonとTypeScriptの間を往復する構成にはしない。

現在のFormal解析には、新しい弱参照・メモリー管理仕様への移行が未完了の部分がある。既存TypeScript実装を完成済みの仕様として移植せず、Formal開発計画と必要な使用例を確認して移す。通常教材の共有参照・GCと、Formalの所有権・弱参照の規則を混同しない。

### 2.2 TypeScriptに残す機能

| 機能 | 現在の主なファイル・フォルダー | 残す範囲 |
|---|---|---|
| 起動・終了・画面構成 | `main.ts`、`colab-main.ts`、`index.ts` | DOM・イベント・画面資源の寿命 |
| キャンバス・UI・共有参照 | `canvas.ts`、`ui.ts`、`diagram_util.ts` | 入力、選択、配置、描画 |
| ブロック・実行順・ポート | `block.ts`、`procedure.ts`、`port.ts`、`runtime.ts` | 編集、diagram実行、値配送、停止・取消 |
| ポートの型・保存復元 | `data_type.ts`、`json-util.ts`、`index.ts` | UI側の値検査とコピー、JSON保存・復元 |
| Python編集・ソース選択・デバッグ表示 | `python/highlight-editor.ts`、`source-dialog.ts`、`debugger-view.ts` | IME、選択、スクロール、F9、診断・停止値の表示 |
| ブラウザー実行接続 | `python/browser-runtime.ts`、`browser-vm-worker.ts`、`browser-abi.ts`、`browser-dependencies.d.ts` | Worker、Wasm、メモリー受渡し、ブラウザー向け型 |
| ブラウザー内Cコンパイル | `python/browser-kernel-worker.ts`、`wasi-host.ts` | 既存コンパイラー、仮想FS、Binaryenへの接続 |
| Colabの画面側接続 | `python/colab-runtime.ts` | Colabコールバックへの要求・状態取得・停止 |
| 機器通信 | `ble-wifi/`、`protocol/`、`rpc/`、`transport/` | ブラウザー側の通信・認証・接続管理・codec |
| 機器UI・カメラ | `hardware/`、`camera/` | 機器操作、通知、カメラ権限、画像・映像の寿命 |
| グラフ | `plot/` | 描画、表示用履歴、軸の統計 |
| AI・音声の画面側処理 | `ai/`のブロックと音声認識 | ブラウザーの入力・カメラ・音声・取消と表示 |
| Remote実行接続 | `python/remote-session.ts` | WorkerとESP32の準備・起動・停止・要求配送 |

画面内で完結する小さな計算までPythonへ移す必要はない。例えば`highlight-editor.ts`の表示用字句分割は、未完成の入力も色分けするため、コンパイラーの字句解析とは独立してTypeScriptに残す。

WebGPUは今後利用する場合も、デバイス・バッファー・描画や実行の接続をTypeScriptが担当する。現在削除済みのWebGPU再生ブロックを、この移行作業で復活させる計画ではない。

### 2.3 ファイル内で分担を切り分ける機能

| 対象 | Pythonへ移す部分 | TypeScriptに残す部分 |
|---|---|---|
| `python/python-block.ts` | 解析・生成の実処理 | UI、要求、結果表示、転送・実行操作 |
| `python/browser-runtime.ts` | 現在呼び出しているバイトコード・カーネルC生成 | コンパイルWorker・実行Workerの制御 |
| `python/semantic.ts` | API定義の解釈と意味解析 | ブラウザー資産の取得を担う接続部分 |
| `python/debug-info.ts` | PC・変数・型・スロット・ソース位置の対応生成 | 表示用の型、選択行から停止PCを照会する処理 |
| `python/editor-diagnostics.ts` | 診断内容と対象範囲の決定 | エディターへの座標変換・表示接続 |
| `block.ts`の計算、`procedure.ts`の分岐・繰返し、`control/pid.ts` | Pythonとして共用・機器実行・解析・証明する必要が生じた計算 | 既存diagramの小さな計算・進行・UI |
| `ai/ai-client.ts`、`gemini-vision-client.ts` | 今後DB・証明系が必要とするAI利用処理 | 現在の教材がブラウザーから直接利用する要求・取消 |

CalcBlock・CompareBlockが使う数式解析器は`web/shared/parser/`にあり、Python用の`parser.ts`とは別である。Pythonコンパイラの移行に伴って自動的に置き換えず、計算ブロック自体をPythonへ移す必要が生じた時点で検討する。

## 3. ソース配置と既存資産

共通Python処理は、リポジトリー直下の`python/uroaCompiler/`へ置く。当面の実行環境は本家Python（CPython）とする。現在の宣言はCPython 3.12を対象とする。

### 3.1 現在のPythonフロントエンド

| Pythonファイル | 対応するTypeScript | 主な宣言 |
|---|---|---|
| [lex.py](../python/uroaCompiler/lex.py) | `lex.ts` | `TokenType`、`TokenSubType`、`Token`、`lexicalAnalysis` |
| [syntax.py](../python/uroaCompiler/syntax.py) | `syntax.ts` | `AbstractSyntaxNode`、`Term`、`RefVar`、`App`、各文・宣言、`Module` |
| [parser.py](../python/uroaCompiler/parser.py) | `parser.ts` | `PythonParseOptions`、`Parser`、`parsePython` |
| [globalScope.py](../python/uroaCompiler/globalScope.py) | `global-scope.ts` | `collectScopeGlobals` |
| [moduleApi.py](../python/uroaCompiler/moduleApi.py) | `module-api.ts` | 組込みモジュールの型、定義読込み、引数対応 |
| [kernel.py](../python/uroaCompiler/kernel.py) | `kernel.ts` | 通常の型推論が参照するカーネルの型と静的解析。C生成は含めない |
| [semantic.py](../python/uroaCompiler/semantic.py) | `semantic.ts` | API・変数・関数・束縛・推論結果の型、`PythonResolver`、`resolvePython`、`analyzePython` |
| [moduleLoader.py](../python/uroaCompiler/moduleLoader.py) | Python版で追加 | `.py`・`.pyi`の読込み、import先の公開名、解析状態とクラスIDの共有 |

クラス名・メソッド名・関数名・フィールド名はTypeScript版を維持する。既存の`PrimaryExpression`等も同じ綴りを保ち、snake_caseへ変換しない。Pythonで必要なコンストラクターだけは`__init__`とする。構文木とパーサーのgetterは同名の通常メソッドとし、`children()`・`fncName()`・`token()`のように呼び出す。`Token`の引数名はcamelCaseの`subType`・`charPos`に揃える。

TypeScriptのinterfaceと無名レコードは、型付きフィールドを持つデータクラスとして実装する。ASTは親参照と元位置を持つ通常のクラスとし、変数参照・式の型・呼出し先等の対応表は構文木と別に保持する。型推論は関数の引数・戻り値を共有し、収束後に診断とスロット配置を確定する。実装言語はCPythonだが、解析対象にCPythonの任意の動的機能を認める意味ではない。

`loadDeviceApi(path)`と`analyzePython(module, apiPath, options)`は、ブラウザーの`AbortSignal`やHTTP取得を持ち込まず、指定したAPIファイルを同期的に読む。検証済みの定義を渡す`resolvePython(module, api, options)`は元の役割を維持する。コード生成とFormal専用の宣言・所有権解析は今回の実装に含めない。

importは、別名付きの絶対import、from-import、利用者の`.py`と通常のパッケージ、専用の`.pyi`を対象とする。相対import・循環import・ワイルドカードimportは初期対象から外し、未対応として診断する。対象のソースは解析するだけで実行しない。

システム機能の宣言は[専用stubs](../python/uroaCompiler/stubs/)へ置く。現在は`sys.pyi`・`math.pyi`・`time.pyi`に使用可能な機能を列挙している。これらは自作PythonのModuleLoaderだけが読み、CPythonのモジュール探索へ登録しない。宣言の解決と型の検査までを行い、自作VMでのシステム呼出しの実行を実装済みとは扱わない。未宣言の機能は診断する。

Pythonのdocstringは[コーディング規約](coding-style.md#pythonの文書コメントと命名)に従う。目的を最初に通常の文章で記載し、引数と戻り値は`:param 名前:`・`:return:`で説明する。

### 3.2 配置と段階的な追加の方針

- 現在は字句解析・構文木・構文解析・通常の名前解決・型推論を実装した。以後は必要な機能から追加する。
- Formal、コード生成、Tensorは移行段階に合わせて追加する。先に空の階層や抽象基底クラスを作らない。
- ブラウザー・PC・Colabへの接続処理と、純粋な解析・生成処理を分ける。共通解析器にDOM、HTTP、プロセス起動を含めない。
- DB・証明系の配置はFormal側の開発時に決める。コンパイラのパッケージに業務処理を取り込まない。
- VMとProtocolの正本は引き続き`runtime/`に一組だけ置く。
- `web/diagram/rpc/`の定義と`web/diagram/python/device.pyi`を正本として維持する。Python移行のために同じAPI定義を手書きで複製しない。
- 生成物は生成器から更新し、手編集しない。RPC生成器やdevice API生成器自体の移植は、この計画の初期対象にしない。

### 3.3 CPythonからの利用

リポジトリーの`python/`をPythonパッケージの探索先に含め、次のAPIを使用する。`modulePath`は利用者のソースと同じフォルダーからモジュールを探す基準になる。追加のソースは`searchPaths`、追加の専用宣言は`stubPaths`で指定する。

```python
from pathlib import Path
from uroaCompiler.parser import parsePython
from uroaCompiler.semantic import PythonAnalysisOptions, analyzePython

sourcePath = Path("program.py")
module = parsePython(sourcePath.read_text(encoding="utf-8"))
analysis = analyzePython(
    module,
    Path("web/public/diagram/device/device-api.json"),
    PythonAnalysisOptions(target="cpu", modulePath=sourcePath),
)
```

`analysis.diagnostics`が空の場合だけ、対象範囲内の参照・型・配置が確定している。診断はimport先も含めて`sourcePath`と`charPos`を持つ。解析対象のプログラムやシステム機能は、この呼出しでは実行しない。

確認した範囲：既存の`colab-basic.py`・`servo-step.py`・`imu.py`・`numeric-kernel.py`・`dsp-imu.py`の構文・意味解析で診断なしを確認した。専用の`sys`・`math`・`time`の宣言読込みと型解析も確認した。Web・C++・ESP32・Colab配布のビルド、VMによる生成コードの実行、実機通信は確認していない。

## 4. Python処理の実行場所

「Pythonで実装すること」と「どのPython実行環境で動かすか」を分けて決める。

| 場所 | 初期方針・検討事項 |
|---|---|
| PC | CPythonから共通モジュールを直接呼び出す。ファイル入出力・C++/CUDAビルド・実行はCLI側が担当する |
| Colab | Colab側Pythonから同じ解析・生成処理を利用する構成を検討する。既存の出力コールバックと配布方法を基にし、HTTPサーバーや外部中継を追加しない |
| 通常ブラウザー | Pythonをブラウザー内で動かす方式、または明示した開発用サービスへ要求する方式を比較して選ぶ。ブラウザーへの切替前に決定する |
| 自作Python VM | コンパイラ自身の実行は後続候補。必要な文字列・コンテナ・再帰・例外・モジュール機能等を調べてから判断する |
| ESP32 | 初期移行ではコンパイル済みコードの受取り・実行を続ける。Pythonコンパイラを機器へ搭載することは求めない |

通常ブラウザーの方式は未決定である。配布サイズ、初回起動時間、編集時の応答、オフライン利用、外部依存と運用負担を実測・確認して選ぶ。現行Web版を、利用者への説明なくサーバー必須の構成へ切り替えない。

自作PythonにはCPythonの全機能があるとは扱わない。最初から自己実行を必須にして、コンパイラ移行より先にVMの大幅拡張を進めない。

共通C++ VMの開発時のWasmビルドは、既存の`platforms/browser/build.py`が担当する。ブラウザー内の`browser-kernel-worker.ts`は生成CをwccでWasm化する別の経路であり、汎用C++コンパイラーとしては扱わない。

## 5. PythonとTypeScriptの受渡し

以下は境界設計の要件であり、具体的なAPI名・フィールド形式は実装段階で必要な範囲から確定する。

| 方向 | 渡す情報 |
|---|---|
| TypeScript → Python | 元ソース、言語プロファイル、実行先、API定義等の必要な解析条件 |
| Python → TypeScript | 診断、バイトコード、生成ソース、カーネル登録情報、デバッグ情報、表示用データ |

- AST、親参照、型クラス、`Map`等の内部オブジェクトを、そのまま境界APIにしない。ブラウザーが使う結果をデータへ変換する。
- メタデータは単純なレコード・配列・文字列・数値を基本とし、バイト列は選んだ接続方式で扱える形式を使う。不要な文字列化や全体コピーを増やさない。
- 診断の範囲は、Python側の文字位置とエディターのUTF-16位置の違いを明示する。日本語、絵文字、改行、末尾位置を含めて対応を確認する。
- 診断を出すだけの解析と、実行可能な成果物を生成する処理を区別する。エラーがある解析結果を実行可能と扱わない。
- バイトコード、デバッグ情報、API対応、登録情報を同じコンパイル結果として扱う。別のソースやビルドの情報を組み合わせない。
- Remoteでは、ブラウザー側とESP32側のコード・公開署名・native配置を一組で生成する。通信形式や未対応の配送経路を移行だけで拡張しない。
- 非同期の解析結果は要求元のソースと対応させる。編集・取消後に古い診断やコードを採用しない。既存の取消・所有者を利用し、重複する状態管理を作らない。
- F9による行ブレークポイントの操作と、ソース変更時の全解除を維持する。

## 6. 段階的な実施計画

各段階は、対象機能のPython実装、呼出元の切替、不要になったTypeScript実装の除去を一つの単位とする。移行中の共存は必要な期間に限り、恒久的な二実装の自動切替や、失敗時の無条件フォールバックを作らない。

### 第0段階：最小の対象と境界を決める

1. Pythonパッケージの配置と最小の呼出し方を決める。
2. 既存教材・CLIとFormalの直近の使用例から、最初に移す構文と必要な出力を選ぶ。
3. 現行の対応構文、数値・文字列・スコープの意味と、未実装部分をソースから整理する。
4. 通常教材とFormalのプロファイルの境界を確認する。
5. 診断の位置表現と最小の結果データを決める。

**完了条件：** 最初の入力、期待する出力、対象外の構文、呼出元が明確であり、CPythonで開発を開始できる。通常ブラウザーの最終方式の決定は第4段階までに行う。

### 第1段階：字句解析・構文木・構文解析を移す

`lex.ts`、`syntax.ts`、`parser.ts`の対象範囲をPythonへ移す。インデント、論理改行、演算子の優先順位、f文字列、ソース位置、必要なソース表現生成を扱う。対象外の構文は明示的に診断する。

CPythonの構文解析機能を利用するか、自作解析器を移植するかは、独自構文と必要な位置情報を確認して決める。CPythonで受理できることを、自作言語でも実行可能であることと同一視しない。

**完了条件：** 選んだ既存ソースをCPython上で解析でき、構造と位置情報を確認できる。通常教材とFormalで異なる構文の扱いが明確である。

### 第2段階：意味解析とFormalの必要部分を移す

`semantic.ts`、`global-scope.ts`、`module-api.ts`の名前・型・引数・配置の解析を移す。機器APIの取得と定義の解釈を分ける。Formal解析は、現行計画で必要な宣言・型・所有状態から追加する。

DB・証明系は、この段階で利用できるPythonのAST・解析結果から開発を進める。初期のDB・LK証明検査器等のCPython試作を、この段階の完了まで待たせる必要はない。未完成の所有権解析を機械的に移すことも求めない。

**完了条件：** 対象ソースの名前・型・引数対応と必要な診断がPython側で得られる。型規則と通常教材／Formalの意味の違いが明記されている。

### 第3段階：バイトコードとデバッグ情報を移す

`bytecode.ts`と、`debug-info.ts`に関係する生成処理を移す。命令形式、文字列・関数表、変数配置、PC、停止位置、APIの対応を既存VMに合わせる。

**完了条件：** 選んだ既存プログラムのコードをPythonで生成でき、既存C++ VMでの実行結果とデバッグ情報の対応を確認する。形式を変えない部分はバイト単位で照合し、差がある場合は意味と原因を説明する。ブラウザー・ESP32で未確認の範囲は分けて記録する。

### 第4段階：Web・ColabからPythonの解析・生成へ接続する

第4節の実行方式を選び、`python-block.ts`、`browser-runtime.ts`、診断・デバッガーの接続を切り替える。Colabの呼出しと配布は、既存のコールバック・単一HTML・ノートブック生成へ必要なPythonソースを組み込む。

**完了条件：** 対象機能について、編集→解析→診断または生成→実行→停止の一連の操作を確認する。入力応答、F9、編集後の失効、取消、古い結果の扱いを確認する。通常WebとColab、通信・実機で確認した範囲を別々に記録する。

### 第5段階：数値カーネルとRemoteコンパイルを移す

`kernel.ts`、`kernel-ir.ts`、`kernel-c.ts`、`remote.ts`を移し、専用成果物をTypeScript側の既存の実行接続へ渡す。カーネルCのWasm化は引き続きブラウザー側で行えるようにする。

**完了条件：** カーネルの検査・C生成・登録情報がPythonで完結し、対象環境の実行へ接続できる。Remoteは両側の公開定義とコードが対応し、現行の対応範囲で準備・開始・停止を確認する。未対応のFuture・配列・配送経路等は別課題として残す。

### 第6段階：Tensor・C++/CUDA生成・PC用CLIを移す

`python/tensor/`の解析・IR・自動微分・簡約・ソース生成・導出レポートを移す。`web/scripts/dl-cli.ts`、`dl-vm.ts`、`dl-cpp.ts`、`dl-cuda.ts`、`mnist*.ts`の呼出元も対象とし、生成処理とホストのビルド・実行処理を切り分ける。

**完了条件：** 選んだ既存例の解析・微分・簡約・CPUコード生成・レポート生成をPythonから利用できる。CUDA生成とGPU実行の確認は区別し、対応する学習・推論の経路について確認結果を記録する。現在未実装の生成経路まで完了済みとは扱わない。

### 第7段階：旧実装と資料を整理する

切替済み機能の不要なTypeScript実装・export・型依存・ビルド設定を除去する。静的importだけでなく、動的import、Worker、公開資産、Colab配布、CLIからの参照も確認する。

**完了条件：** 各移行機能の正本がPythonへ一本化され、TypeScript側は必要な接続・表示処理だけを持つ。配置・ビルド・利用例の文書が実際の構成と一致する。未移行機能は一覧で残し、既存機能を黙って削除しない。

## 7. 確認の方針

実装時には各段階に必要な範囲だけを確認する。新規の模擬テストは、要求されるまで追加・実行しない。既存教材・既存の実行経路を使う確認について、入力と期待する性質を記録する。

| 確認範囲 | 主な内容 |
|---|---|
| 静的確認 | 対象機能、呼出元、ソース位置、数値モデル、生成形式、文書コメントの対応 |
| CPython上の確認 | 対象ソースの解析・診断・成果物生成。依存機能と未対応範囲 |
| C++ VMでの実行 | Python生成コードの読み込みと実際の計算・出力。ビルド成功だけでは代用しない |
| Web変更時 | `cd web`で`npm.cmd run verify`。型・公開ビルド・静的成果物の確認 |
| CLI変更時 | 関係するCLIの型・ビルド・対象の解析生成経路。利用例と案内の更新 |
| Colab変更時 | `cd web`で`npm.cmd run verify:colab`。Linuxホスト確認とColab実画面は別に記録 |
| ESP32変更時 | 専用AGENTS.mdとplatformio.iniを読み、現在のdefault_envsだけを`pio run -j 1`でビルド。転送・実機動作は別に記録 |
| CUDA変更時 | ソース生成、コンパイル、GPU上の結果をそれぞれ区別 |

変更するC++・TypeScriptの全関数・メソッドは、署名と直前の`@brief`・`@param`・`@return`を照合する。Pythonはdocstringの先頭の目的説明と`:param 名前:`・`:return:`を署名と照合する。型チェック・ビルドをコメント確認の代わりにしない。

文書だけの更新では、参照先と記載の整合性を静的確認する。コミット・push・公開・ファームウェア書込みは、明示された場合に限る。

## 8. 最初に着手する範囲と未決事項

最初の実装対象は、第0〜1段階の最小範囲とする。既存の小さいPythonソースを入力として、CPythonから字句・構文解析を呼び出せる状態を作る。その後、同じ構文木を使う意味解析と、DB・証明系が直近に必要とする処理を追加する。

| 未決事項 | 決める時期 |
|---|---|
| Pythonパッケージの正式配置・最小呼出し方 | 第0段階 |
| 最初に移す構文と、CPythonの構文解析機能を利用する範囲 | 第0〜1段階 |
| 診断のソース位置と結果データの具体形式 | 第0段階で最小形を決め、各段階で必要分を追加 |
| Formalの直近の解析要求と、既存の未完成処理の扱い | 第2段階。Formal側の使用例と並行 |
| 通常ブラウザーでPythonを動かす方式 | 第4段階の切替前 |
| Colab配布へ含めるPythonソースと呼出し方 | 第4段階 |
| 自作VMでコンパイラ自身を動かす必要性と時期 | 初期移行後、必要性と機能不足を調べて判断 |
| 計算・制御ブロック、AIクライアントの追加移行 | Pythonとして共用・機器実行・証明する必要が生じた時点 |

DB・自動証明システムの試作はFormal開発計画に従って進める。コンパイラの全面移行や自己実行の達成を、それらの開発開始条件にしない。
