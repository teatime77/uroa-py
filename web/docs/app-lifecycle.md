# diagramの起動・停止・破棄

専用入口は [main.ts](../diagram/ts/main.ts)、初期化中の取消・停止・逆順の後片付けは [lifecycle.ts](../shared/lifecycle.ts) を参照する。旧5アプリ共通入口は削除した。

diagram、game、WebGPU、movieを順に初期化し、全初期化が成功してから `diagram ready` を通知する。StopはUIを保持し、再生を停止する。dispose後の同じdocumentの再初期化は行わず、ページを再読み込みする。診断用の `window.uroaApp` は維持する。

ブロックの実行・停止・取消は [runtime.ts](../diagram/ts/runtime.ts)、画面切替は [diagram_util.ts](../diagram/ts/diagram_util.ts)、各機能の資源所有は各ソースコメントを参照する。

今回の確認は型・ビルド・静的検査まで。実ブラウザーでのStart/Stop、画面切替、終了処理は未確認。
