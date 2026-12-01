# UroaServices

機器・VMと共通Rpcを組み合わせる機能層。アプリは基板設定を[DiagramConfig](include/diagram_services.h)へ渡し、`beginDiagramServices`と`tickDiagramServices`を呼ぶ。基板共有資源を使うため一組だけ保持する。

| ソース | 担当 |
|---|---|
| [diagram_services.h](include/diagram_services.h)・[cpp](src/diagram_services.cpp) | 機器登録・サーボ・共有センサー・安全停止・VM開始と、生成した配送への接続 |
| [program_service.h](include/program_service.h)・[cpp](src/program_service.cpp) | 完成バンドルの命令・PC検証と所有。VMにはバンドル内のimageを貸す |
| [debug_service.h](include/debug_service.h)・[cpp](src/debug_service.cpp) | 命令停止点・VM状態・不変Snapshotと選択 |
| [browser_service.h](include/browser_service.h)・[cpp](src/browser_service.cpp) | Browser公開表の意味検証とVM native APIへの接続 |
| [device_native.h](include/device_native.h)・[cpp](src/device_native.cpp) | Pythonの機器・表示・時刻・待機の機能本体 |
| [control_context.h](include/control_context.h) | 生成した指令へ渡す停止優先コンテキスト |
| control_rpc.generated.h／cpp | .protoから生成した通常指令とデバッグの振分け |

転送フレーム・待ち列・応答待ちを各機器へ作らない。完成した本体を受け取って意味を検証・適用する。機能ごとの振分け用クラスを増やす代わりに、構成用の小さい関数で共通基盤を束縛する。詳細は各ソースのコメントを参照する。

現行VMからBrowserへ渡す通知はNone戻り値・0〜1個のint引数。Future構文・VM値への反映は後続段階。共通Rpcのスカラー・配列codecと結果配送の範囲とは区別する。
