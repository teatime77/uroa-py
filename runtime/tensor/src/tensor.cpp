/**
 * @file tensor.cpp
 * @brief 自動生成する層が所有するCPU配列の確保。
 */
#include "tensor.h"
#include <limits>
#include <stdexcept>

namespace uroa::tensor {
    /**
     * @brief 要素数とバイト数の範囲を確認して固定形状の配列を確保する。
     * @param shape 各軸の大きさ。空ならスカラー1要素。
     */
    Tensor::Tensor(const std::vector<std::size_t> &shape) : shape(shape) {
        std::size_t count = 1;
        for (const std::size_t dimension : shape) {
            if (dimension == 0 || count > std::numeric_limits<std::size_t>::max() / dimension) {
                throw std::invalid_argument("Invalid tensor shape");
            }
            count *= dimension;
        }
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(float) || count > values.max_size()) {
            throw std::invalid_argument("Tensor is too large");
        }
        values.assign(count, 0.0f);
    }
}
