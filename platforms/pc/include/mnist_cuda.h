/**
 * @file mnist_cuda.h
 * @brief 既存のMNISTデータと生成CUDAカーネルによる学習・推論の入口の宣言。
 */
#pragma once

#include "mnist.h"
#include "tensor_cuda.h"

namespace uroa::pc {
    /**
     * @brief 同じ数式・配列配置から生成したCUDAでMNISTを学習し、テスト推論結果を保存する。
     * @details kernels.cpuKernelsと初期化専用のprogram.binで既存VMを初期化する。
     * VMをHaltedのまま保持し、ホストで初期化した重み・バイアスを一度だけGPUへ転送する。
     * バッチごとに画像・one-hot教師値・B/Nまたは0の損失係数を転送し、
     * forward・loss・backward・updateSgdを同じCUDAストリームで実行する。
     * 各バッチの平均損失だけをdownloadして実件数で重み付き集計し、epochの平均損失を得る。
     * 重み・中間値・勾配はGPUに残す。
     * テストはforwardと予測値のdownloadだけを使い、重み更新は行わない。
     * データ分割・正規化・初期化・乱数種・末尾バッチ・結果JSON形式は既存MNISTの契約に合わせる。
     * 例外・CUDAエラーは標準エラーへ表示して非0で終了し、成功した場合だけresult.jsonを保存する。
     * GPU接続を破棄してからVMをstopし、CPU接続を解除する。通常のCPU入口は変更しない。
     * @param api 初期化用バイトコードの解析に一致するABI指紋。
     * @param kernels CPU初期化用集合も含む、同じ生成結果のCUDA登録表。
     * @param layout 同じモデルのフィールド位置・形状・カーネルID。
     * @param options 既存MNISTと同じデータ保存先・学習率・epoch・乱数種・使用件数。
     * @param deviceIndex 使用するCUDAデバイス番号。既定は0。
     * @return 正常終了は0、環境・読込み・GPU計算・保存の失敗は1。
     */
    int runMnistCudaProgram(const BytecodeVM::NativeApi &api, const CudaTensorKernelSet &kernels,
        const MnistModelLayout &layout, const MnistTrainingOptions &options, int deviceIndex = 0);
}
