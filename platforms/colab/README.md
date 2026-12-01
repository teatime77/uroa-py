# Colab

diagramの単一HTMLと、共有C++ Python VMを起動するノートブックを生成します。HTTPサーバー・外部中継・Colab側のGitやNode.jsは使いません。通常のWeb版のブラウザーVM・ESP32実行は維持しています。

## 生成と実行

リポジトリーのルートから、次を実行します。Node.jsと、導入済みのWeb依存を使います。

```powershell
cd web
npm.cmd run verify:colab
```

生成先は [dist](dist/) です（Git除外）。

| ファイル | 内容 |
|---|---|
| [uroa-py.ipynb](dist/uroa-py.ipynb) | 単一HTMLと同じビルドの共有VMソースを内包したColab用ノートブック |
| [diagram-colab.html](dist/diagram-colab.html) | JS・CSS・画像・翻訳・API定義・教材を埋め込んだ画面 |
| [uroa-py-colab.zip](dist/uroa-py-colab.zip) | ノートブックに内包したものと同一のHTML・C++/Pythonソース |

1. Colabの「ファイル → ノートブックをアップロード」で`uroa-py.ipynb`を開きます。
2. CPUランタイムで3個のコードセルを上から実行します。展開 → C++17のビルド → コールバック登録・画面表示の順です。C++コンパイラーは`g++`を使います。
3. 画面下に`diagram ready — Colab`と表示されたら、Pythonツールを画面へドラッグします。
4. Pythonブロックを最大化し、Open → `colab-basic.py` → Startで最初の例を実行します。実行先はColabです。
5. Stopで実行を止めます。画面表示セルを再実行すると、旧VM・イベント・図の資源を解放して作り直します。再接続した場合はセルを先頭から実行します。

HTML単体を通常のブラウザーで開くと画面・編集・教材の読込みを確認できますが、Python実行にはノートブックが登録するColabコールバックが必要です。

## 対応範囲

- ブロック編集、JSON保存・PCからのドロップ、埋込み教材のOpen、Python編集・解析・version 7生成に対応します。
- Pythonの演算・型・配列・メモリー上限は[共有VM](../../runtime/vm/README.md)と同じです。ホストが接続するnative APIは`print`です。機器の仮データは返しません。
- 初期Colabホストは数値カーネル、ESP32とのRemote RPC、ステップデバッグ、機器APIを提供しません。通常Web版の機能は削除していません。
- 1ノートブックで同時に1個のVMを実行します。実行ごとに新しいプロセスを使い、30秒またはUTF-8標準出力256KiBで停止します。終了時の数値配列の表示は先頭200要素までです。
- グラフは既存のPlotlyを保持しています。Canvasへの置換はしていません。音声・カメラ・機器接続・外部AIなどはブラウザーの能力や外部サービスに依存し、Colabでの動作は確認していません。

## 配置と確認

[src/main.cpp](src/main.cpp)が共有VMのファイル入力・print・結果出力、[runner.py](runner.py)がプロセスの所有・出力回収・停止を担当します。[build.py](build.py)はruntimeの正本を直接ビルドします。C++ VM本体のコピーを手書きで管理せず、配布時だけ同じソースをノートブックへ内包します。

[build-colab.mjs](../../web/scripts/build-colab.mjs)が単一HTML・ソースZIP・ノートブックを作り、[check-colab.mjs](../../web/scripts/check-colab.mjs)がJS構文、外部資産参照、UTF-8、HTMLとZIPと正本ソースの一致を静的確認します。

2026-12-01の確認：通常Web版の型チェック・公開ビルド・静的確認、Linux（WSL、g++ 13.3.0）での共有VMビルド、既存解析器が生成した実バイトコードの実行を確認しました。日本語print、配列、ゼロ除算、手動停止、出力上限、30秒の時間制限を確認しています。ESP32も現在のdefault_envsでビルド成功です。

小さいprobeは利用者のColab実環境で動作確認済みです。diagram全体のColab実画面はブラウザー接続が利用できず未確認で、Linuxでの確認や静的確認とは区別します。新規の模擬テスト、コミット、push、公開、ファームウェア書込みは行っていません。

[残る作業](implementation-plan.md)にColab実環境での確認と後続機能をまとめています。

## diagramを変更する前の表示確認

[probe.ipynb](probe.ipynb)をColabの「ファイル → ノートブックをアップロード」で開き、コードセルを上から実行します。HTMLはノートブックに含まれているので、リポジトリーの公開やHTTPサーバー、追加パッケージは不要です。

- 「JavaScript：実行済み」「埋込み画像：読込み完了」「JSON・Canvas：5点を描画」と、アイコン・折れ線が表示されることを確認します。
- 再描画ボタンで回数が増えることを確認します。
- Pythonへの送信ボタンで、初期データは`count: 5`、`sum: 15`の応答が返ることを確認します。セルを再実行した後も同じ操作を確認します。
- [probe-sample.json](probe-sample.json)をPCのファイルとして選択・ドロップし、グラフの変更とPython応答`count: 5`、`sum: 18`を確認します。これはColabの`/content`のファイル選択ではありません。
- 不正JSONを選ぶとエラーが出て直前のグラフが保持されることを確認します。

[probe.html](probe.html)が確認用HTMLの正本です。ノートブックの最初のコードセルは、その内容を`/content/uroa-py-probe.html`へ書くコピーです。HTMLを変更する場合はセル内のコピーも更新します。次のセルがPythonコールバックを登録し、`display(HTML(filename=...))`で表示します。通常のブラウザーでHTMLを直接開くこともできますが、Python通信はColabの実行中の出力でのみ確認できます。

このprobeにはdiagram本体・C++ VM・Worker・Wasm・通信機器を含めません。初期JSONは実行JS内へ埋め込む方法に修正し、利用者からColabで正しく動作したとの報告を受けています。diagram全体の確認結果とは区別します。
