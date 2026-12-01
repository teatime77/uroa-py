# ビルドと検証

## uroa-pyでのビルド入口

uroa-py内の `platforms/esp32/app/diagram-control` で現在のplatformio.iniを確認し、`pio run -j 1` を実行する。共通VM・Protocolはruntimeから参照する。bin/build.ps1はuploadも行うため、ビルドだけの検証には使わない。

今回のコピーと確認結果は[配置・生成先](../../../docs/project-layout.md)を参照する。以下はコピー元の過去の検証履歴であり、現在の実機の確認結果ではない。

2026-12-01、移動後の既定環境supermini_esp32s3を-j 1でビルド成功（648.26秒）。RAM 67,512 / 327,680 byte、Flash 1,112,481 / 1,310,720 byte。Upload・実機確認・新規模擬テストは行っていない。

2026-12-01: uroa-py内へ配置を統合した。現在の配置・生成・ビルド手順は[全体案内](../../../docs/project-layout.md)を参照する。以下の過去の検証履歴は、その時点の結果である。

## BLE接続失敗・起動時無出力の診断（2026-11-30）

ブラウザーのGATT接続失敗と、RESET後もCOM6のシリアルモニターに出力がない症状を調査した。ユーザーがモニターを終了した後、実機のROMへ接続して読み取り診断を行った。ESP32-S3 revision v0.2、内蔵Flash 4MB・PSRAM 2MB、USB Serial/JTAGを確認した。設定上のPSRAM使用は変更していない。

読み取り時点のアプリ領域1,110,048バイトは、当時のfirmware.binと全バイトが一致した。パーティション表もビルド成果物と一致した。アプリ・表の書き込み不足は確認されなかったが、これをアプリの実行成功とは扱わない。通常リセット後・watchdogリセット後とも、こちらのシリアル受信でも起動出力を取得できなかった。coredump領域の先頭512バイトは消去状態だった。過去の切断ログに理由番号がなく、BLE失敗の原因はまだ特定できていない。

診断のため[main.cpp](../app/diagram-control/src/main.cpp)へリセット理由とサービス開始・完了のログを追加し、USB出力の開始待ちを1秒にした。[diagram_services.cpp](../lib/services/src/diagram_services.cpp)には機器生成・I2C・Wi-Fi・BLEの初期化到達ログを追加した。機能・通信・認証を変更する修正ではない。読み取った実機アプリはuroaの無視対象tmpに保存し、フラッシュ全消去やNVSの変更は行っていない。

起動ログ追加版は、現在のdefault_envs = supermini_esp32s3を-j 1でビルド成功した（632.74秒）。前節と同じ一時GCCメモリー回収設定を使用した。RAM 67,512 / 327,680バイト、Flash 1,110,125 / 1,310,720バイト、firmware.binは1,110,496バイト。ログはuroaのtmp/rpc-boot-diagnostic-build.log。両リポジトリーのgit diff --checkも成功した。

ユーザーの承認後、COM6のapp0（0x10000）だけへ起動ログ追加版を書き込み、esptoolの検証が成功した。起動直後の直接受信で、リセット理由、機器生成、I2C=OK、Wi-Fi開始、BLE広告開始、diagram-control readyまで確認した。起動ログはuroaのtmp/rpc-device-boot.log、書き込みログはtmp/rpc-boot-diagnostic-upload.log。以前の無出力の原因はまだ切り分けられておらず、ログ取得の回復をBLE接続障害の解消とは扱わない。BLE接続の確認を継続する。

その後、シリアル直接受信中のブラウザー再試行でもGATT接続失敗が再現し、ESP32側に接続・切断ログはなかった。WindowsのBluetoothLEDevice APIでも、同じ基板への未キャッシュGATTサービス取得はUnreachable、ConnectionStatusはDisconnected、アクセス許可はAllowedだった。ESP32の起動とアプリ一致は確認済みだが、ブラウザー外でも接続失敗が再現しており、無線接続・Windowsスタック・ESP32のBLE層の原因は未確定。TP-Link BluetoothアダプターのPnP再起動はAccess is deniedとなり実行できず、ユーザーへBluetoothのオフ・オンによる再試行とブラウザーのdevice-logを依頼した。Windowsの登録機器・認証情報は削除していない。テスト・模擬テストは実行していない。

2026-12-01追記：その後のINFO応答待ちの問題は、uroa側の[Read占有の修正](../../../web/docs/build-and-test.md)へつながった。修正後、ユーザーから簡単な実機テストが動作したとの報告を受けた。個別の試験内容・対象機能は未記録。

## Protocol・transport・Rpcと既存機能の移行（2026-11-30）

対称な共通基盤を実装し、機器・プログラム・デバッグ・Browser通知・Wi-Fi設定を接続した。app/srcはmain.cppとdevice_name.cppだけとし、機能層をlib/services、共有VMをlib/vm、カメラをlib/cameraへ移した。現行構成は[architecture](architecture.md)、詳細な仕様・行数と後続の言語・VM拡張はuroaの[完成形仕様](../../../web/docs/diagram/python/rpc-specification.md)・[計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)を参照する。

最終変更を含む現在のdefault_envs = supermini_esp32s3だけを、app/diagram-controlを作業ディレクトリーとしてビルドした。別環境の指定とUploadは行っていない。

```powershell
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run -j 1
```

上記ビルドでは、ホストのメモリー不足を回避するため、一時補助スクリプトでGCCのCCFLAGSへ`--param=ggc-min-expand=5`と`--param=ggc-min-heapsize=32768`を追加した。PLATFORMIO_EXTRA_SCRIPTSに既存の短縮スクリプトと一時スクリプトを改行で指定し、実行後は環境変数を復元した。最適化・ボード・アプリ定義は維持した。通常設定では-j 2と-j 1の両方でcc1plusのメモリー確保失敗が起きたが、この設定で依存ライブラリーを含む最終ビルドが成功した（578.72秒）。RAM 67,512 / 327,680バイト、Flash 1,109,685 / 1,310,720バイト。ログはuroaの作業用tmp/rpc-firmware-final.log。

WindowsのGCC引数長制限には[short-sdk-paths.py](../bin/short-sdk-paths.py)を追加した。実際に選ばれたSDKへプロジェクト内.pioから短いジャンクションを作り、SDKの内容を変更せずinclude引数を短縮する。

共有VMのWasmも、移動後のソースを参照するbrowser/build.pyで再ビルドに成功した。取得済みEmscripten 4.0.23を使い、EMSDK_PYTHONとEM_CONFIGを既存SDKへ指定した。uroa/public/diagram/runtime/v1のJS・Wasm・assets.jsonに差分はない。

uroaの生成器による33メソッド・20生成物の照合、両リポジトリーのgit diff --check、保存専用lib/protocol-legacyに差分がないことを確認した。Web側の型・公開ビルド・成果物の静的確認も成功した（Vite 25.07秒、92 WebGPU資産）。詳細は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。

テスト・模擬テストの作成／実行、ブラウザー操作、実BLE／Wi-Fi、Upload・実機確認は行っていない。他のボード環境とXIAO専用カメラ本体も未確認。共通Rpcの結果配送と、後続のPython Future構文・VM値への反映を区別する。以下の過去記録のパス・未実装表記は記録時点の状態である。

## RPC共通基盤：生成したデバッグ振分けの接続（2026-11-29）

