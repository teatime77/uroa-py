# ディープラーニングのコマンドライン入口

Pythonの層定義と[実行データ](fc/case.json)をCLIへ渡す。初期例は[全結合層](fc/fully-connected.py)1個、2件のバッチ、二乗誤差で、重み更新・学習ループ・Python VMは含めない。

現在、数式処理は未実装である。`generate`・`run`はPythonソースの読込み後に`parseLayerSource`の未実装エラーを標準エラーへ出し、終了コード1で止まる。生成ソースや計算結果の仮データは作らない。サンプルの`sigmoid`は、将来の解析器が扱う組込み関数であり、CPythonでこの層を実行する入口ではない。

## 使い方

CLIはNode.js 22.12以上を使う。C++実行まで進める段階ではg++が必要。最初はWSL内でNode.jsとg++を使い、PowerShellからは`wsl`で入って同じ操作をする。

```bash
cd /mnt/d/usr/prj/uroa-py

# 導入済みのweb依存を使ってCLIを作る。CLI・共通コード変更後に再実行する。
npm --prefix web run build:dl-cli

# ヘルプ
node web/tmp/dl-cli.mjs --help

# C++と数式の生成
node web/tmp/dl-cli.mjs generate samples/deep-learning/fc/case.json

# 生成・C++ビルド・実行
node web/tmp/dl-cli.mjs run samples/deep-learning/fc/case.json
```

`--out directory`で出力先、`--cxx executable`でg++互換コンパイラーの実行ファイルを指定できる。既定の出力先は`web/tmp/dl/fc`で、Git除外。`case.json`内のPythonファイルはJSONからの相対パス、CLIの引数に指定するパスは現在のディレクトリーから解決する。

数式処理の実装後は、`generate`が`model.h`・`model.cpp`・データを設定する`main.cpp`と、順伝播・簡約前後の逆伝播の`.tex`を保存する。`run`は同じ生成後にC++17・`-O0 -g`でビルドし、順伝播→損失→逆伝播を実行して`result.json`へ出力・損失・勾配を保存する。配列は`shape`と行優先の平坦な`values`で表す。

処理の進行・コンパイラーの出力・エラーは標準エラー、計算結果は標準出力へ出す。成功時0、失敗時1で終了する。毎回前回の結果を除去し、生成・ビルド失敗時は古い実行ファイルを動かさない。

## 実装の場所と現在の範囲

- [dl-cli.ts](../../web/scripts/dl-cli.ts)：ファイル読込み、各段階の呼出し、保存、コンパイラーとプログラムの起動。
- [dl-case.ts](../../web/scripts/dl-case.ts)：JSONの型・配列形状・float32値の確認。
- [dl-cpp.ts](../../web/scripts/dl-cpp.ts)：実データを設定し、生成済みカーネルを呼び出すmain.cppの作成。
- [tensor-compiler.ts](../../web/diagram/ts/python/tensor-compiler.ts)：数式処理の未実装本体と、各段階を結ぶ呼出し順。
- [tensor.cpp](../../runtime/tensor/src/tensor.cpp)：CPU配列の確保。

この追加作業ではCLIのバンドル、C++ビルド、CLI・カーネル実行、模擬テストは行っていない。コマンドやエラー例はソースの構成に基づく説明であり、実行確認済みの結果ではない。
