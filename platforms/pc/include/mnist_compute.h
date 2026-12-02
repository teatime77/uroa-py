/**
 * @file mnist_compute.h
 * @brief CPUとCUDAでデータ処理・評価を共用する、バッチ計算だけの接続点。
 */
#pragma once

#include "mnist.h"
#include <functional>
#include <memory>

namespace uroa::pc {
    /**
     * @brief 共通ループがVMへ設定したバッチを計算し、必要な結果をVMへ戻す。
     * @details 実データの分割・初期化・シャッフル・末尾バッチ・JSONを両実装で一致させるために使う。
     * CPU側にCUDAヘッダー・ライブラリーへの依存を加えず、実装済みの二つの計算経路を接続する。
     * 計算オブジェクトはモデル初期化後に作り、VMをstopする前に破棄する。
     */
    class MnistBatchCompute {
        public:
        /**
         * @brief 計算側が保持する領域と接続を解放する。
         */
        virtual ~MnistBatchCompute();
        /**
         * @brief 入力・教師値・損失係数を使い、順伝播・損失・逆伝播・SGDを実行する。
         * @param learningRate 平均済み勾配へ掛ける学習率。
         * @return 重み更新前のバッチ平均損失。計算失敗は例外。
         */
        virtual float trainBatch(float learningRate) = 0;
        /**
         * @brief 入力を使って順伝播だけを実行し、予測値をVM配列へ戻す。
         */
        virtual void predictBatch() = 0;
    };

    /**
     * @brief パラメーター初期化済みVMへ、反復計算用オブジェクトを接続する。
     * @param vm 共通ループが所有し、計算オブジェクトより長く生存するVM。
     * @param layout 同じ生成結果の配列配置。
     * @return 計算オブジェクト。空のfactoryを渡した場合は既存CPU計算を使う。
     */
    using MnistComputeFactory = std::function<std::unique_ptr<MnistBatchCompute>(BytecodeVM &vm,
        const MnistModelLayout &layout)>;

    /**
     * @brief データ入力・初期化・反復・評価・結果保存をCPUとCUDAで共用する。
     * @param api 初期化コードのABIに一致する登録表。
     * @param kernels 初期化とCPU比較用の生成集合。
     * @param layout モデル配置。
     * @param options データと学習条件。
     * @param createCompute 反復計算の接続。空なら既存CPU経路。
     * @return 正常終了は0、失敗は診断を表示して1。
     */
    int runMnistTraining(const BytecodeVM::NativeApi &api, const tensor::VmTensorKernelSet &kernels,
        const MnistModelLayout &layout, const MnistTrainingOptions &options, const MnistComputeFactory &createCompute);
}
