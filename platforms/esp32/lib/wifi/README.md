# UroaWiFi

Wi-Fi参加、NVS、mDNS、教材キーによる認証、HTTP／WebSocketとカメラ配信入口を管理するdriver。機器・VM・RPC本体の意味は解釈しない。

経路とJSONはtransport.protoから生成し、生の窓口対応はprotocolのchannel表を使う。認証後の入力は`receiveFrame`から共通transportへ渡す。`publishChannel`は宛先世代を照合し、Read値またはイベントを保持する。最新センサー値と応答イベントの扱いをパケット長で推測しない。

設定JSONの実行は`configure`、ネットワーク制御権は`connected`・`generation`、解除は`stopControl`を使う。制御ループの`tick`がBLEとの切替を調停する。資格情報の保存・消去、認証、HTTPの制約は[uroa_wifi.h](include/uroa_wifi.h)・[cpp](src/uroa_wifi.cpp)と[Wi-Fiガイド](../../../../web/docs/diagram/esp32-ble-lab-wifi.md)を参照する。

制御要求・Remoteの結果とデータの経路は同じ認証を使う。カメラ画像は別経路のまま維持する。ビルドは実通信・実機確認と区別する。
