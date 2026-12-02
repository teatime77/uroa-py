/**
 * @file bytecode_validation.h
 * @brief 通信方式に依存しないversion 7イメージ全体の構造検証。
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace BytecodeFormat {
    /**
     * @brief イメージの構造と検証用メモリーの確保結果。
     */
    enum class Validation {
        Ok,
        Invalid,
        Memory
    };

    /**
     * @brief ヘッダー・型表・文字列・関数・命令と参照先を全件検証する。
     * @param data 検証中は不変のイメージ。バンドルや転送フレームは含めない。
     * @param length イメージの全長。
     * @param allowKernels trueならversion 8を検証する。既定は従来どおりversion 7だけ。
     * @return 不正な構造と検証領域の確保失敗を区別する。
     * @details ESP32のProgramServiceから移した同じ検証。ABI表との一致はVMが開始・呼出し時に検査する。
     * CPU用のstartTensorはallowKernels=trueでversion 8を検証し、集合の照合をVM側で追加する。
     * 既存のversion 7受信器とColabの通常入口は、引数を省略して従来どおり検証する。
     */
    Validation validateImage(const uint8_t *data, size_t length, bool allowKernels = false);
}