uroaの[計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の最小共通基盤を先行する代表経路として、デバッグを接続した。[wire.proto](../../../web/diagram/rpc/wire.proto)のservice/rpcから、固定要求の長さ・版の検査、復号と機能への振分けを教材側[control_rpc.generated.h/.cpp](../lib/services/include/control_rpc.generated.h)へ生成した。BytecodeDebugger（当時の配置: `../app/diagram-control/include/bytecode_debugger.h`）には要求番号・コード世代の受付と、Snapshot選択・PC検証／適用・VM再開の型付きハンドラーを残す。新しい仮想関数・永続状態・受信領域は追加していない。宣言は.h、実装は.cppとし、Protocolから教材クラスへ依存させない。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run -j 2
```

実行直前に現在の`default_envs = supermini_esp32s3`を確認し、別環境を指定せずビルド成功（46.06秒）。RAM 59,780 / 327,680バイト、Flash 1,088,949 / 1,310,720バイト。前回からRAMは同じ、Flashは368バイト増加。最初の呼出しはリポジトリー直下を作業ディレクトリーに指定してしまい、プロジェクト未検出で実行できなかった。上記の正しいアプリディレクトリーで確認した。他環境・XIAO専用カメラ本体は未確認。

13生成物を照合し、C++の25固定配置と既存TS継続22配置、追加TS全要求2配置の既存C++との対応を静的に確認した。通信の版・バイト配置は維持する。共通VMの実装・ブラウザVMへ含む生成C++の実行コードは変わらず、Wasmの再ビルドは行っていない。テストの作成・実行、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は未実施。Webは当時型ビルドまで成功し、公開ビルドはメモリー不足で未完だった。その後の再実行で型・公開ビルド・成果物の静的確認が成功した（Vite 23.47秒）。Webの再確認時はESP32を再ビルドしていない。詳細は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。

## 通信簡略化4-B：Snapshot上限の生成接続と共通受信（2026-11-29）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の4-Bを継続した。[wire.proto](../../../web/diagram/rpc/wire.proto)からSnapshotの全体・チャンク上限を生成し、デバッガー（当時の配置: `../app/diagram-control/src/bytecode_debugger.cpp`）の選択Data長と[共通VM](../../../runtime/vm/src/bytecode_vm.cpp)のSnapshot長計算へ接続した。ブラウザの位置・長さと再開時の停止IDの照合も生成宣言へ集約し、ACK後のData読取り・最終領域へのコピーを共通化した。停止ID・世代・Data先行公開と返信の順序、値の作成・解釈は所有者が維持する。バイト配置・通信の版は変更していない。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run -j 2
```

実行直前に現在の`default_envs = supermini_esp32s3`を確認し、別環境を指定せずビルド成功（56.58秒）。既存PlatformIOキャッシュ・ロックを利用した。RAM 59,780 / 327,680バイト、Flash 1,088,581 / 1,310,720バイト。前回からRAMは同じ、Flashは4バイト増加。他環境・XIAO専用カメラ本体は未確認。

取得済みEmscripten 4.0.23と固定tcc資産で共通VM・生成C++も再ビルドし、成功した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

配布JS／Wasm／assets.jsonに差分はなかった。13生成物を照合し、既存TS 23配置・C++ 25固定配置の全長・位置の静的一致を確認した。Webのverify・行数は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。テストの作成・実行、バイト列の実行比較、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。4-Bの操作別要求の生成接続・振分け等、Future等は後続作業。

## 通信簡略化4-B：動的指紋の削除と開始セッションへの結付け（2026-11-29）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の4-Bを継続した。BytecodeRpc（当時の配置: `../app/diagram-control/src/bytecode_rpc.cpp`）の指紋によるAPI表選択・重複したイメージ解析を削除し、登録と同じ接続世代の次のVM開始へRPC表を1回だけ結び付ける。基本APIとの互換性は続くVM開始時の固定ABI照合へ任せる。登録ヘッダーから3指紋を削除して100→4バイトへ短縮し、固定登録領域を420→324バイトへ縮めた。RPC通信version 3へ両側を更新し、Pythonを再ビルド・送信する。契約は[wire.proto](../../../web/diagram/rpc/wire.proto)・[rpc-protocol.ts](../../../web/diagram/ts/ble-wifi/rpc-protocol.ts)と担当ソースのコメントを参照する。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run -j 2
```

現在の`default_envs = supermini_esp32s3`を実行直前に確認し、別環境を指定せずビルド成功（52.49秒）。既存PlatformIOキャッシュ・ロックを利用した。最初の通常並列ビルドはcc1plusのメモリー不足で失敗したため、並列数だけ2へ抑えた。RAM 59,780 / 327,680バイト、Flash 1,088,577 / 1,310,720バイト。前回からRAM -96バイト、Flash -120バイト。他環境・XIAO専用カメラ本体は未確認。

共通VM・生成C++のブラウザ用ビルドも、取得済みEmscripten 4.0.23と固定tcc資産で次を実行し、成功した。配布JS／Wasm／assets.jsonに差分はなかった。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

生成物13ファイルを照合し、TS 23配置・C++ 25固定配置では登録ヘッダーの短縮だけが長さ・位置の変更で、RPCの7ヘッダーの版を3へ揃えたことを静的に確認した。Webのverify・行数は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。テストの作成・実行、バイト列の実行比較、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。4-Bの操作別振分け・Snapshot等と、Future等は後続作業。

## 通信簡略化4-B：Python RPC登録・返信の共通接続（2026-11-29）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の4-Bを継続した。[wire.proto](../../../web/diagram/rpc/wire.proto)からRPC登録の16ビット全長・位置と転送手順の接続を生成し、WireUpload（当時の配置: `../app/diagram-control/include/wire_upload.h`）へ既存の固定登録領域を渡す。専用の蓄積・位置確認を削除し、Result／EventとBLE初期Read値も生成した返信関数へ接続した。動的指紋・要求キュー・VM・接続世代とWorker受付後だけのACKは所有者に残す。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

現在の`default_envs = supermini_esp32s3`を実行直前に確認し、別環境を指定せずビルド成功（68.10秒）。既存PlatformIOキャッシュ・ロックを利用した。RAM 59,876 / 327,680バイト、Flash 1,088,697 / 1,310,720バイト。前回からRAM +24バイト、Flash -20バイト。共通受信器の書込先・状態保持の拡張によりRAMは増えたが、RPC登録用の追加バッファー確保・全体コピーは行わない。他環境・XIAO専用カメラ本体は未確認。

取得済みEmscripten 4.0.23と固定tcc資産で共通VM・生成C++も再ビルドし、成功した。diagram-controlで次を実行した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

配布JS／Wasm／assets.jsonに差分はなかった。継続利用するC++ 25固定配置・TS 23配置の長さ・位置は変更前と静的に一致した（C++の実行時接続表UploadLayoutは数に含めない）。不要になったRPC BEGIN／DATAの復号codecを削除したが、生成元のフィールド配置は同一。Webのverify・集計は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。テストの作成・実行、バイト列の実行比較、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。4-Bは進行中で、動的指紋・操作別振分け・Snapshot等と、Future等は後続作業。

## 通信簡略化4-B：機器一覧の型付き復号（2026-11-29）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の4-Bに着手し、[wire.proto](../../../web/diagram/rpc/wire.proto)から機器一覧の全件復号・検証と共通の登録値型を生成した。main.cppの手書きのレコード長判定・サーボ復号・値検証と型定義を削除し、生成した一時出力が全件成功した場合だけ確定する。空一覧、失敗時の以前の一覧の保持、確定後のSTREAM停止は維持した。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

実行直前に現在の`default_envs = supermini_esp32s3`を確認し、別環境を指定せずビルド成功（46.86秒）。既存PlatformIOキャッシュ・ロックを利用した。RAM 59,852 / 327,680バイト、Flash 1,088,717 / 1,310,720バイト。前回からRAMは同じ、Flashは64バイト減少。他環境・XIAO専用カメラ本体は未確認。ドライバー・計測・PWM／I2C処理は変更していない。

取得済みEmscripten 4.0.23と固定tcc資産で共通VM・生成C++も再ビルドし、成功した。diagram-controlで次を実行した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

JS／Wasm／assets.jsonに差分はなかった。既存C++ 28配置・TS 25配置の長さ・フィールド位置を変更前と静的に照合し、一致した。Webのverify・集計は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。テストの作成・実行、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。4-Bは進行中で、動的指紋・デバッグ等の残りの通信の移行と、Future等は後続作業。

## 通信簡略化4-A：返信生成と期限の接続（2026-11-29）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の4-Aの残作業を実装した。[wire.proto](../../../web/diagram/rpc/wire.proto)から返信の版・予約領域を埋める関数を生成し、受信器・デバッガー・BLE初期Read値へ接続した。無進捗期限は生成した接続表と共通受信器の`expired()`を使う。状態・値・接続世代の所有、mutex／キューとloop()でのVM処理は維持する。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

実行直前に現在の`default_envs = supermini_esp32s3`を確認し、別環境を指定せず最終ビルドに成功した（55.91秒）。既存PlatformIOのキャッシュ・ロックを利用した。RAM 59,852 / 327,680バイト、Flash 1,088,781 / 1,310,720バイト。前回からRAMは同じ、Flashは196バイト増加。他の環境・XIAO専用カメラ本体は未確認。

既存C++ 28配置・TS 25配置の長さ・フィールド位置を変更前と静的に比較し、一致した。共通VMと生成C++を取得済みEmscripten 4.0.23でも再ビルドし、成功した。diagram-controlで次を実行した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

配布JS／Wasm／assets.jsonは同一。Webのverifyと手書き量の内訳は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。4-Aは実装・静的確認・ビルドまで完了し、動的指紋・既存機器への展開の4-BとFuture等は未着手。テストの作成・実行、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。

## 通信簡略化4-A：共通受信領域への接続（2026-11-29）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の4-Aを継続し、`.proto`から生成した転送接続表とWireUpload（当時の配置: `../app/diagram-control/include/wire_upload.h`）をコード・PC一覧の受信へ接続した。領域確保・受信位置・残容量・COMMITの確認を共有し、PCの昇順・命令境界は確定前に一度検査する。mutex／キュー・接続世代・VM操作の責任は各所有者が維持する。通信の版・配置は今回変更していない。正本は[wire.proto](../../../web/diagram/rpc/wire.proto)と担当ソースコメントを参照する。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

実行直前に現在の`default_envs = supermini_esp32s3`を確認し、別環境を指定せず最終ビルドに成功した（57.10秒）。既存PlatformIOのキャッシュ・ロックを利用した。RAM 59,852 / 327,680バイト、Flash 1,088,585 / 1,310,720バイト。前回改善からRAM +8バイト、Flash -68バイト。他環境・XIAO専用カメラ本体は未確認。

取得済みEmscripten 4.0.23と固定tcc資産でブラウザVMも再ビルドし、成功した。diagram-controlで次を実行した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

配布JS／Wasm／assets.jsonに差分はなかった。Webのverifyと行数は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。生成物照合、ソースの境界・所有・既存配置との対応を静的に確認した。テストの作成・実行、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。4-Aは照合・返信・期限の生成接続が残る進行中で、動的指紋・Future等は後続作業。

## 通信簡略化4-A：冗長検査・再送の削除（2026-11-28）

uroaの[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)を改訂した後、初回改善を実装した。コード・PC一覧・Snapshot・Python RPC登録表の追加CRCと、デバッグの自動再送に対応する直前要求コピーを削除した。長さ・容量・受信位置・世代・コード／PCの意味検証と停止・認証の責任は維持する。正本は[wire.proto](../../../web/diagram/rpc/wire.proto)と担当ソースコメントを参照する。ブラウザとファームウェアを同時に更新する。転送手順の生成・共通化はまだ完了していない。

実行直前に`platformio.ini`の現在の`default_envs = supermini_esp32s3`を確認し、diagram-controlからビルドした。別環境は指定していない。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

最終ビルドは成功（65.26秒）。RAMは59,844 / 327,680バイト、Flashは1,088,653 / 1,310,720バイトで、変更前よりRAM 72バイト、Flash 728バイト減少した。SuperMiniだけのビルドで、他の環境とXIAO専用カメラ本体は未確認。

共通VMと生成codecをEmscripten 4.0.23でも再ビルドし、成功した。取得済みSDKと固定tcc資産を利用し、次をdiagram-controlで実行した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

JS／Wasm／assets.jsonに差分は生じなかった。Webのverifyと行数は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。生成物照合とソース差分で両側の契約・責任分担を確認した。テストの作成・実行、ブラウザ・実BLE／Wi-Fi・Upload・実機確認は行っていない。動的指紋の整理は4-B、Future・配列・Python RPCのWi-Fi配送は後続作業。

## RPC生成化6：旧実装の整理と生成方向の限定（2026-11-28）

uroaの[生成化計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の生成化6を実施した。Telemetryの型・配置をwire生成物へ一本化し、不要な逆方向codec・検査・JSON型を削除した。通信の番号・版・長さ・上限は生成定義へ集約した。Protocolの旧command/valid/status・Op/Code等の互換窓口と汎用読書きを削除し、main.cppから生成APIを直接使う。VMで未使用だったwrite32も削除した。優先STOPの判定・CRC・世代・タスクの責任は維持した。正本は生成元と各ソースコメントを参照する。

uroaルートで13生成物を生成・照合した。実行直前にplatformio.iniのdefault_envs = supermini_esp32s3を確認し、diagram-controlからビルドした。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

最終ビルドは成功（49.51秒）。RAMは59,916 / 327,680バイト、Flashは1,089,381 / 1,310,720バイト。SuperMiniだけをビルドし、別envとXIAO専用のカメラ本体は確認していない。

共通VMと整理後のwire codecをEmscripten 4.0.23でも再ビルドした。diagram-controlで前節と同じ取得済みSDK・固定wcc資産を使った。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

ブラウザVMのビルドも成功し、JS／Wasm／assets.jsonに差分は生じなかった。39配置の全長・位置・整数幅・符号の静的一致、生成codecの参照、旧API参照の解消を確認した。Webのverifyと行数は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。テストの作成・実行、codecの実行比較、ブラウザ・実BLE／Wi-Fi・JPEG・Upload・実機確認は行っていない。Python Future・配列・Wi-Fi配送は未着手。

## RPC生成化5：既存通信への展開（2026-11-28）

uroaの[生成化計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の生成化5を実施した。[wire.proto](../../../web/diagram/rpc/wire.proto)・[transport.proto](../../../web/diagram/rpc/transport.proto)から、機器情報・Telemetry・コード転送・デバッグ／Snapshot・Python RPCのcodecと、Wi-Fi JSON・経路登録・制御配送を生成した。BLE初期値・MTU通知・設定ヘッダー、GATT UUID、カメラの経路／MIMEも接続した。CRC・世代・認証・キューとloop()でのVM／機器処理は既存の所有者に残した。仕様は生成元とソースコメントを参照する。

uroaルートで生成物13ファイルの生成・照合を行った。実行直前に現在のdefault_envsを確認し、diagram-controlから以下を実行した。別envの指定は行っていない。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

supermini_esp32s3の最終ビルドは成功（40.41秒）。RAMは59,916 / 327,680バイト、Flashは1,089,561 / 1,310,720バイト。XIAO専用カメラ本体はこの環境ではコンパイル対象外。

共通VMのSnapshot codecに合わせ、ブラウザ用ビルドにも生成C++を追加してEmscripten 4.0.23で再ビルドした。SDK取得済みの今回の環境では、diagram-controlで次を実行した。wccの再ビルドは行わず、既存の固定資産を使用した。

```powershell
$env:EMSDK_PYTHON='C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG="$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE='1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1
```

ブラウザVMのビルドも成功し、JS／Wasmとassets.jsonは既存配布資産と同一だった。Webのverifyは[uroa側の記録](../../../web/docs/build-and-test.md)を参照する。既存5配置の長さ・位置・幅・符号の静的一致と、認証・署名・順序・CRC・検証後開始・Worker受付ACKの保持をソースで照合した。テストの作成・実行、codecの実行比較、ブラウザ・実BLE／Wi-Fi・JPEG・Upload・実機確認は行っていない。生成化6とPython Future・配列・Wi-Fi配送は未着手。


## RPC生成化4：通常指令の振分け・応答生成（2026-11-28）

uroaの[生成化計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の生成化4を実施した。[生成器](../../../web/diagram/rpc/generate.mjs)から[サービス宣言](../lib/services/include/control_rpc.generated.h)と[振分け・応答](../lib/services/src/control_rpc.generated.cpp)を追加し、既存11 opcodeの受理・変換とStatus作成をmain.cppから置換した。機器・VM・STREAMの機能本体をサービス単位で登録し、共有状態・制御権・停止優先の確認とloop()の実行責任は教材側へ残した。ProtocolのStatus組立ても生成処理へ委譲した。契約は生成元と各ソースのコメントを参照する。

uroaルートで生成物7ファイルを生成・照合した。ESP32では実行直前に現在の`default_envs = supermini_esp32s3`を確認し、diagram-controlからビルドした。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

既存PlatformIOのロック・キャッシュへのアクセス権限付きでビルド成功。最初は依存ライブラリーを含め112.30秒、必須の関数参照による登録と静的サービス表を含む最終版は35.18秒でコンパイル・リンク・firmware.bin生成に成功した。RAM 59916/327680バイト、Flash 1085209/1310720バイト（生成化3からRAMは同じ、Flashは924バイト増）。別環境への上書き、他環境のビルド、パッケージ再インストールは行っていない。

生成物照合、既存5配置の長さ・位置・整数幅・符号の静的照合、[Webの型・公開ビルド・成果物確認](../../../web/docs/build-and-test.md)も成功した。受理条件・エラー時のCH・無視するフィールド、速度の符号と単位、通常形式受理時のheartbeat、VMの制御権と停止優先、I/O自発通知とACKの順序を旧ソースと静的に照合した。優先STOPの受理・キュー破棄とVM停止処理、接続世代の照合経路は維持している。

変更箇所の整形、コメント・リンク・差分を確認した。手書きの物理行数は型付き機能本体・共有状態と説明コメントで68行増加したが、opcode振分け・受理・応答作成は生成側へ移した。分類と基準比較は計画書へ記録した。テストは従来の指定に従い作成・実行せず、ブラウザ・BLE／Wi-Fi・停止や応答順の実動作、Upload・実機確認は未実施。生成化5・6とPython Future等は後続段階。

## RPC生成化3：クライアント生成物との整合（2026-11-28）

uroaの[生成化計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)の生成化3で、通常指令のブラウザ側クライアントを生成した。宣言の追加に合わせ、生成ヘッダーの結果enum・内部操作番号・整合用指紋を更新した。C++の指令振分け・機能本体・codecの配置は変更していない。ブラウザ側の変更は[Webの検証記録](../../../web/docs/build-and-test.md)を参照する。

uroaルートで生成・照合した後、実行直前に現在の`default_envs = supermini_esp32s3`を確認し、diagram-controlからビルドした。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

既存PlatformIOのロック・キャッシュへのアクセス権限付きで、コンパイル・リンク・firmware.bin生成に成功（46.73秒）。RAM 59916/327680バイト、Flash 1084285/1310720バイト。環境の上書き、他環境のビルド、パッケージ再インストールは行っていない。両リポジトリーの生成物照合、既存5配置の静的照合、Webの型・公開ビルド・成果物確認も成功した。

テストは従来の指定に従い作成・実行していない。ブラウザ・BLE／Wi-Fi・取消や期限の実動作、Upload・実機は未確認。サーバーの振分け・応答生成は生成化4、他の通信への展開は生成化5以降で扱う。

## RPC生成化2：Command復号・Status符号化（2026-11-28）

uroaの[生成化計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)に従い、[生成器](../../../web/diagram/rpc/generate.mjs)の方向指定からCommand復号・通常形式検査と既存のStatus符号化を生成した。Protocolは生成codecを呼び、main.cppは復号済みの値を使う。未使用のCommand・IMU・距離の符号化関数は生成対象から除いた。仕様・優先STOP・実行タスクの境界は[Protocol](../../../runtime/protocol/include/uroa_protocol.h)と生成元のコメントを参照する。

生成・照合はuroaルートで行った。ESP32では実行直前に現在の`default_envs = supermini_esp32s3`を確認し、diagram-controlからビルドした。

```powershell
# D:/usr/prj/uroa
node diagram/rpc/generate.mjs --esp32
node diagram/rpc/generate.mjs --check --esp32

# D:/usr/prj/esp32/app/diagram-control
Get-Content platformio.ini
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

通常権限での初回は既存PlatformIOの`platforms.lock`への書込み拒否で停止した。既存のロック・キャッシュへのアクセス権限付きで再実行し、整形・最終生成後もコンパイル・リンク・firmware.bin生成に成功（最終41.70秒）。RAM 59916/327680バイト、Flash 1084285/1310720バイト。`-e`による環境変更、他環境のビルド、パッケージ再インストールは行っていない。

両リポジトリーの生成物照合、既存5配置の長さ・位置・整数幅・符号の静的照合、[Webの型・公開ビルド・成果物確認](../../../web/docs/build-and-test.md)も成功。変更箇所の整形、コメント・リンク・差分を確認した。従来の指定に従いテストは作成・実行せず、codecの実行比較、ブラウザ・BLE／Wi-Fi・Upload・実機は未確認。生成化3以降の操作別送受信・振分け、Python Future等は後続段階。

## .proto生成の操作番号・固定長配置（2026-11-28）

uroaの[device.proto](../../../web/diagram/rpc/device.proto)と[生成器](../../../web/diagram/rpc/generate.mjs)から`lib/protocol/include/uroa_rpc.generated.h`・`src/uroa_rpc.generated.cpp`を生成し、Protocolの操作番号・指令サイズ・StatusとTelemetryヘッダーの書込みへ接続した。配置と契約は生成元と各ソースのコメントを参照する。生成コマンドはuroaルートで`node diagram/rpc/generate.mjs --esp32`、照合は同じコマンドへ`--check`を追加する。

`app/diagram-control/platformio.ini`を読み、現在の`default_envs = supermini_esp32s3`だけを同ディレクトリーからビルドした。

```powershell
& C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run
```

通常権限ではPlatformIOの`platforms.lock`への書込みで失敗し、既存キャッシュ・ロックへのアクセス権限付きで再実行して成功した（41.83秒）。RAMは59916/327680バイト、Flashは1084273/1310720バイト。`-e`の上書き、他環境のビルド、パッケージ再インストールは行っていない。

両リポジトリーの生成物照合とWebの`npm.cmd run verify`も成功した。テストは従来の指定に従い作成・実行していない。生成codecの実行比較、ブラウザ・実BLE/Wi-Fi・センサー・サーボ・JPEG・Upload・実機は未確認。既存の通信形式を使い、相手とのAPI指紋交換やPython RemoteのWi-Fi対応を追加したものではない。

## RPC 第3段階：BLE整数通知（2026-11-27）

BytecodeRpc（当時の配置: `../app/diagram-control/include/bytecode_rpc.h`）に公開定義の受信・照合・動的native登録表・整数要求キューを追加し、[main.cpp](../app/diagram-control/src/main.cpp)の両VM開始経路・Stop・切断・期限へ接続した。BLEコールバックは内容をコピーし、VMと登録表はloop()だけで操作する。通常の機器呼出しは元のcontextとresetへ配送する。専用GATTの操作結果と先頭要求はmutexで保持し、onRead()で反映する。通信の正本はWeb側の[rpc-protocol.ts](../../../web/diagram/ts/ble-wifi/rpc-protocol.ts)、操作例は[ブラウザ用ホストREADME](../../browser/README.md)を参照する。

`NativeCall`に同期呼出しIDを追加し、C++11の集成体初期化を保った。命令・イメージ・転送の版、基本機器APIの生成物は変更していない。共通VMの変更に合わせ、既存Emscripten 4.0.23と第2段階の節と同じコマンドでVM資産を再生成した。JS 9,771バイト・Wasm 46,474バイト、`assets.json`のバイト数・SHA-256を更新し、Webの`npm.cmd run verify`も成功した。

実行直前に`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同フォルダーで`C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run`を実行した。初回はNativeCallの初期化でC++11のコンパイルエラーとなり、修正後は整形・停止時の要求失効を含めてビルド成功（最終50.52秒）。RAM 59916/327680バイト、Flash 1084097/1310720バイト。`-e`の上書き、他環境のビルド、パッケージの再インストールは行っていない。

変更箇所をclang-formatで整形し、コメント・差分・リンクを静的に確認した。従来の指定に従い、テストは作成・実行していない。ブラウザVM・RPCサンプル・通常単独実行、実BLE／Wi-Fi、切断・停止・配送期限・満杯・GC・デバッグの実動作、Upload・実機確認は未実施。Future更新・配列・Wi-Fi配送とPlotly.js・Three.jsは後続段階。commit・pushは行っていない。

## RPC 第2段階：ブラウザVM受付（2026-11-27）

[ブラウザ用ホスト](../../browser/host.cpp)と[共通VM](../../../runtime/vm/include/bytecode_vm.h)へ、登録メソッドの外部開始・最外RETでの停止・結果取得・要求間の回収を追加した。VM側の変更は`__EMSCRIPTEN__`に限定し、ESP32の命令形式・機器API・通信形式は変更していない。公開表は数値IDと大域スロットで保持し、GC本体のポインターをホストへ持ち越さない。仕様は各処理のコメントを参照する。Web側の所有者・Workerは[段階別計画](../../../web/docs/diagram/python/rpc-implementation-plan.md)から参照できる。

既存のEmscripten 4.0.23を使い、`app/diagram-control`から以下でVMのJS／Wasmとマニフェストを再生成した。SDKのパスは今回の環境に存在するものを使用した。SDKのコンパイラー実行・キャッシュと、PlatformIOの既存キャッシュ・ロックへのアクセスは権限付きで再実行した。パッケージやSDKの再インストールは行っていない。

```powershell
$env:EMSDK_PYTHON = 'C:/Users/hamad/.platformio/penv/Scripts/python.exe'
$env:EM_CONFIG = "$env:TEMP/uroa-browser-kernel/emsdk/.emscripten"
$env:PYTHONDONTWRITEBYTECODE = '1'
& C:/Users/hamad/.platformio/penv/Scripts/python.exe -B browser/build.py --emsdk "$env:TEMP/uroa-browser-kernel/emsdk" --output D:/usr/prj/uroa/public/diagram/runtime/v1

# 同じカレントフォルダーで、現在のdefault_envsだけを確認する。Uploadは含まない。
& C:/Users/hamad/.platformio/penv/Scripts/platformio.exe run
```

両ビルドが成功。VMのJSは9,771バイト、Wasmは46,463バイトで、実バイト数・SHA-256を`assets.json`へ反映した。`default_envs = supermini_esp32s3`を確認し、整形後のコンパイル・リンク・`firmware.bin`生成に成功（最終38.27秒）。RAMは59132/327680バイト、Flashは1079597/1310720バイト。他の環境はビルドしていない。Webの`npm.cmd run verify`も成功し、型・公開ビルド・配布資産を静的に確認した。

変更箇所をclang-formatで整形し、コメント・リンク・差分を確認した。従来のテスト不要指定に従い、テストは作成・実行していない。ブラウザのRPC起動・連続呼出し・値・状態保持・GC・Stop・通常実行、実BLE／Wi-Fi、Upload・実機確認は未実施。ESP32配送・Future更新・2ソースUI、Plotly.js・Three.js連携は後続段階。

## object配列アクセスの簡略化（2026-11-26）

[VM](../../../runtime/vm/src/bytecode_vm.cpp)のarrayData()をprimitive・object共通のヘッダー取得へ整理し、object配列の確保一覧探索、型表との再照合、shape・本体サイズの再計算を削除した。[NumPyのitem()](../../../runtime/vm/src/numpy_native.cpp)では、書込み時だけarrayElementValue()で要素タグ・クラスIDを確認し、読取りは保持済みのValueを直接返す。確保時の保証と参照の前提は[ヘッダー](../../../runtime/vm/include/bytecode_vm.h)とitem()の仕様コメントを参照する。

markValues()・collectHeap()・allocateArray()・Array::getOffset()・arrayItem()が変更前と同じであることをソース比較で確認した。None初期化、参照共有、GCのValue列探索と配列の配置を維持し、バイトコード・ABIは変更していない。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。整形後のコンパイル・リンク・`firmware.bin`生成に成功（45.42秒）。RAMは59132/327680バイト、Flashは1079597/1310720バイト。他の環境はビルドしていない。差分・コメント・文書リンクを確認した。テスト、Upload、VM実行・共有／循環参照の回収を含む実機確認、commit・pushは行っていない。

## primitive配列アクセスの簡略化（2026-11-26）

[VM](../../../runtime/vm/src/bytecode_vm.cpp)のArray::getOffset()へ添字検査・位置計算をまとめ、arrayItem()からスタック上の対象・添字を直接参照する。[NumPyのitem()](../../../runtime/vm/src/numpy_native.cpp)はfloat32・uint8を型別に直接読み書きする形へ変更した。primitiveの本体検証を確保時の保証に基づく処理へ整理した。配列の要素型・借用規則と保証する条件は[ヘッダー](../../../runtime/vm/include/bytecode_vm.h)と各実装のコメントを参照する。

object要素の型検査・参照格納と読取り、本体メタデータの検証が変更前と同じであることをソース比較で確認した。共通の添字計算とスタック受渡しは共有する。バイトコード・ABIと配列のメモリー配置は変更していない。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。整形後のコンパイル・リンク・`firmware.bin`生成に成功（52.24秒）。RAMは59132/327680バイト、Flashは1079933/1310720バイト。他の環境はビルドしていない。ソースコメント・差分・文書リンクを確認した。テスト、Upload、VM実行・実機動作と速度の確認、commit・pushは行っていない。

## Python VMの命令番号の名前付け（2026-11-25）

[bytecode_format.h](../../../runtime/vm/include/bytecode_format.h)へ39命令の共通enumと命令マスク・停止フラグの定数を追加し、VMのstep()・calculate()、受信検証、命令長判定、デバッガーのフラグ操作を名前で記述した。[uroaのコーディング規約](../../../web/docs/coding-style.md#意味を持つ数値)へ数値の名前付け規則を追加し、ESP32の規約からも参照する。

Web側BytecodeOpcodeと39命令の名前・値の一致を確認した。C++側の名前を元の数値へ戻して比較し、4実装ファイルのコメント・空白を除くトークンが変更前と一致することを確認した。命令番号・形式版・ABIの変更はない。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。コンパイル・リンク・`firmware.bin`生成に成功（41.17秒）。RAMは59132/327680バイト、Flashは1079993/1310720バイト。他の環境はビルドしていない。差分・コメント・文書リンクを確認した。テスト・Upload・実機確認、commit・pushは行っていない。

## Python VMのGC簡略化（2026-11-25）

[VM](../../../runtime/vm/src/bytecode_vm.cpp)のcollectHeap()・markValues()と[ヒープ](../../../runtime/vm/src/bytecode_heap.cpp)を簡略化した。回収点と根の範囲は[コンパイラー](../../../web/diagram/ts/python/bytecode.ts)が生成し、C++の構築中には回収しない。C++の根登録・確保失敗時の回収と再試行・GC統計・本体IDを削除した。本体のSnapshot転送・展開も削除した。詳細な安全条件・参照規則はVMの仕様コメントを参照する。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。変更箇所の整形後、コンパイル・リンク・`firmware.bin`生成に成功（66.37秒）。RAMは59132/327680バイト、Flashは1079993/1310720バイト。PlatformIOの既存キャッシュ・ロックへの書込み権限を使用した。他の環境はビルドしていない。

生成物の`--check`一致、Webの型・公開ビルド・成果物の静的確認は成功（[uroaの記録](../../../web/docs/build-and-test.md)）。文書リンク・コメント・差分を確認した。形式・ABI変更のため、Webとファームウェアを更新し、バイトコードを再生成・再送信する。テストは作成・実行せず、Upload・通信・VM実行・実機GC動作と時間は未確認。commit・pushは行っていない。

## オブジェクト・NumPy対応 第5段階：object配列（2026-11-25）

[VM](../../../runtime/vm/src/bytecode_vm.cpp)と[numpy_native.cpp](../../../runtime/vm/src/numpy_native.cpp)へobject配列を接続した。Value要素列のNone初期化・参照格納・GC探索、本体型表の要素タグとクラス検査、Noneアクセスを実装した。共通化したArray・allocateArray・arrayDataの配置と、arrayElementValueの検査は[ヘッダー](../../../runtime/vm/include/bytecode_vm.h)を参照する。停止形式は[debug-protocol.ts](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)が正本。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。整形後の最終ビルドでコンパイル・リンク・`firmware.bin`生成に成功（40.75秒）。RAMは59212/327680バイト、Flashは1081897/1310720バイト。PlatformIOの既存キャッシュ・ロックへの書込み権限を使用した。他の環境はビルドしていない。

生成物の`--check`、Webの型・公開ビルド・成果物の静的確認は成功（[uroaの記録](../../../web/docs/build-and-test.md)）。文書リンク・コメント・差分も確認した。形式・ABI変更のため、Webとファームウェアを更新し、バイトコードを再生成・再送信する。テストは作成・実行せず、READMEの例の実行、Upload・通信・VM実行・共有／循環参照の回収・実機GC時間は未確認。全5段階の実装を接続した段階で止め、ユーザーの確認・commit・pushを待つ。

## オブジェクト・NumPy対応 第4段階：数値NumPy配列（2026-11-25）

[numpy_native.h](../../../runtime/vm/include/numpy_native.h)・[numpy_native.cpp](../../../runtime/vm/src/numpy_native.cpp)を追加し、共有enumの関数ID・optionIdでzeros/emptyを呼ぶ。数値本体の確保・型・shape・サイズ検証と命令は[VM](../../../runtime/vm/src/bytecode_vm.cpp)、数値データを含む停止形式は[debug-protocol.ts](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)の仕様コメントを参照する。作業範囲と残りの段階は[共有文書](../../../web/docs/diagram/python/object-array-change-map.md)に示す。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。変更箇所の整形・生成物更新後の最終ビルドで、コンパイル・リンク・`firmware.bin`生成に成功（45.47秒）。RAMは59212/327680バイト、Flashは1081293/1310720バイト。PlatformIOの既存キャッシュ・ロックへの書込み権限を使用した。他の環境はビルドしていない。

生成APIの`--check`、Web側の型・公開ビルド・静的成果物確認は成功（[uroaの記録](../../../web/docs/build-and-test.md)）。ソースコメント・文書リンク・差分も確認した。形式・ABI変更によりWebとファームウェアを更新し、Pythonバイトコードを再生成・再送信する。ユーザー指定によりテストは作成・実行せず、READMEの例の実行、Upload・通信・VM実行・配列／GCの動作と時間・実機確認は行っていない。この段階で止め、ユーザーの確認・commit・pushを待つ。

## オブジェクト・NumPy対応 第3段階：オブジェクト・メソッド（2026-11-24）

[VM](../../../runtime/vm/src/bytecode_vm.cpp)へ本体型表・オブジェクト生成・属性アクセスを接続し、既存recordとC++バックエンドの変換は[生成スタブ](../../../runtime/vm/src/device_api.generated.cpp)へ置いた。構築中の根、文字列保持、Snapshot本体IDの仕様はソースコメント、段階別の作業範囲は[uroaの共有文書](../../../web/docs/diagram/python/object-array-change-map.md)を参照する。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。コンパイル・リンク・`firmware.bin`生成に成功（53.60秒）。RAMは59212/327680バイト、Flashは1078249/1310720バイト。PlatformIOの既存キャッシュ・ロックへの書込み権限を使用した。他の環境はビルドしていない。

変更箇所を整形し、Doxygenコメント・差分を確認した。生成APIの再生成と`--check`、Web側の型・公開ビルド・静的成果物確認も成功（[uroaの記録](../../../web/docs/build-and-test.md)）。形式とABIが変わるため、Webとファームウェアを更新し、Pythonバイトコードを再生成・再送信する。テストは作成・実行せず、Upload・通信・VM実行・GC回収動作／時間・実機確認は未実施。この段階で止め、ユーザーの確認・commit・pushを待つ。

## オブジェクト・NumPy対応 第2段階：ヒープ管理・GC基盤（2026-11-24）

[bytecode_heap.h](../../../runtime/vm/include/bytecode_heap.h)・[bytecode_heap.cpp](../../../runtime/vm/src/bytecode_heap.cpp)を追加し、[VM](../../../runtime/vm/src/bytecode_vm.cpp)へ接続した。確保・回収・根・診断の契約はソースコメントを参照する。GC方針に合わせた残りの計画は[uroaの変更一覧](../../../web/docs/diagram/python/object-array-change-map.md)。Pythonのクラス・配列生成、既存recordの参照化、本体内文字列、Snapshotの本体表示は後続段階。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。コンパイル・リンク・`firmware.bin`生成に成功。RAMは59196/327680バイト、Flashは1075133/1310720バイト。PlatformIOのユーザー領域にあるキャッシュ・ロックへの書込み権限を使用した。他の環境はビルドしていない。

新規ファイルとVMの変更箇所を`.clang-format`で整形し、コメントと差分を確認した。生成API・ABI・バイトコード／Snapshotの形式は変更していない。ユーザー指定によりテストは作成・実行せず、Upload・VM実行・GCの回収動作／時間・実機確認は行っていない。この段階で止め、ユーザーの確認・commit・pushを待つ。

## オブジェクト・NumPy対応 第1段階：共有定義の生成（2026-11-24）

[uroaのdevice.pyi](../../../web/diagram/python/device.pyi)から[生成ヘッダー](../../../runtime/vm/include/device_api.generated.h)へNumPyの関数・引数番号を追加した。生成元は[device_api_cpp.py](../../../web/diagram/python/device_api_cpp.py)の`CppGenerator.module_enums()`。NumPyのネイティブ実行処理は登録せず、既存の機器・数値APIのIDと呼出し規約を維持している。JSONとC++のAPI指紋を同時更新し、生成器の`--check`による一致確認が成功した。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。コンパイル・リンク・`firmware.bin`生成に成功。RAMは59124/327680バイト、Flashは1075665/1310720バイト。他の環境はビルドしていない。テスト、Upload、VM実行、実機確認は行っていない。

## Python VMの旧形式削除・形式解釈の共通化（2026-11-24）

バイトコード版1・2の実行・受信を削除し、VM・受信器・デバッガーの配置と命令長を[bytecode_format.h](../../../runtime/vm/include/bytecode_format.h)・[bytecode_format.cpp](../../../runtime/vm/src/bytecode_format.cpp)へまとめた。ネイティブの戻り値領域は実行開始時に必要な最大幅で確保して再利用する。形式と呼出し規約の仕様は[uroaのbytecode.ts](../../../web/diagram/ts/python/bytecode.ts)と、各C++処理のコメントを正本とする。

`app/diagram-control/platformio.ini`の`default_envs = supermini_esp32s3`を確認し、同ディレクトリーで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run -j 2`を実行した。コンパイル・リンク・`firmware.bin`生成に成功。RAMは59124/327680バイト、Flashは1075665/1310720バイト。PlatformIOの既存キャッシュ・ロックへの書込み権限を使用した。他の環境はビルドしていない。

ユーザー指定によりテストは作成・実行していない。Upload、転送、デバッガー操作、VM実行、実機確認は行っていない。Web側の確認は[uroaの記録](../../../web/docs/build-and-test.md)を参照する。

## Pythonのabs追加（2026-11-19）

宣言は[device.pyi](../../../web/diagram/python/device.pyi)、数値型と絶対値の仕様は[生成スタブのinvokeFloatUnary](../../../runtime/vm/src/device_api.generated.cpp)、生成元は[device_api_cpp.py](../../../web/diagram/python/device_api_cpp.py)を参照する。JSONとC++を再生成し、`--check`による一致確認は成功した。API追加でABIハッシュを更新したため、JSONとファームウェアをそろえてバイトコードを再ビルド・送信する。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、変更していない`platformio.ini`の`default_envs = supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59124/327680バイト、Flashは1075909/1310720バイト。PlatformIOの既存キャッシュへの書込み権限を使用した。テストは作成・実行せず、Webビルド・他ボード・Upload・VMからのabs実行と実機確認も行っていない。

## Python数値関数8個の追加（2026-11-19）

API宣言は[device.pyi](../../../web/diagram/python/device.pyi)、単項・二項の数値関数と小数部だけを返すmodfの仕様は[生成スタブのinvokeFloatUnary／invokeFloatBinary](../../../runtime/vm/src/device_api.generated.cpp)、生成元は[device_api_cpp.py](../../../web/diagram/python/device_api_cpp.py)を参照する。JSONとC++を再生成し、`--check`による一致確認は成功した。API追加でABIハッシュを更新したため、JSONとファームウェアをそろえてバイトコードを再ビルド・送信する。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、変更していない`platformio.ini`の`default_envs = supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59124/327680バイト、Flashは1075829/1310720バイト。PlatformIOの既存キャッシュへの書込み権限を使用した。ユーザー指定によりテストは作成・実行せず、Webビルド・他ボード・Upload・ブラウザー操作・VMからの関数実行と実機の戻り値確認も行っていない。

## ネイティブスタブの共通化と数学関数の直接接続（2026-11-19）

生成・命名・標準関数への接続は[device_api_cpp.py](../../../web/diagram/python/device_api_cpp.py)、三角関数の仕様は[生成スタブのinvokeFloatUnary](../../../runtime/vm/src/device_api.generated.cpp)、有限性の検査は[BytecodeVM::callNative()](../../../runtime/vm/src/bytecode_vm.cpp)を参照する。生成済みJSONとABIハッシュは変更なし。生成器の`--check`による一致確認は成功した。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、変更していない`platformio.ini`の`default_envs = supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59120/327680バイト、Flashは1072033/1310720バイト。PlatformIOの既存キャッシュ・ロックファイルへの書込み権限を使用した。ユーザー指定によりテストは作成・実行せず、Webビルド・他ボード・Upload・VMからの三角関数呼出しと実機確認も行っていない。

## VM実行状態・進捗の可視化（2026-11-18）

Event v2の実行進捗・エラーと旧版読出しの仕様は[Webのdebug-protocol.ts先頭](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)、公開周期はBytecodeDebugger::publishState()（当時の配置: `../app/diagram-control/src/bytecode_debugger.cpp`）を参照する。再実行時のシリアル状態報告も修正し、Debug EventのReadは[uroa_ble.cppのonRead()/publishDebugEvent()](../lib/ble/src/uroa_ble.cpp)で専用コピーから通信タスクだけがGATTへ反映する。

`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`をリポジトリールートから実行し、default_envsのsupermini_esp32s3だけで最終ソースのコンパイル・リンク・firmware.bin生成に成功した。静的RAMは59120/327680バイト、Flashは1072205/1310720バイト。既存PlatformIOキャッシュへの書込み権限を使用した。両リポジトリーの差分チェックは成功。Webビルド・他ボード・模擬/単体/ブラウザーテスト・Upload・実機確認は未実施。これは表示と診断の修正であり、ユーザー報告のモーターが動かない原因の確定・解消を実証した結果ではない。


## BLE Resultの同時更新と切断診断（2026-11-18）

Resultのloop()/Read間の更新担当を[uroa_ble.cppのonRead()/publishBytecodeResult()](../lib/ble/src/uroa_ble.cpp)へ記載した。変更のきっかけはユーザー報告の送信時切断であり、この競合が実際の切断原因だったとは未確定。

`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`をリポジトリールートで実行し、default_envsのsupermini_esp32s3だけでコンパイル・リンク・firmware.bin生成に成功した。静的RAMは59096/327680バイト、Flashは1071969/1310720バイト。既存PlatformIOキャッシュへの書込み権限を使用した。両リポジトリーの差分チェックは成功。Webビルド・他ボード・模擬テスト・Upload・実BLEでの安定性の確認は実行していない。


## Python一括転送と検証後開始（2026-11-18）

通信手順・経路別サイズ・バッファ所有権・最終Resultの正本は[Web側の転送仕様コメント](../../../web/diagram/ts/ble-wifi/bytecode-transfer.ts)、受信と検証はBytecodeReceiver（当時の配置: `../app/diagram-control/src/bytecode_receiver.cpp`）、PC設定と開始は[main.cpp](../app/diagram-control/src/main.cpp)を参照する。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、変更していない`platformio.ini`の`default_envs = supermini_esp32s3`だけで最終ソースのコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59072/327680バイト、Flashは1071961/1310720バイト。既存PlatformIOキャッシュへの書込み権限を使用した。動的な一括受信領域・VM・PC表等の確保は静的RAM値に含まれない。

両リポジトリーの差分チェックは成功。ユーザー指定によりWeb側ビルドと他ボードのビルドは実行していない。模擬・単体・ブラウザーテスト、Upload、実BLE/Wi-Fi、速度改善、MTU交渉、停止・切断時の実動作は未確認。


## SG90の角度用パルス幅修正（2026-11-10）

受付角度拡張後、ユーザーから実機の可動範囲は約80度との報告を受けた。角度指令からパルス幅への換算設定を修正した。設定値・根拠資料・機種と個体ごとの制約は[config.hのMIN_ANGLE付近の仕様コメント](../app/diagram-control/include/config.h)を参照する。今回の変更対象は同ファイルと本記録のみで、作業中のPythonサンプルは変更していない。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、`default_envs`の`supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59068/327680バイト、Flashは1069085/1310720バイト。PlatformIOの既存キャッシュ・ロックファイルへの書込み権限を使用した。テスト・Upload・実波形測定・実機の回転角と端点確認は行っておらず、180度の実回転を確認した結果ではない。Web側の変更・公開ビルドは行っていない。

## diagram-controlのサーボ角度範囲拡張（2026-11-10）

受付範囲・パルス換算・PythonとBLE/Wi-Fiの分担は[config.hのMIN_ANGLE付近の仕様コメント](../app/diagram-control/include/config.h)を参照する。Web側の入力検査と表示も合わせ、作業中のsin波Pythonサンプルは位相と実行間隔を保って振幅を更新した。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、`default_envs`の`supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59068/327680バイト、Flashは1069077/1310720バイト。PlatformIOの既存キャッシュ・ロックファイルへの書込み権限を使用した。uroaの`npm.cmd run verify`も成功した。テスト・Upload・ブラウザー操作・実BLE／Wi-Fi・実機の回転角と端点確認は行っていない。

## Pythonのsin・cos・tan（2026-11-10）

単位・精度・不正値・生成APIとの分担は[生成スタブのinvokeFloatUnary仕様コメント](../../../runtime/vm/src/device_api.generated.cpp)を参照する。device.pyiからJSON・C++の3成果物を再生成し、`--check`による一致確認は成功した。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、`platformio.ini`の`default_envs`に従う`supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59068/327680バイト、Flashは1069065/1310720バイト。PlatformIOの既存キャッシュ・ロックファイルへの書込み権限を使用した。uroaの`npm.cmd run verify`も成功し、配信されたdevice-api.jsonのSHA-256は生成元と一致した。テスト・Upload・ブラウザー操作・実BLE／Wi-Fi・VMからの三角関数実行と実機の戻り値確認は行っていない。

## Pythonのtimeを経過時間へ変更（2026-11-10）

起点・精度・再実行とVMの分担は[DeviceNative::function_timeの仕様コメント](../lib/services/src/device_native.cpp)を参照する。APIのシグネチャは維持し、生成済みJSON・C++の`--check`は成功した。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -j 2`を実行し、`platformio.ini`の`default_envs`に従う`supermini_esp32s3`だけでコンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは59068/327680バイト、Flashは1063873/1310720バイト。PlatformIOの既存キャッシュ・ロックファイルへの書込み権限を使用した。テスト・Upload・実機での経過時間・再実行・sleep・デバッガー停止中の戻り値確認は行っていない。Web側は宣言コメントだけの変更で、今回の公開ビルドは行っていない。

## Pythonのtimeの初回実装（2026-11-10、経過時間への変更前）

UNIX時刻を返す初回実装の検証記録。ユーザー指定により既存のfloat32を維持し、device.pyiからJSON・C++を再生成した。現在の仕様は[DeviceNative::function_timeの仕様コメント](../lib/services/src/device_native.cpp)を参照する。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`を実行し、コンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは63136/327680バイト、Flashは1106853/3342336バイト。PlatformIOの既存キャッシュ・ロックファイルへの書込み権限を使用した。uroaの生成物の`--check`と`npm.cmd run verify`も成功し、配信されたdevice-api.jsonのSHA-256は生成元と一致した。テスト・Upload・ブラウザー操作・時計の設定と実機の戻り値確認は行っていない。

この初回ビルド完了後、ユーザーから今後は`app/diagram-control/platformio.ini`の`default_envs`だけをビルド確認する指定を受けた。以降は`platformio.exe run --project-dir app/diagram-control -j 2`を使い、`-e`で環境を固定・追加しない。

## SSD1306の白文字の再描画（2026-11-06）

同じ位置へ数値を繰り返し描くと古い字形が重なるため、白文字の背景設定を修正した。文字セル・空白・短い文字列へ更新する場合の消去、および黒・反転色の扱いは[uroa_display.hのprint()/setTextColor()仕様コメント](../lib/display/include/uroa_display.h)を参照する。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`を実行し、コンパイル・リンク・`firmware.bin`生成に成功した。直前のVMの既定精度変更を含む作業ツリーで、静的RAMは63136/327680バイト、Flashは1106613/3342336バイト。PlatformIOキャッシュへの書込み権限を使用した。テスト・Upload・SSD1306の実機表示確認は行っていない。

## Python浮動小数点数の既定精度（2026-11-06）

f文字列の既定精度を変更した。書式省略・明示指定・整数との分担は[bytecode_vm.cppのformatValue()仕様コメント](../../../runtime/vm/src/bytecode_vm.cpp)を参照する。

現行のビルド案内に合わせ、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`を実行し、コンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは63136/327680バイト、Flashは1106613/3342336バイト。PlatformIOキャッシュへの書込み権限を使用した。テスト・Upload・SSD1306とシリアルの実機表示確認は行っていない。

## Wi-Fiの結果Read応答のCORS重複（2026-11-06）

`controlValueHTTP()`と`respond()`によるCORSヘッダーの二重追加を修正した。成功・認証失敗・404・503の各経路の担当とOriginの寿命は[uroa_wifi.cppのCorsHeaders/controlValueHTTP()の仕様コメント](../lib/wifi/src/uroa_wifi.cpp)を参照する。対象は`/bytecode-result`と、同じ処理を共有する`/debug-result`・`/debug-event`・`/debug-data`。

ユーザー指定に従い、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`だけをビルドし、成功した。静的RAMは63136/327680バイト、Flashは1106597/3342336バイト。PlatformIOキャッシュへの書込み権限を使用した。テスト・Upload・ブラウザーからのPython Startと実Wi-Fi通信の再確認は行っていない。

## Wi-Fi設定情報取得時のBLEホストスタック消費（2026-11-06）

ユーザー報告の`nimble_host`スタックカナリー異常を、報告ELFハッシュ`55341021441d730e`と一致する手元のELFで解析した。`Configuration::onWrite()` → `WifiNetwork::configure()` → `jsonReply()` → ArduinoJson直列化 → String再確保の経路だった。認証ログは暗号化・MITM認証・ボンド成立を示しており、このクラッシュをペアリング不足として扱わない。

JSON作業領域・確保失敗・応答生成の修正は[uroa_wifi.cppのconfigure()/jsonReply()の仕様コメント](../lib/wifi/src/uroa_wifi.cpp)を参照する。ユーザー指定に従い、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`だけをビルドし、成功した。静的RAMは63136/327680バイト、Flashは1106561/3342336バイト。JSONのヒープ確保は静的RAM値に含まない。PlatformIOキャッシュへの書込み権限を使用した。テスト・Upload・Wi-Fi設定時の実機再確認は行っていない。

## BLE接続後のWi-Fi設定認証（2026-11-06）

認証開始と状態検査は[uroa_ble.cppの仕様コメント](../lib/ble/src/uroa_ble.cpp)、Not pairedの案内は[robot-wifi.ts](../../../web/diagram/ts/ble-wifi/robot-wifi.ts)を参照する。

ユーザー指定に従い、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`でビルドし、成功した。静的RAMは63136/327680バイト、Flashは1105365/3342336バイト。既存PlatformIOキャッシュへの書込み権限を使用した。テスト・uroaのビルド・Upload・WindowsでのペアリングとWi-Fi接続の実機確認は行っていない。

## Pythonの再開・ステップ操作（2026-11-06）

VMの停止点設定・再開・フレーム識別・ネイティブ再試行は[bytecode_vm.cpp](../../../runtime/vm/src/bytecode_vm.cpp)、停止IDの検証と要求受付はbytecode_debugger.cpp（当時の配置: `../app/diagram-control/src/bytecode_debugger.cpp`）、通信形式の正本はuroaの[debug-protocol.ts](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)を参照する。

この会話の指定に合わせ、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけを実行した。PlatformIOの既存キャッシュへの書込み権限を使用し、コンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは62832/327680バイト、Flashは1207325/1310720バイト。ステップ用PC表やVM・Snapshotの動的確保は静的RAMに含まない。

uroaの変更ソースは`noEmit`の静的型診断0件を確認した。テストは作成・実行していない。XIAO・SuperMini・Web公開ビルド、Upload、ブラウザー操作、実BLE／Wi-Fi、各ステップ・ブレークポイント優先・再帰・ループ・ネイティブ待機・Stop競合・同一要求の再送・最大長の実機動作と空きRAMは未確認。

## 基板固有番号付きの表示名（2026-11-06）

表示名の生成とBLE／Wi-Fiへの反映は[device_name.cppの仕様コメント](../app/diagram-control/src/device_name.cpp)を参照する。今後のビルド確認はユーザー指定により`xiao_esp32s3`を対象とし、テストは行わない。

リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e xiao_esp32s3 -j 2`を実行し、コンパイル・リンク・`firmware.bin`生成に成功した。静的RAMは62848/327680バイト、Flashは1104073/3342336バイト。指定変更前に実行した`esp32dev`も成功した。PlatformIOキャッシュへの書込み権限を使用した。テスト・Upload・Windowsやブラウザーでの表示確認は行っていない。

## 共通接続APIの名称整理（2026-11-06）

uroaの共通接続窓口は[device-connection.ts](../../../web/diagram/ts/ble-wifi/device-connection.ts)へ改名した。ESP32の仕様コメント・参照文書と共通プロトコルの表題、通信に依存しないPlotライブラリーの説明も対応させた。BLE固有のBleTransport・GATT・UUID・BLE設定処理は引き続き固有名で区別する。

ユーザー指定に従い、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけをビルドし、成功した。既存PlatformIOキャッシュへの書込み権限を使用した。静的RAMは62536/327680バイト、Flashは1205585/1310720バイト。uroaは成果物を出力しない静的型確認で46ソースの診断0件を確認した。テストと公開ビルドは実行していない。

XIAO・SuperMiniのビルド、Upload、ブラウザーの表示・保存／復元、実BLE／Wi-Fi・実機動作は未確認。作業中のVM・デバッガ変更を保持し、上記のビルドには現在の作業ツリーを使用した。

## Pythonブレークポイントと変数表示（2026-11-06）

停止Snapshotの文字列直列化は[bytecode_vm.cpp](../../../runtime/vm/src/bytecode_vm.cpp)、確保・配送はbytecode_debugger.cpp（当時の配置: `../app/diagram-control/src/bytecode_debugger.cpp`）、通信形式の正本はuroaの[debug-protocol.ts](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)。画面との接続は[PythonBlock](../../../web/diagram/ts/python/python-block.ts)、フレーム復元・値表示は[debugger-view.ts](../../../web/diagram/ts/python/debugger-view.ts)を参照する。

ユーザー指定に従い、リポジトリールートで`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけをビルドした。初回の既存キャッシュの書込み制限は、同じコマンドにキャッシュ・ロックファイルへの権限を付けた再実行で解消した。コンパイル・リンク・`firmware.bin`生成は成功し、静的RAMは62536/327680バイト、Flashは1205585/1310720バイト。

テストは作成・実行していない。XIAO・SuperMiniのビルド、Upload、ブラウザー操作、実BLE／Wi-Fi、ブレークポイント停止・フレーム選択・構造体・文字列の実機表示、最大Snapshotの通信時間と空きRAMは未確認。静的RAMにはSnapshot・文字列・VM等の動的確保を含まない。uroa側は変更ソースの成果物を出力しない静的型確認と差分確認だけで、公開ビルドは実行していない。

## プログラム・VM・デバッグ通信のBLE／Wi-Fi共通化（2026-11-05）

受信元の共通識別子はcontrol_session.h（当時の配置: `../app/diagram-control/include/control_session.h`）、結果配送はControlTransport（当時の配置: `../app/diagram-control/include/control_transport.h`）、受信・保持はBytecodeReceiver（当時の配置: `../app/diagram-control/src/bytecode_receiver.cpp`）、ブレークポイント・停止値はBytecodeDebugger（当時の配置: `../app/diagram-control/src/bytecode_debugger.cpp`）、実行元の照合は[main.cpp](../app/diagram-control/src/main.cpp)を参照する。バイト形式・Wi-Fiの認証と独立したRead窓口の正本はuroaの[bytecode-transfer.ts](../../../web/diagram/ts/ble-wifi/bytecode-transfer.ts)と[debug-protocol.ts](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)。

ユーザー指定に従い、テストは作成・実行せず、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけをビルドした。既存PlatformIOキャッシュへの書込み権限を使用し、コンパイル・リンク・`firmware.bin`生成は成功した。静的RAMは62536/327680バイト、Flashは1205173/1310720バイト。uroaの`npm.cmd run verify`も成功した。

XIAO・SuperMiniのビルド、Upload、ブラウザー操作、実BLE／Wi-Fi、署名検証・切断・切替・取消・期限超過・最大長での通信時間と空きRAM、VM停止・機器出力の実動作は未確認。静的RAM値にはプログラム・Snapshot・VM等の動的確保は含まれない。

## 機器一覧のWi-Fi対応（2026-11-05）

共通登録APIは[control-connection.tsのsendDeviceInfo()](../../../web/diagram/ts/ble-wifi/control-connection.ts)、Wi-Fiの認証・配送は[uroa_wifi.cppのdispatchControl()/controlHTTP()/socketEvent()](../lib/wifi/src/uroa_wifi.cpp)、機器一覧の検証・置換は[main.cppのreceiveDeviceInfo()/handleDeviceInfo()](../app/diagram-control/src/main.cpp)を参照する。

ユーザー指定に従い、テストは作成・実行せず、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけでビルドした。既存PlatformIOキャッシュへの書込み権限を使用し、最終ソースのコンパイル・リンク・`firmware.bin`生成は成功した。静的RAMは62232/327680バイト、Flashは1202117/1310720バイト。uroaの`npm.cmd run verify`も成功した。

XIAO・SuperMiniのビルド、Upload、ブラウザー操作、実BLE／Wi-Fi、空一覧・最大長・不正形式・認証エラー・切断・世代変更・STREAM再開の実動作は未確認。静的RAM値にはVM等の動的確保は含まれない。

## 通常指令・通知の共通層抽出（2026-11-05）

通常通信の共通窓口はcontrol_transport.h（当時の配置: `../app/diagram-control/include/control_transport.h`）、Wi-Fiの通知APIは[uroa_wifi.h](../lib/wifi/include/uroa_wifi.h)、Web側は[control-connection.ts](../../../web/diagram/ts/ble-wifi/control-connection.ts)を参照する。

ユーザー指定に従い、テストは作成・実行せず、リポジトリールートから`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけをビルドした。コンパイル・リンク・`firmware.bin`生成は成功し、静的RAMは62216/327680バイト、Flashは1201149/1310720バイト。初回はPlatformIOの既存ロックファイルへの書込み制限で停止し、キャッシュへの書込み権限を付けた再実行で完了した。Web側の`npm.cmd run verify`も成功した。

XIAO・SuperMiniのビルド、Upload、ブラウザー操作、実BLE／Wi-Fi、切替・切断・ACK期限超過・停止・センサー通知の実機動作は未確認。静的RAM値にはVM等の動的確保は含まれない。

## PythonデバッガのBLE通信（2026-11-05）

要求処理はbytecode_debugger.cpp（当時の配置: `../app/diagram-control/src/bytecode_debugger.cpp`）、停止・値の直列化は[bytecode_vm.cpp](../../../runtime/vm/src/bytecode_vm.cpp)、ワイヤー形式の正本とdiagram側の復号は[debug-protocol.ts](../../../web/diagram/ts/ble-wifi/debug-protocol.ts)を参照する。

ユーザー指定に従い、テストは作成・実行せず、`C:\Users\hamad\.platformio\penv\Scripts\platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`でビルドする。初回は既存PlatformIOキャッシュの書込み制限で停止し、同じコマンドにキャッシュの書込み権限を付けて再実行した。実BLE、通知欠落時の回復、最大件数・Snapshotでの通信時間と空きRAM、VM停止と機器出力、Upload、XIAO・SuperMiniのビルドは未確認。静的RAMの報告値には一覧・Snapshot等の動的確保は含まれない。

esp32devのコンパイル・リンク・`firmware.bin`生成は成功した。静的RAMは62208/327680バイト、Flashは1200889/1310720バイト。uroaの`npm.cmd run verify`、両リポジトリーの`git -c core.whitespace=cr-at-eol diff --check`、更新文書のローカルリンク確認も成功した。

## Pythonのsleep（2026-11-05）

待機APIとVMの接続は[function_sleepの仕様コメント](../lib/services/src/device_native.cpp)を参照する。uroa側の[device.pyi](../../../web/diagram/python/device.pyi)からJSON・C++スタブ・ABI指紋を再生成する。uroaルートで`python diagram/python/generate-device-api.py --check`を実行し、生成物が一致することを静的確認する。

従来のユーザー指定に従いテストは作成・実行せず、リポジトリールートの`platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`だけでコンパイル・リンク・バイナリー生成を確認する。実機へのUpload、待機時間・再開位置・Stop・切断・millisのラップ時の実動作、XIAO・SuperMiniのビルドは未確認。

生成物の`--check`とesp32devのビルドは成功した。静的RAMは61968/327680バイト、Flashは1196569/1310720バイト。VM等の動的確保は静的RAM値に含まれない。既存PlatformIOキャッシュへの書込み権限を使い、実機への書込みは行っていない。uroaの`npm.cmd run verify`と両リポジトリーの`git -c core.whitespace=cr-at-eol diff --check`も成功した。

## PythonBlockのVM開始・停止（2026-11-05）

uroaのPythonBlockに合わせてProtocolとdiagram-controlを変更した。開始・停止と受信完了の分担は[main.cppの仕様コメント](../app/diagram-control/src/main.cpp)、Web側は[python-block.ts](../../../web/diagram/ts/python/python-block.ts)を参照する。

リポジトリールートで`platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`を実行し、コンパイル・リンク・`firmware.bin`生成に成功した。初回は既存PlatformIOキャッシュの書込み制限で停止し、キャッシュへの権限を付けて再実行した。静的RAMは61952/327680バイト、Flashは1195937/1310720バイト。動的確保量は静的RAM値に含まれない。従来のユーザー指定に従いテストは作成・実行しない。XIAO・SuperMiniのビルド、Upload、実BLE、VMと機器の実機動作は未確認。

## SSD1306共有ライブラリー（2026-11-05）

`lib/display`を追加し、diagram-controlのPython `Display`から共通ドライバーを使う構成へ変更した。仕様は[uroa_display.h](../lib/display/include/uroa_display.h)、VMとの接続は[device_native.cpp](../lib/services/src/device_native.cpp)、使用例は[README](../lib/display/README.md)を参照する。

リポジトリールートで`platformio.exe run --project-dir app/diagram-control -e esp32dev -j 2`を実行する。ユーザー指定によりesp32devだけを対象とし、テストは作成・実行しない。PlatformIOの既存キャッシュとロックファイルへの書き込み権限を使用した。

コンパイル・リンク・`firmware.bin`生成に成功。静的RAMは61952/327680バイト、Flashは1195737/1310720バイト。表示バッファとVM等の動的確保は静的RAM値に含まれない。XIAO・SuperMiniのビルド、Upload、実I2C・SSD1306表示・VMの実機実行は未確認。

## Python機器スタブ（2026-11-05）

uroaルートの`python diagram/python/generate-device-api.py`でJSONとC++ヘッダー・実装を生成する。`--check`は3成果物の一致確認、`--json-only`は従来のJSONだけを生成する。生成と機器操作の仕様は[生成処理](../../../web/diagram/python/device_api_cpp.py)と[DeviceNativeの各メソッド](../lib/services/src/device_native.cpp)を参照する。

ユーザー指定により、`app/diagram-control`で`platformio.exe run -e esp32dev`だけを実行する。テストは作成・実行せず、XIAO・SuperMiniのビルド、Upload、実BLE・センサー・サーボ・表示器の実機確認は行わない。uroa側はPythonの生成処理と仕様コメントの変更で、TypeScriptの実行コードは変更しない。

最終ビルドは成功。静的RAMは61944/327680バイト、Flashは1194777/1310720バイト。生成プログラムの`--check`で3成果物の完全一致を確認した。両リポジトリーの`git diff --check`も成功。VM・受信バッファ・SSD1306表示バッファ等の動的確保は静的RAM値に含まれない。npmビルドとテストは行っていない。

## Python VMの構造体・ネイティブ呼出し（2026-11-04）

[VM](../../../runtime/vm/src/bytecode_vm.cpp)へversion=3の値スロット・呼出し規約とネイティブ登録APIを実装した。実行範囲・所有権・スタブの接続方法と未実装部分は同ファイル先頭コメントを参照する。

`app/diagram-control`から`platformio.exe run -e supermini_esp32s3 -e esp32dev -e xiao_esp32s3`でビルドする。ユーザー指定によりテストは作成・実行しない。Upload・実BLE・VMの実機実行は行わない。機器スタブ本体と生成登録表は今回の対象外。

最終ソースで3環境ともビルド成功。静的RAM/FlashはDevKitが61448/1174785バイト、XIAOが61784/1071981バイト、SuperMiniが57708/1028993バイト。動的スタック・大域変数・文字列・受信バッファの確保量は静的RAMに含まれない。差分の空白検査も成功した。uroa側は仕様コメントだけの変更で、npmビルドは実行していない。

## Pythonバイナリversion=3のBLE受信（2026-11-04）

diagram側の生成・送信に合わせ、受信器（当時の配置: `../app/diagram-control/src/bytecode_receiver.cpp`）の形式検証を更新した。VM本体は変更していない。対応範囲と実行前に必要な照合は受信器先頭コメントを参照する。

`app/diagram-control`から`platformio.exe run -e supermini_esp32s3 -e esp32dev -e xiao_esp32s3`でビルドする。ユーザー指定によりテストは作成・実行せず、Upload・実BLE通信・実機確認も行わない。uroa側のビルドは別途実施する。

3環境ともビルド成功。初回のユーザーキャッシュへの書込み制限は、権限を付けた再実行で解消した。uroaの`npm.cmd run verify`も成功した。VM本体とmain.cppの実行処理は変更していない。受信ACK・ABI互換性・VM実行をそれぞれ区別し、ビルドだけで動作確認済みとは扱わない。

## PythonサブセットVM（2026-11-03）

BytecodeVMを追加し、受信器の正常COMMIT後にloop()から開始する。24命令、int32・float32・None、四則・比較・分岐・関数フレーム・再帰を実装した。未初期化、型、スタック、深さ、0除算、整数オーバーフロー、非有限floatを実行時に検査する。1周128命令までとし、STOP・切断・通信期限切れで停止する。VMの結果・上限・状態は[仕様](../../../runtime/vm/src/bytecode_vm.cpp)を参照する。

ユーザー指定に従いDevKitの`esp32dev`だけを`platformio.exe run --project-dir app/diagram-control -e esp32dev -j 1`でビルドし、最終版が成功した。静的RAMは60608/327680バイト、Flashは1168593/1310720バイト。VMの動的スタック・大域変数・受信バッファは静的RAM使用量に含まれない。テスト、他ボードのビルド、Upload、実BLE・VMの実機実行は行っていない。

## 利用プロジェクトからの参照

ルートは共通ライブラリーと教材アプリをまとめる。PlatformIOの設定と実行コードは各`app/<教材>/`に置く。各アプリは必要な共通ライブラリーを参照する。

`app/<教材>/`からの相対参照例:

```ini
lib_deps =
    symlink://../../lib/protocol
    symlink://../../lib/imu
    symlink://../../lib/ble
    symlink://../../lib/plot
```

別リポジトリーの利用プロジェクトからは、そのプロジェクトを起点に相対パスを指定するか、`symlink://D:/usr/prj/esp32/lib/imu`などを指定する。`symlink://`は共通ソースを編集した結果を次のビルドに反映する。外部依存は各ライブラリーの`library.json`から導入する。

利用側ではVS Code + PlatformIOを使用し、対象環境を明示してビルド・書き込みする。書き込みはユーザーが指示した場合のみ行う。

```powershell
pio run --project-dir <利用プロジェクト> -e <対象環境>
pio run --project-dir <利用プロジェクト> -e <対象環境> -t upload
```

## 検証記録

2026-10-28: 6ライブラリーを参照する一時プロジェクトで、各ライブラリーのコンパイルと検証用ファームウェアのリンクを確認した。ビルド用の一時プロジェクトはこのリポジトリーへ含めず、倒立アプリも作成していない。

| 対象 | PlatformIO環境 | 結果 |
|---|---|---|
| ESP32 DevKit | `esp32dev` / `espressif32@6.10.0` / Arduino | 成功 |
| XIAO ESP32-S3 | `seeed_xiao_esp32s3` / `espressif32@6.10.0` / Arduino | 成功 |
| 配置・API | 6ライブラリーのヘッダーと実装、JSON、単純アクセサの除去、公開atomicの型 | 静的確認済み |
| 文書・書式 | リポジトリー内の文書リンク、clang-format | 確認済み |

検証用コードは公開状態の参照、`std::atomic`の型、コンストラクターの外部定義、Protocol・Plotなどを参照する。各ライブラリーの全操作や通信シーケンスを実行した試験ではない。ProtocolとPlotの実装はコメント・空白を除いて元のコードと一致することも確認した。

検証環境では、既存PlatformIOキャッシュへの書き込み権限が必要だった。また、XIAO側の長いSDK参照パスによってコンパイラーの子プロセス起動が失敗したため、検証用に既存パッケージディレクトリーへの短いジャンクションを作り、`PLATFORMIO_PACKAGES_DIR`をそのパスに指定して再実行した。並列数は2とした。ライブラリーのコードや依存バージョンを変更せずに解消し、リポジトリーに環境固有のパッケージパスは固定していない。

コンパイルとリンクの成功は、実機への書き込み、BLE/Wi-Fiの実通信、I2C機器・サーボの動作確認を意味しない。


## diagram-control（2026-10-28）

アプリの[操作・配線](../app/diagram-control/README.md)と[通信形式](../app/diagram-control/docs/protocol.md)を参照する。リポジトリールートから次を実行する。

```powershell
pio run --project-dir app/diagram-control -e esp32dev
pio run --project-dir app/diagram-control -e xiao_esp32s3
```

作成したアプリと共通ライブラリーを一時作業フォルダーに同じ相対配置で置き、PlatformIOでコンパイル、リンク、サイズ確認、`firmware.bin`生成を確認した。PlatformIOは`espressif32@6.10.0`、Arduinoフレームワークを使用した。

| 環境 | 結果 | RAM | Flash |
|---|---|---|---|
| `esp32dev` | SUCCESS | 58,968 / 327,680 bytes | 1,154,573 / 1,310,720 bytes |
| `xiao_esp32s3` | SUCCESS | 59,304 / 327,680 bytes | 1,054,245 / 3,342,336 bytes |

検証環境では、既存PlatformIOキャッシュへの書き込み権限と、前述の短いパッケージ参照パスを使用した。並列数は4。検証用のパスをリポジトリーの設定へ固定せず、生成物も移行先へ含めていない。

以下は静的に確認した。

- diagramの6種のUUIDおよび教材用共通設定との一致。
- 2基板の選択、共通ライブラリーの相対参照、`.h`と`.cpp`の配置、新しい公開状態APIの使用。
- コード書式、文書リンク、共通ライブラリーのコードを変更していないこと。
- 指令はloop()で処理し、STOPを優先すること、現在の通信経路・接続世代を照合すること、サーボ自動ARMを行わないことをソースで確認した。

起動、サーボの移動・停止、IMU通知、BLE/Wi-Fi切り替え、NVSの引継ぎ、カメラJPEG、Android・ブラウザーとの実通信は未確認。ハードウェアを模擬して実行する試験も行っていない。今回、実機への書き込みは実施していない。


## 角度／速度モード（2026-10-28）

Servo・Protocolを0.3.0へ更新し、diagram-controlでmoveAngle()とsetSpeed()を使い分ける。角度用opcode 1/2を維持して速度用opcode 8/9を追加し、Status bit4とcode=7でモードを区別する。旧C++のarm()/move()は互換窓口として残す。

| 環境 | 結果 | RAM | Flash |
|---|---|---|---|
| esp32dev | SUCCESS | 59,192 / 327,680 bytes | 1,155,997 / 1,310,720 bytes |
| xiao_esp32s3 | SUCCESS | 59,528 / 327,680 bytes | 1,055,593 / 3,342,336 bytes |

同じ相対配置の検証用プロジェクトでespressif32@6.10.0を使い、コンパイル・リンク・バイナリー生成を確認した。既存ビルドキャッシュと短いパッケージ参照を利用した。コード書式・ヘッダーの分離とプロトコルの定義を静的確認した。

uroa側はnpm.cmd run verifyと模擬BLEのサーボテスト12件が成功。新しい速度操作・切り替え・取消・旧JSONと既存角度操作を確認した。実機のI2Cを模擬実行した試験、書き込み、実BLE/Wi-Fi・サーボの中立/方向/実速度/停止は未確認。

## diagram-controlのSuperMini対応（2026-10-28）

`supermini_esp32s3`環境を追加した。SDA=GPIO8・SCL=GPIO9、Flash 4MB・DIO・USB CDC、PSRAM未使用。既定環境のXIAOは変更せず、SuperMiniを使う場合は環境を明示する。配線とBuild・Upload・Monitor手順は[アプリREADME](../app/diagram-control/README.md)を参照する。

同じ相対配置の一時作業フォルダーでビルドし、3環境ともコンパイル・リンク・サイズ確認・バイナリー生成に成功した。

| 環境 | 結果 | 時間 | RAM | Flash |
|---|---|---|---|---|
| esp32dev | SUCCESS | 220.13秒 | 59,192 / 327,680 bytes | 1,155,997 / 1,310,720 bytes |
| xiao_esp32s3 | SUCCESS | 222.83秒 | 59,528 / 327,680 bytes | 1,055,593 / 3,342,336 bytes |
| supermini_esp32s3 | SUCCESS | 238.67秒 | 55,452 / 327,680 bytes | 1,012,721 / 1,310,720 bytes |

SuperMiniは4MB Flash用のパーティションでアプリ領域1,310,720 bytesに収まった。3基板のSDA/SCL分岐も静的アサートを使ってコンパイル確認した。今回、外部依存を含む3環境の再ビルドで合計11分21秒かかった。コード書式・文書リンクを確認し、共通ライブラリーとアプリの制御処理は変更していない。

実機への書き込み・起動・USB CDC・BLE/Wi-Fi・サーボ・IMUは未確認。ビルド成功から実機の動作確認済みとは扱わない。


## カレントフォルダーからビルド・Upload

[bin/build.ps1](../bin/build.ps1)は、実行時のカレントフォルダーの`platformio.ini`を使う。`pio run --target upload`を1回実行し、ビルドに成功すると書き込む。失敗時はPlatformIOの終了コードを返す。

```powershell
cd D:\usr\prj\esp32\app\diagram-control
D:\usr\prj\esp32\bin\build.ps1
# 環境とポートを明示する場合
D:\usr\prj\esp32\bin\build.ps1 -Environment supermini_esp32s3 -Port COM5
```

引数を省略すると環境は`default_envs`に従う。`default_envs`がない場合はPlatformIOの標準動作で全環境が対象になる。ポートは`upload_port`などのPlatformIO設定に従い、未指定なら自動検出する。COM5は例であり、実際の接続先に合わせる。このスクリプトはMonitorを起動しない。

PATH上の`pio`または`platformio`を探し、見つからなければ`%USERPROFILE%\.platformio\penv\Scripts\platformio.exe`を使う。


## カレントフォルダーからシリアルモニターを開く

[bin/serial.ps1](../bin/serial.ps1)は、カレントフォルダーで`pio device monitor --project-dir <カレントフォルダー>`を実行する。

```powershell
cd D:\usr\prj\esp32\app\diagram-control
D:\usr\prj\esp32\bin\serial.ps1
# 必要に応じて環境とポートを指定する
D:\usr\prj\esp32\bin\serial.ps1 -Environment supermini_esp32s3 -Port COM5
```

ポート引数を省略すると`monitor_port`の設定を使い、その設定もなければPlatformIOが自動検出する。複数のボードを接続して目的のポートが選ばれない場合は`-Port`を指定する。通信速度、DTR、RTSなどは選択された環境の`platformio.ini`設定を使う。環境を省略した場合もPlatformIOの既定環境選択に従う。

終了は`Ctrl+C`。Uploadする前にモニターを終了してポートを解放する。PlatformIOの探索方法は`build.ps1`と共通で、実行ファイルの配置場所がPATHになくても標準の仮想環境から起動できる。

参照: [PlatformIOのシリアルモニター](https://docs.platformio.org/en/latest/core/userguide/device/cmd_monitor.html)。

## 超音波距離の混在Telemetry（2026-11-01）

DeviceInfo順にIMU（13バイト）と距離（種別2・mm単位uint16・3バイト）を連結する送信処理を追加した。未測定・失敗は0xFFFF。距離だけのSTREAMではIMUを要求しない。HC-SR04の同期測定は専用タスクで行い、各処理後に既定100ms待機して、要求世代付きの最新1件キューでloop()へ結果を渡す。diagram側は変更していない。

リポジトリールートから`pio run --project-dir app/diagram-control -e esp32dev -j 2`でコンパイル・リンク・firmware.bin生成を確認した。実行には既存PlatformIOキャッシュとリポジトリーへの書き込み権限を使用した。

| 対象 | 結果 |
|---|---|
| `esp32dev` / `board = esp32doit-devkit-v1` / `espressif32@6.10.0` | SUCCESS、197.42秒 |
| 静的RAM | 59,592 / 327,680 bytes |
| アプリFlash | 1,161,253 / 1,310,720 bytes |
| ソース書式・差分・Protocol JSON・変更文書のローカルリンク | 確認済み |

ユーザー指定によりテストは作成・実行していない。Upload、GPIO配線、実距離測定、測定タスクの実行タイミング、STOPの応答時間、BLE/Wi-Fiの実通信、合意MTU、diagramでの受信は未確認。今回XIAO・SuperMini向けの再ビルドは実施していない。ビルド成功はこれらの実動作を示すものではない。
