/**
 * @file formal_borrows.h
 * @brief Formalの1-Cで共通VMへ接続する、非所有の借用ビューと同期アクセスの宣言。
 */
#pragma once
#include "formal_values.h"

namespace FormalValues {
    /**
     * @brief 読取り借用と排他的な可変借用。既存VMの値タグ・命令番号には使用しない。
     */
    enum class BorrowKind : uint8_t {
        Shared,
        Mutable
    };

    /**
     * @brief 元の所有スロットまたはbytesの一要素を指す、非所有のビュー。
     * @details 所有者、再借用元、ガードの寿命と競合はformal-stage-1c.d.tsの検査・操作表で保証する。
     * 本体を保持・複製せず、GC・参照カウント・弱参照・別のVMを導入しない。
     * コピーは許さず、複数の読取り借用も明示したbegin/reborrowで個別に開始する。
     * ポインターは信頼されたC++接続だけが扱い、Pythonの値として公開・保存しない。
     * 現段階は宣言のみ。BytecodeVM::Valueの形式や実行ループへはまだ接続しない。
     */
    class BorrowView {
        public:
        /**
         * @brief 未開始のビューを作る。所有本体は確保しない。
         */
        BorrowView();

        /**
         * @brief 借用の有効範囲を迂回するコピーを禁止する。
         * @param other コピー元。
         */
        BorrowView(const BorrowView &other) = delete;

        /**
         * @brief コピー代入による別名の増加を禁止する。
         * @param other コピー元。
         * @return 代入先。
         */
        BorrowView &operator=(const BorrowView &other) = delete;

        private:
        friend class BorrowOperations;
        BorrowKind kind_; ///< 開始時の権限。SharedをMutableへ昇格しない。
        BytecodeVM::Value *value_; ///< VMが保持する値スロット。bytesの要素ビューではnullptr。
        uint8_t *byte_; ///< bytesの要素。値スロットのビューではnullptr。両方nullptrなら未開始・終了済み。
    };

    /**
     * @brief 検査済みの借用を、1-BのOperationsへ同期的に接続する操作の宣言。
     * @details 競合・親の停止・ガード寿命はコンパイラーが検査し、別の実行時借用表は作らない。
     * 対象と全てのビューはvaluesと同じVMに属し、ownerのdrop/stopや配置変更前に借用を終了する。
     * resultには未開始・終了済みのビューを渡し、親と同じビューを出力に使わない。
     * falseの場合は入力・出力を変更せずErrorを設定し、trueの場合はError::Noneを設定する。
     * 実装時にOperationsの型・境界・容量検査を再利用し、OSロック・ストア解決は追加しない。
     */
    class BorrowOperations {
        public:
        /**
         * @brief 同じ共通VMの値操作を借りる。
         * @param values このオブジェクトと全てのビューより長く生存する1-Bの値操作。
         */
        BorrowOperations(Operations &values);

        /**
         * @brief 所有スロットから読取りまたは可変の借用を開始する。
         * @param source 生存・初期化済みのVMスロット。所有権は移さない。
         * @param kind コンパイラーが検査した権限。
         * @param result 未開始のビュー。
         * @param error 型・未初期化・移動済み等の失敗理由。
         * @return 成功ならtrue。
         * @details sourceがC++上で可変でも、Shared経由の更新は公開しない。
         */
        bool beginBorrow(BytecodeVM::Value &source, BorrowKind kind, BorrowView &result, Error &error);

        /**
         * @brief 同じ対象へ、親の寿命と権限を越えない短い再借用を作る。
         * @param parent 有効な借用元。
         * @param kind 子の権限。SharedからMutableへの昇格は禁止。
         * @param result 未開始の子ビュー。
         * @param error 権限・未開始等の失敗理由。
         * @return 成功ならtrue。
         * @details 親がMutableなら子の間は通常アクセスを停止し、子の終了後に再開する。
         */
        bool reborrow(BorrowView &parent, BorrowKind kind, BorrowView &result, Error &error);

