/**
 * @file mnist.h
 * @brief MNISTとVM所有の配列を、生成CPUカーネルによる学習・推論へ接続する。
 */
#pragma once

#include "tensor_program.h"

namespace uroa::pc {
    /**
     * @brief 同じ生成集合のカーネルIDと、モデル内の配列引数の順序。
     */
    struct MnistKernelCall {
        uint16_t id; ///< 生成集合に登録された非0のID。
        std::vector<uint32_t> fields; ///< n=1を除く配列のValueフィールド番号。
    };

    /**
     * @brief 更新する共有パラメーターと、自動微分で生成した勾配。
     */
    struct MnistParameter {
        TensorResultField value; ///< 重み行列またはバイアス。
        TensorResultField gradient; ///< valueと同じ形状の勾配。
    };

    /**
     * @brief TypeScriptの型解析と数式IRから生成する、固定バッチのMNISTモデルの配置。
     */
    struct MnistModelLayout {
        uint32_t modelGlobalSlot; ///< モデル参照を保持する大域スロット。
        uint16_t modelClassId; ///< モデルの本体型ID。
        uint32_t modelFieldCount; ///< 本体のValueフィールド総数。
        uint32_t batchSize; ///< 生成時に固定したバッチ件数。
        TensorResultField input; ///< [batchSize, 784]の入力。
        TensorResultField output; ///< [batchSize, 10]の予測値。
        TensorResultField target; ///< [batchSize, 10]のone-hot教師値。
        TensorResultField sampleWeights; ///< [batchSize]の損失係数。有効行はB/N、空き行は0。
        TensorResultField loss; ///< バッチ平均損失の長さ1の配列。
        MnistKernelCall forward; ///< 自動生成した順伝播。
        MnistKernelCall lossCall; ///< 自動生成した損失計算。
        MnistKernelCall backward; ///< 自動生成した逆伝播。
        std::vector<MnistParameter> parameters; ///< SGDで更新する共有パラメーターだけの一覧。
    };

    /**
     * @brief PC側のMNIST学習条件。生成したmain.cppが設定する。
     */
    struct MnistTrainingOptions {
        std::string dataDirectory; ///< 展開済みIDXのディレクトリー。UTF-8。
        uint32_t epochs; ///< 学習データを反復する回数。1以上。
        float learningRate; ///< SGDの学習率。正の有限値。
        uint32_t seed; ///< 重み初期化と学習側のシャッフルの乱数種。
        uint32_t trainingLimit; ///< 学習用の先頭から使う件数。0なら全件。
        uint32_t testLimit; ///< テスト用の先頭から使う件数。0なら全件。
    };

    /**
     * @brief program.binとMNISTを読み、学習後のモデルでテスト推論しresult.jsonを保存する。
     * @details VMで配列を確保した後は、同じVMと配列を学習・推論の全期間保持する。
     * ホストはデータ転送・シャッフル・SGD・評価を担当し、数式の評価はVmTensorRuntimeを通じて
     * 生成カーネルへ渡す。順伝播・逆伝播の数式はホストへ手書きしない。
     * 学習用だけで重みを更新し、テスト用は順伝播のみ。有効行の損失係数をB/Nにすることで、
     * 固定バッチの末尾の空き行を損失・勾配から除き、実件数Nの平均を計算する。
     * result.jsonには件数・学習条件・epochごとの平均損失・テスト正解率・全予測を保存する。
     * @param api 生成元の解析に一致するABI指紋。初期化コードはnative APIを呼ばない。
     * @param kernels 同じ生成結果のCPUカーネル集合。
     * @param layout 型解析から生成したモデルと引数の対応。
     * @param options データ保存先と学習・評価条件。
     * @return 正常終了は0。読込み・学習・推論・保存の失敗は診断を表示して1。
     */
    int runMnistProgram(const BytecodeVM::NativeApi &api, const tensor::VmTensorKernelSet &kernels,
        const MnistModelLayout &layout, const MnistTrainingOptions &options);
}
