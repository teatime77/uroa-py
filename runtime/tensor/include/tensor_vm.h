/**
 * @file tensor_vm.h
 * @brief VMの配列と、自動生成するCPU用数値カーネルを接続する宣言。
 */
#pragma once
#include "bytecode_vm.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace uroa::tensor {
    /**
     * @brief カーネルに渡す配列の入出力区分。
     */
    enum class VmTensorAccess : uint8_t {
        Input, ///< 既存の要素を読み、書き換えない。
        Output ///< 全要素を上書きする。代入済みの中間要素は同じ呼出し中に読める。
    };

    /**
     * @brief 同期呼出し中だけ有効な、VM所有のfloat32配列の借用領域。
     * @details VMの配列は物理的に1次元とし、多次元の添字は生成側で行優先へ平坦化する。
     * 論理的なスカラーshape=[]も、VM上では長さ1の配列にする。
     * この領域はTensor::valuesと共有・コピーせず、カーネルへ直接渡す。
     * カーネルはポインターを保存せず、確保・GC・VM再入・非同期処理を行わない。
     */
    struct VmTensorBuffer {
        const float *data; ///< 読取り先。所有者はVM。呼出し終了後は使用禁止。
        float *output; ///< Outputの書込み先。Inputではnull。配列長・所有権は変更しない。
        uint32_t elements; ///< 要素数。バイト数ではない。生成時に確定した長さと一致する。
    };

    /**
     * @brief 生成したカーネルの配列引数1個の契約。
     */
    struct VmTensorArgument {
        VmTensorAccess access; ///< 生成器が設定する入出力区分。登録中は変更しない。
        uint32_t elements; ///< 固定の要素数。1以上INT32_MAX以下。スカラーは1。
    };

    /**
     * @brief 事前確保した配列だけを使うCPU用カーネルの呼出し形式。
     * @param buffers 型・長さ・共有関係を検査済みの配列。引数順に並ぶ。
     * @param count buffersの個数。
     * @return 成功時None。計算側が報告する失敗時はVMのエラー番号。
     * @details 要素の有限性は一律に検査せず、既存の数値カーネルと同様にNaN・Infも格納できる。
     * 例外はVMの外へ伝播させず、VmTensorRuntime::invokeでNativeFailureへ変換する。
     */
    using VmTensorKernelFunction = BytecodeVM::Error (*)(const VmTensorBuffer *buffers, uint16_t count);

    /**
     * @brief 非0のIDと生成したカーネルの対応。
     */
    struct VmTensorKernel {
        uint16_t id; ///< 生成器が割り当てるID。集合内で一意。登録表はIDの昇順。
        const VmTensorArgument *arguments; ///< count個の不変の引数宣言。生成した翻訳単位が所有する。
        uint16_t count; ///< 配列引数の個数。launchの先頭のnは含まない。
        VmTensorKernelFunction invoke; ///< 生成した関数のアドレス。登録中は常に有効。
    };

    /**
     * @brief 同じ生成結果に属するCPUカーネルの不変の登録表。
     * @details web/diagram/ts/python/tensor/tensor-vm.tsのTensorVmCppArtifactに対応する。
     * WindowsまたはColabのホストへ静的リンクし、動的ライブラリーの読込みやJITは行わない。
     */
    struct VmTensorKernelSet {
        const uint8_t *hash; ///< 計算本体とID・引数区分・要素数のSHA-256。32バイト。埋込むハッシュ定義自体は計算対象外。
        const VmTensorKernel *kernels; ///< count個の生成済みカーネル。集合の所有者が生存中ずっと保持する。
        uint16_t count; ///< カーネル数。順伝播・損失・逆伝播を同じ集合に含める。
    };

    /**
     * @brief 1個のVMに対して、CPU用カーネルの登録と配列の受渡しを行う。
     * @details コンストラクターで引数記述用の領域を確保し、invoke中に確保しない。
     * 数値配列はすべてVMが所有し、このクラスは数値データのコピーやGC参照を保持しない。
     * VMと登録集合はこのオブジェクトより長く生存させる。VM停止中にbindTensorRuntime(nullptr)で
     * 登録を解除してから破棄する。VMの停止・再開始で借用ポインターを持ち越さない。
     * 既存ブラウザーKernelApiと、version 7の実行の挙動を維持する。
     */
    class VmTensorRuntime {
    public:
        /**
         * @brief 登録先VMと不変のカーネル集合を借用し、引数記述用の領域を確保する。
         * @param vm 登録先のVM。
         * @param kernels 生成したC++翻訳単位が所有する登録集合。
         * @details 不正なID順・重複・null関数・形状はstd::invalid_argument、確保失敗はstd::bad_alloc。
         * ハッシュと表の参照、およびnを含む引数数がVMの上限以内であることもここで検査する。
         * 実際のVMへの登録と実行は行わない。
         */
        VmTensorRuntime(BytecodeVM &vm, const VmTensorKernelSet &kernels);

        BytecodeVM &vm; ///< 登録先。参照先の変更は禁止。invokeはこのVMの値だけを扱う。
        const VmTensorKernelSet &kernels; ///< 生成集合の借用。登録中は表・ハッシュ・関数を変更しない。

        /**
         * @brief カーネルIDから配列引数数を取得する。
         * @param id 呼出すカーネルの非0 ID。
         * @return 登録済みならnを除く引数数、未登録ならUINT16_MAX。
         */
        uint16_t argumentCount(uint16_t id) const;

        /**
         * @brief VMの配列を検査し、登録したCPUカーネルを同期実行する。
         * @param id 呼出すカーネルの非0 ID。
         * @param arguments n、配列引数の順のVM値。呼出し終了までVMのスタックに保持する。
         * @param count nを含む値の個数。
         * @return 成功時None、引数不一致時Operand、配列不一致時ArrayShape、未登録時NativeUnavailable。
         * @details 初期版のnは1固定。カーネル内部が固定形状の1バッチを計算する。
         * 配列の参照・dtype=float32・rank=1・固定要素数をここで一度検査する。
         * Input同士の同一配列は許すが、Outputを含む引数の同一配列はOperandとする。
         * 配列の検査がすべて成功した後だけ計算する。計算失敗時は出力内容を保証しない。
         * 例外はNativeFailureへ変換する。成功・失敗のどちらでも借用ポインターを消して戻る。
         */
        BytecodeVM::Error invoke(uint16_t id, const BytecodeVM::Value *arguments, uint16_t count);

    private:
        std::vector<VmTensorBuffer> buffers_; ///< 最大の引数数だけ構築時に確保する記述領域。要素は同期中だけ有効。
    };
}
