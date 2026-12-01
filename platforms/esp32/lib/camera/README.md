# UroaCamera

XIAO ESP32S3 Senseのカメラ初期化とJPEG取得を[camera.h](include/camera.h)・[camera.cpp](src/camera.cpp)へ置く。HTTPの認証と配信入口はWi-Fi driverが担当し、servicesがコールバックを束縛する。画像は共通Rpcの転送対象に含めない。

XIAO固有部分は対応するビルド条件でのみ有効になる。既定環境のビルドを、XIAOカメラの実機確認とは扱わない。
