# 共通C++ランタイムの作業案内

[C++規約](../docs/coding-style.md)と[配置](../docs/project-layout.md)に従う。VM・Protocolは共有し、Arduino・ESP32の機器操作・通信タスクへの依存をここへ追加しない。機器操作はplatforms側から既存のnative APIを接続する。

VMの形式・API・メモリー所有の仕様はソースコメントを正本とする。生成device API・Protocolの変更はwebの生成元を直し、生成器で更新する。ブラウザー用の__EMSCRIPTEN__分岐とESP32用の挙動を保持し、将来のOS対応を先取りして新しい抽象層を作らない。
