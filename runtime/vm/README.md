# UroaVm

ESP32・ブラウザーのWasm・ColabのLinuxホストが共有するVM・ヒープ・バイトコード形式・NumPy処理と、device.pyiから生成したnative APIを置く。宣言はinclude、実装はsrc。

通信処理を含めず、[services](../../platforms/esp32/lib/services/README.md)が保持するプログラムを借用する。ブラウザー用ビルドは[build.py](../../platforms/browser/build.py)から同じソースを参照する。VMの実装範囲は[bytecode_vm.h](include/bytecode_vm.h)と各cppの仕様コメントを参照する。

ESP32とColabのversion 7全体検証は[bytecode_validation.h](include/bytecode_validation.h)を使う。従来のProgramServiceの検証を移したもので、転送フレームや機器への依存を持たない。Colabのホストとビルドは[platforms/colab](../../platforms/colab/README.md)に置き、VM本体のコピーは管理しない。
