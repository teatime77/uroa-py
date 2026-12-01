# UroaTransport

ブラウザーの`diagram/ts/transport`と同じ公開APIで、接続世代と一件のI/Oを扱う。実装と呼出し契約は[uroa_transport.h](include/uroa_transport.h)・[uroa_transport.cpp](src/uroa_transport.cpp)を参照する。

`begin`でBLE／Wi-Fi driverと通知先を束縛し、`send`の入力を`sent`通知まで借用する。受信はRpcの所有待ち列へ渡す。要求の照合・結果期限・分割領域はRpcだけが持つ。

窓口のUUID・経路・属性・上限はprotocolから生成する。機器選択、GATT、ペアリング、Wi-Fi参加、認証、HTTPサーバーは各driverが所有する。サーバーのRead公開とブラウザーのRead取得の差はこの層の内部で扱う。
