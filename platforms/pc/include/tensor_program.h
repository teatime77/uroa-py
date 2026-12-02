/**
 * @file tensor_program.h
 * @brief PCの子プロセスで共有VMと生成CPUカーネルを実行するAPI。
 */
#pragma once

#include "bytecode_vm.h"
#include "tensor_vm.h"
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace uroa::pc {
    /**
     * @brief 結果として取得するモデル内のfloat32配列。TS側のTensorVmResultFieldに対応する。
     */
    struct TensorResultField {
        uint32_t fieldIndex; ///< モデル本体のValueスロット番号。生成元の型解析が設定する。
        std::string name; ///< 元の出力名または微分対象名。勾配では対象ごとに一意。
        std::vector<uint32_t> shape; ///< 行優先の論理形状。空なら要素数1のスカラー。
    };

    /**
     * @brief 1モデルの結果配置。生成したmain.cppが同じ解析から設定する。
     */
    struct TensorResultLayout {
        uint32_t modelGlobalSlot; ///< モデルを保持する大域スロット番号。
        uint16_t modelClassId; ///< モデル本体の非0の型ID。
        uint32_t modelFieldCount; ///< モデル本体のValueスロット総数。
        TensorResultField output; ///< バッチ先頭軸を含む層出力。
        TensorResultField loss; ///< 長さ1の平均損失配列。shapeは空。
        std::vector<TensorResultField> gradients; ///< 微分対象名に対応する勾配配列。
    };

    /**
     * @brief VMの停止後も保持できる数値配列のコピー。
     */
    struct TensorArrayResult {
        std::vector<uint32_t> shape; ///< 元の論理形状。
        std::vector<float> values; ///< 行優先の全要素。VMの借用ポインターは保持しない。
    };

    /**
     * @brief 微分対象名と勾配値。
     */
    struct TensorGradientResult {
        std::string name; ///< 結果JSONのgradientsに使用するキー。
        TensorArrayResult tensor; ///< 自動生成された逆伝播が計算した勾配。
    };

    /**
     * @brief 後続の結果取得で使用する、1バッチの数値結果と失敗位置。
     * @remarks 現在のrunTensorProgramは数値結果を取得せず、この型はまだ使用しない。
     */
    struct TensorRunResult {
        TensorArrayResult output; ///< 正常終了時だけ設定する層出力。
        float loss; ///< 正常終了時だけ設定する有限の平均損失。
        std::vector<TensorGradientResult> gradients; ///< 正常終了時だけ設定する全勾配。
        uint32_t errorPc; ///< 失敗時のVM命令位置。開始前の失敗と正常終了は0。
    };

    /**
     * @brief 新しいVMでversion 8のプログラムを同期実行する。
     * @details NativeApiとVmTensorRuntimeを登録してstartTensorし、tickを繰り返す。
     * Haltedだけを正常終了とする。学習データの転送と数値結果の取得・出力は行わない。
     * 成否にかかわらずstopしてCPU接続を解除する。VM・接続・数値領域は関数内で所有する。
     * 数式・逆伝播・バッファをホスト側へ再実装しない。生成Pythonが配列確保と呼出し順を持つ。
     * @param image 呼出し終了まで不変のバイトコード。
     * @param length バイトコードのバイト数。
     * @param api 解析時のABIに一致する登録表。printの出力先は呼出し元が標準エラーにする。
     * @param kernels 同じ生成で得たC++カーネル集合。呼出し終了まで保持する。
     * @param errorPc 実行中の失敗時のVM命令位置。開始前の失敗と正常終了は0。
     * @return 成功時None。VMの失敗はそのエラー、確保失敗はMemory、不正な集合はOperand。
     * @details 未対応の一時停止やホスト例外はNativeFailure。例外を呼出し元へ持ち出さない。
     */
    BytecodeVM::Error runTensorProgram(const uint8_t *image, size_t length, const BytecodeVM::NativeApi &api,
        const tensor::VmTensorKernelSet &kernels, uint32_t &errorPc);

    /**
     * @brief 成功した実行結果をCLIのoutput・loss・gradients形式のJSONで書き出す。
     * @remarks 結果出力は後続作業とし、この関数は宣言のみ。現在の実行経路からは呼ばない。
     * @details shapeとvaluesを省略せず、名前はUTF-8を保ってJSONエスケープする。
     * float32が復元できる精度を使う。診断や進捗はこのストリームへ混在させない。
     * @param output 結果だけを書き込むストリーム。
     * @param result 後続で実装する結果取得処理が設定する正常終了時の数値結果。
     * @return 全体の書込みに成功したらtrue。
     */
    bool writeTensorRunResult(std::ostream &output, const TensorRunResult &result);
}
