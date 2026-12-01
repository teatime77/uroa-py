# UroaRPC

uroaの`diagram/ts/rpc`と対称な共通基盤を実装する。要求の進行・受付と結果の区別・分割・期限・取消を機能サービスから分離する。

| 役割 | ソース |
|---|---|
| 要求・完了・購読・取消 | [uroa_rpc.h](include/uroa_rpc.h)・[uroa_rpc.cpp](src/uroa_rpc.cpp) |
| ESP32発のRemote要求と引数配送 | [rpc_remote.cpp](src/rpc_remote.cpp) |
| 完成本体の共通受信と機能への所有移譲 | [rpc_transfers.cpp](src/rpc_transfers.cpp) |
| uint8列送受信 | [byte_sender.h](include/byte_sender.h)・[byte_receiver.h](include/byte_receiver.h)と対応するcpp |
| 共通期限 | [rpc_deadline.h](include/rpc_deadline.h)と対応するcpp |
| 公開型・機能の接続 | [rpc_types.h](include/rpc_types.h)・[RpcBindings](include/uroa_rpc.h) |

配置・操作番号・ACKの条件はprotocolの生成コードへ委譲する。機器・VM・UIの処理は[services](../services/README.md)へ置く。通信タスクは`enqueue`だけを呼び、制御ループが`tick`し、`takeResult`で完了を一度取り出す。使い方・所有権・制約は各ヘッダーの仕様コメントを参照する。

結果待ちと転送無進捗を共通管理する。追加CRC・自動再送・動的指紋は持たない。Worker受付ACKはメソッド完了ではない。VMのFuture構文・値への反映は後続段階であり、基盤の結果配送の実装と区別する。

ビルド・未確認範囲は[記録](../../docs/build-and-test.md)を参照する。実BLE／Wi-Fi・実機動作の確認は別に行う。
