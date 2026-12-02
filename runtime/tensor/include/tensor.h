/**
 * @file tensor.h
 * @brief 自動生成する層のC++コードが使う、共通CPU配列の宣言。
 */
#pragma once
#include <cstddef>
#include <vector>

namespace uroa::tensor {
    /**
     * @brief 固定形状のfloat32配列を所有する。
     * @details 行優先で最後の軸が連続する。shapeが空ならスカラー1要素。
     * モデル固有の配列とforward・loss・backwardは、Pythonの層定義から生成する。
     * 生成の契約はweb/diagram/ts/python/tensor/tensor-compiler.tsのCppKernelGeneratorを参照する。
     * この配列はVMのヒープ・GPUとは共有しない。確保の実装はsrc/tensor.cppに置く。
     */
    class Tensor {
    public:
        /**
         * @brief 指定した形状の配列を確保し、全要素を0で初期化する。
         * @param shape 各軸が正の整数の形状。空配列はスカラー。
         * @details 形状配列を複製し、構築後は変更しない。
         * 要素数・バイト数・vectorの容量上限を超える形状はstd::invalid_argument、
         * 実メモリーの確保失敗はstd::bad_allocとして呼出し元へ伝える。
         */
        explicit Tensor(const std::vector<std::size_t> &shape);

        const std::vector<std::size_t> shape; ///< 固定形状。外部から変更しない。
        std::vector<float> values; ///< 呼出し元または生成カーネルが要素を書き換える。長さは変更しない。
    };
}
