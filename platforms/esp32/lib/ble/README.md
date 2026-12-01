# UroaBLE

生成したchannel表でGATTを公開するdriver。UUID・属性・上限と初期Read値を[protocol](../../../../runtime/protocol/README.md)から取得する。機器・VM・設定JSONの意味は解釈しない。

[BleTransport](include/uroa_ble.h)へ表示名・サービスUUID・ペアリングコード・希望MTUを渡す。`receiveFrame`を共通transportへ束縛し、`publishChannel`で宛先の接続世代を指定する。Read値のコピーはロックで保護し、`setValue`はReadコールバックで行う。

`connected`・`generation`・`mtu`は参照用atomic。更新はdriverが行う。再接続時は旧返信を初期値へ戻す。Notifyは内容付きAPIを使い、通知成功を相手の処理完了とは扱わない。認証済み設定窓口は暗号化・MITMを要求する。

API・所有権・起動停止・ペアリングの詳細は[ソースコメント](src/uroa_ble.cpp)、ビルドと未確認範囲は[記録](../../docs/build-and-test.md)を参照する。
