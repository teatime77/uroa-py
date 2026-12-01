# Colab対応の進捗と残る作業

2026-12-01。初期計画から、ノートブックの出力欄に単一HTMLを表示する方式へ変更した。操作・生成手順は[README](README.md)、実装契約は各ソースコメントを参照する。

## 現在の構成

```text
Colabの出力欄：単一HTMLのdiagram
  ブロック・Python編集 → 既存TypeScriptによる解析・version 7生成
              ↕ ColabのPythonコールバック
  runner.py：子プロセスの開始・出力回収・状態取得・停止
              ↕
  Colab用C++ホスト → runtime/vmの共有VM
```

HTTPサーバーや外部中継は起動しない。解析・生成はブラウザーに残すため、初期計画のNode.js用コンパイラーCLIは不要になった。Colabは通常のCPythonで教材ソースを実行するのではなく、生成したバイトコードを共有C++ VMへ渡す。

## 実装済み

| 内容 | 正本 |
|---|---|
| 単一HTML・ソースZIP・ノートブックの生成 | [build-colab.mjs](../../web/scripts/build-colab.mjs) |
| 翻訳・API定義・教材・画像の埋込み読込み | [assets.ts](../../web/shared/assets.ts) |
| 再表示時の解放と起動・初期化失敗の表示 | [colab-main.ts](../../web/diagram/ts/colab-main.ts) |
| PythonBlockのColab実行と結果表示 | [colab-runtime.ts](../../web/diagram/ts/python/colab-runtime.ts) |
| Linux用の共有VMホスト・print・大域値のコピー | [main.cpp](src/main.cpp) |
| 子プロセスの所有と出力・実時間・停止の管理 | [runner.py](runner.py) |
| ESP32とColabのversion 7構造検証の共有 | [bytecode_validation.h](../../runtime/vm/include/bytecode_validation.h) |
| 配布物と正本の静的照合 | [check-colab.mjs](../../web/scripts/check-colab.mjs) |

VM本体とAPI定義を別実装へ分岐していない。通常Web版のブラウザーVM、数値カーネル、ESP32転送・RPCは維持する。Colabの実行先はprintと共有VMのversion 7に限定し、未対応の操作は明示して拒否する。

## 確認済みと未確認

- 小さいHTMLの出力、埋込み画像、JSON、Canvas、Colabの実際のPythonコールバックは、利用者の実環境で確認済み。
- Linux上のC++ビルドと、既存のTypeScript解析器から生成したコードの実行は確認済み。日本語print、配列、実行エラー、手動停止、出力上限、30秒の時間制限を確認した。
- 通常Web版の型チェック・公開ビルド・静的確認、ESP32の現在のdefault_envsのビルドは確認済み。
- diagram全体のColab実画面は未確認。静的確認やLinuxでの実行を、Colabでの操作確認とは扱わない。

## 次に確認すること

1. 新しいColab CPUランタイムでノートブックを先頭から実行し、C++ビルドと`diagram ready — Colab`の表示を確認する。
2. ツールの配置・移動・接続、Pythonの編集と最大化、アイコン、教材一覧・JSON・PythonファイルのOpenを確認する。
3. `colab-basic.py`を実行し、日本語出力と大域値を確認する。構文・意味解析エラーでは実行されないことも確認する。
4. 無限ループをStopで停止し、正常なプログラムを再実行する。長時間・大量出力の停止も画面で確認する。
5. JSONの保存・PCからの読込み、出力セルの再実行、ランタイムの再接続を確認する。旧VMやイベントを再利用しないことを確かめる。
6. Plotlyによる既存グラフを確認する。Canvasへの置換は別の実装作業として扱う。

## 後続の実装候補

- 数値カーネル：既存の解析・C生成を利用し、Linux用のコンパイル・登録・呼出しを追加する。version 8と`__EMSCRIPTEN__`に結び付いた部分を必要に応じて分離する。
- 数値配列の受渡しとグラフ：現在の終了時表示用コピーから、必要なdtype・shape・容量・更新周期を決めて拡張する。object配列や循環参照の汎用転送を同時に追加しない。
- デバッグ：ソース位置とPC、停止値、再開・ステップ、ソース変更・停止時の破棄を決める。プロセスごとの単発実行とは別段階とする。
- 配布容量：既存PlotlyとPNGを維持している。必要ならCanvas描画への置換や画像の縮小を別途行う。
- 音声・カメラ・機器・AI連携：Colabの出力iframeと外部サービスで実際に使う機能だけを個別に確認する。

GPU・TPUや外部Web編集器からの遠隔実行は初期対応へ含めない。利用するColabプランの規約・制限は、[公式FAQ](https://research.google.com/colaboratory/faq.html)と[追加利用規約](https://research.google.com/colaboratory/tos_v6.html)を確認する。出力機能の存在と個別用途の許可は別の判断として扱う。