        /**
         * @brief 固定フィールド・list/bytes要素・Someの内容への短い再借用を作る。
         * @param parent 対象コンテナの有効な借用。
         * @param index Objectはフィールド番号、Optionは0、list/bytesは添字。負数補正はlist/bytesだけ。
         * @param kind 親を越えない子の権限。
         * @param result 未開始の子ビュー。
         * @param error 型・境界・None・権限等の失敗理由。
         * @return 成功ならtrue。
         * @details Someの検査はコンパイラーでも行う。子の間は親の再配置・置換・takeを禁止する。
         */
        bool borrowElement(BorrowView &parent, int64_t index, BorrowKind kind, BorrowView &result, Error &error);

        /**
         * @brief ビューを失効させる。所有者・対象部分木・ガードは解放しない。
         * @param view 有効な借用。終了済みも許し、分岐・失敗時の条件付き終了に使える。
         * @details 子を先に終了する。return/break/continue/失敗でも呼び、所有者のdropより先に行う。
         */
        void endBorrow(BorrowView &view);

        /**
         * @brief 借用先のCopyな値を独立した出力へコピーする。
         * @param source 有効で、停止されていない借用。
         * @param result 空の所有スロット。bytesの要素ならuint8を返す。
         * @param error 型・失効・確保等の失敗理由。
         * @return 成功ならtrue。
         * @details 所有クラス・バッファの共有は認めない。CopyなOptionも独立した本体を持つ。
         */
        bool copy(const BorrowView &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 借用先の所有部分木を明示的に複製する。
         * @param source 有効な読取りまたは可変の借用。
         * @param result 空の所有スロット。
         * @param error 型・深さ・容量・確保等の失敗理由。
         * @return 成功ならtrue。
         * @details 識別子のコピー規則はOperations::cloneと同じ。元とビューは変更しない。
         */
        bool clone(const BorrowView &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 可変借用先を置換し、古い値を所有して返す。
         * @param target 有効な可変借用。子の借用がないことを事前に検査する。
         * @param replacement 型の一致する、新しい所有値またはCopy値。成功時に移す。
         * @param previous 空の所有スロット。成功時に古い値を受け取る。
         * @param error 権限・型・所有権・深さ等の失敗理由。
         * @return 成功ならtrue。
         * @details 失敗時は全入力を保持する。関数内で作った値を呼出し元へ格納してよい。
         */
        bool replace(BorrowView &target, BytecodeVM::Value &replacement, BytecodeVM::Value &previous, Error &error);

        /**
         * @brief 既存のOperationsへ渡す読取り参照を同期処理中だけ取得する。
         * @param source 有効で、停止されていない値スロットのビュー。
         * @param result 成功時のC++内部参照。Pythonへ返さず、同期操作を越えて保持しない。
         * @param error 失効等の失敗理由。bytes要素は値スロットを持たないためType。
         * @return 成功ならtrue。
         * @details len・UTF-8変換等はこの参照で既存の操作を利用する。要素の数値読取りはcopyを使う。
         */
        bool readValue(const BorrowView &source, const BytecodeVM::Value *&result, Error &error);

        /**
         * @brief 既存のコンテナ操作へ渡す可変参照を同期処理中だけ取得する。
         * @param target 有効で、停止されていない可変の値スロットのビュー。
         * @param result 成功時のC++内部参照。Pythonへ公開せず、同期操作を越えて保持しない。
         * @param error 権限・失効等の失敗理由。bytes要素はType。
         * @return 成功ならtrue。
         * @details append/pop/take/resize等の可否は操作ごとにコンパイラーで検査する。
         * 借用先そのものからのmove/dropは行わず、所有値の取出しはreplace/pop/takeを使う。
         */
        bool writeValue(BorrowView &target, BytecodeVM::Value *&result, Error &error);

        private:
        Operations &values_; ///< 同じVMの所有値操作。別の本体一覧・ヒープは持たない。
    };
}
