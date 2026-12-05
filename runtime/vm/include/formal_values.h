/**
 * @file formal_values.h
 * @brief Pythonの1-Bで共通BytecodeVMに接続する、単一所有の値操作。
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "bytecode_vm.h"

/**
 * @brief 単一所有の値・コンテナ・検査付き演算。別のVMやGCは作らない。
 * @details FormalScalar/FormalOwnedは既存のbytecode version 7/8へ符号化しない。1-C以降の検査・生成の接続は別段階。
 * 型情報と要素/フィールド型表はVMの所有本体より長く保持する。stop後は外部へ渡したValueも失効する。
 */
namespace FormalValues {
    /**
     * @brief 実行時の値の型。数値は既存バイトコードのタグや命令番号として使用しない。
     */
    enum class Kind : uint8_t {
        None,
        Bool,
        Int32,
        Int64,
        Uint8,
        Uint32,
        Uint64,
        Float32,
        Float64,
        String,
        Bytes,
        List,
        Option,
        Object,
        WeakRef,
        ObjectID
    };

    /**
     * @brief 検証済みの型情報。VMへ渡すプログラムと同じ寿命で保持する。
     */
    struct Type {
        Kind kind; ///< 値の型。intはInt32、floatはFloat32に対応する。
        const Type *element; ///< List・Option・WeakRef・ObjectIDの対象型。その他はnullptr。
        uint16_t classId; ///< Objectの場合のクラス型表への参照。その他では使わない。
        const Type *fields = nullptr; ///< Objectの宣言順のフィールド型。要素型を含め生成元が検証した表。
        uint32_t fieldCount = 0; ///< fieldsの要素数。旧GC本体の型表とは共有しない。
    };

    /**
     * @brief 確保・更新の成功前に検査する上限。ホストのメモリ・スタックに合わせて設定する。
     * @details 所有木の深さは1〜64に制限し、確保だけでなく置換・要素追加後の深さにも適用する。
     * 破棄は反復処理、cloneはこの上限内の再帰処理。関数呼出しの深さとは区別する。
     */
    struct Limits {
        size_t maxOwnedBytes; ///< 実行中の所有本体の合計バイト数。サイズ計算のオーバーフローも検査する。
        size_t maxContainerLength; ///< str・bytesのバイト数、listの要素数の上限。
        uint32_t maxOwnedDepth; ///< 所有部分木の深さの上限。借用やWeakRefの辺は数えない。
    };

    /**
     * @brief 1-Bの値操作の失敗理由。既存命令・VMのErrorへの接続は後段で行う。
     */
    enum class Error : uint8_t {
        None,
        Type,
        Uninitialized,
        Moved,
        Range,
        Overflow,
        DivisionByZero,
        NonFinite,
        Capacity,
        Memory,
        InvalidUtf8,
        EmptyOption,
        EmptyList,
        Ownership
    };

    /**
     * @brief 検査付き二項演算。and/orの短絡評価はコンパイラの制御構造で扱う。
     */
    enum class BinaryOperation : uint8_t {
        Add,
        Subtract,
        Multiply,
        Divide,
        FloorDivide,
        Remainder,
        Power,
        ShiftLeft,
        ShiftRight,
        BitAnd,
        BitOr,
        BitXor,
        Equal,
        NotEqual,
        Less,
        LessEqual,
        Greater,
        GreaterEqual
    };

    /**
     * @brief 単項演算。boolと整数は暗黙に相互変換しない。
     */
    enum class UnaryOperation : uint8_t {
        Positive,
        Negative,
        LogicalNot,
        BitNot
    };

    /**
     * @brief ファイル・通信の固定長整数に明示するバイト順。
     */
    enum class ByteOrder : uint8_t {
        LittleEndian,
        BigEndian
    };

    /**
     * @brief 同期呼出し中に共通VMの所有値を操作する。
     * @details Value・本体の所有者はBytecodeVM。Operationsは別のヒープ・参照カウント・実行ループを持たない。
     * boolを返す関数はtrueで成功・error=None、falseでerrorを設定する。失敗時は入力・出力を変更しない。
     * 新しい値を返すresultは空の根の所有スロットを要求し、入力と出力の重複は禁止する。
     * OptionはCopyな内容でも独立した本体を持ち、copyで複製してスコープ終了時にdropする。
     * move等の入出力はコンパイラが一意の所有スロットとして検査し、借用中の操作の可否は1-Cで追加する。
     * ポインタ・内部参照をPythonへ公開せず、呼出し外へ持ち越さない。1-Dのストア・弱参照解決は提供しない。
     */
    class Operations {
        public:
        const Limits limits; ///< このVM実行に適用する上限。実行中は変更しない。

        /**
         * @brief VMを借りて操作する。VMはこのオブジェクトより長く生存する。
         * @param vm 所有する本体とValueを管理する共通VM。
         * @param limits ホストが検証した容量・長さ・深さの上限。
         */
        Operations(BytecodeVM &vm, const Limits &limits);

        /**
         * @brief boolを構築する。
         * @param value 真偽値。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool makeBool(bool value, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 符号付き整数を幅と範囲を検査して構築する。Numberを経由しない値を受け取る。
         * @param type 対象の整数型。
         * @param value 構築する整数。
         * @param result 空の出力スロット。
         * @param error 型・範囲等の失敗理由。
         * @return 成功ならtrue。
         */
        bool makeSigned(const Type &type, int64_t value, BytecodeVM::Value &result, Error &error);

        /**
         * @brief uint64の上限まで正確に受け取り、幅と符号の範囲を検査する。
         * @param type 対象の整数型。
         * @param value 構築する整数。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool makeUnsigned(const Type &type, uint64_t value, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 指定幅の浮動小数点値を構築し、変換結果のNaN・Infを拒否する。
         * @param type Float32またはFloat64。
         * @param value 入力値。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool makeFloat(const Type &type, double value, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 数値の明示変換。幅・符号・有限性を検査し、暗黙の危険な変換に使わない。
         * @param type 変換先の数値型。
         * @param source 元の数値。変更しない。
         * @param result 空の出力スロット。
         * @param error 失敗理由。整数化は小数部を拒否し、float32化は丸めて有限性を検査する。
         * @return 成功ならtrue。
         */
        bool convert(const Type &type, const BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 二項演算を型・範囲・ゼロ除算を検査して行う。文字列の比較も扱う。
         * @param operation 演算の種類。
         * @param left 左の値。
         * @param right 右の値。
         * @param result 空の出力スロット。
         * @param error 失敗理由。負数の床除算・剰余はPythonサブセットの規則に従う。
         * @details 整数同士のべき乗は非負の指数だけを許す。シフト数は0以上かつ型のビット幅未満。
         * @return 成功ならtrue。
         */
        bool binary(BinaryOperation operation, const BytecodeVM::Value &left, const BytecodeVM::Value &right,
            BytecodeVM::Value &result, Error &error);

        /**
         * @brief 単項演算を範囲検査付きで行う。
         * @param operation 演算の種類。
         * @param source 入力値。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool unary(UnaryOperation operation, const BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief Noneまたは空のOptionを構築する。
         * @param type NoneまたはOption型。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool makeNone(const Type &type, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 型の一致する所有値をSomeへ移す。失敗時はsourceの所有権を維持する。
         * @param type Option型。
         * @param source 移す値。成功時は使用不可になる。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool makeSome(const Type &type, BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief ゼロ初期化したbytesまたは空のlistを確保する。
         * @param type BytesまたはList型。
         * @param length bytesのバイト数。listの初期長は0だけを許す。
         * @param result 空の出力スロット。
         * @param error 容量・サイズ計算・確保等の失敗理由。
         * @return 成功ならtrue。
         */
        bool makeBuffer(const Type &type, size_t length, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 固定フィールドを未初期化として持つ、構築中の所有オブジェクトを確保する。
         * @param type Object型。フィールド配置は検証済みのクラス型表から取得する。
         * @param result 空の出力スロット。成功後は__init__の処理だけへ渡す。
         * @param error 型・容量・深さ・確保等の失敗理由。
         * @return 成功ならtrue。構築途中のselfは外へ公開しない。
         */
        bool makeObject(const Type &type, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 構築中の空のフィールドを初期化する。既存フィールドの上書きはreplaceElementを使う。
         * @param object 構築中の所有オブジェクト。
         * @param field 初期化する固定フィールド番号。
         * @param value 型の一致する新しい所有値。成功時にフィールドへ移す。
         * @param error 型・深さ等の失敗理由。失敗時は全ての入力を維持する。
         * @return 成功ならtrue。構築失敗時は初期化済みの子だけをdropの対象にする。
         */
        bool initializeField(BytecodeVM::Value &object, uint32_t field, BytecodeVM::Value &value, Error &error);

        /**
         * @brief UTF-8を検証して所有するstrを構築する。不正な入力を置換して受理しない。
         * @param data 同期呼出し中だけ借りる入力。
         * @param length 入力バイト数。
         * @param result 空の出力スロット。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool makeText(const uint8_t *data, size_t length, BytecodeVM::Value &result, Error &error);

        /**
         * @brief strを連結し、独立した所有バッファを生成する。
         * @param left 左のstr。
         * @param right 右のstr。
         * @param result 空の出力スロット。
         * @param error サイズ計算・容量・確保等の失敗理由。
         * @return 成功ならtrue。
         */
        bool concatText(const BytecodeVM::Value &left, const BytecodeVM::Value &right,
            BytecodeVM::Value &result, Error &error);

        /**
         * @brief strとUTF-8のbytesを相互変換する。結果のバッファは独立して所有する。
         * @param source strまたはbytes。
         * @param result 空の出力スロット。strならbytesへ、bytesならstrへ変換する。
         * @param error 型・不正UTF-8・容量・確保等の失敗理由。
         * @return 成功ならtrue。
         */
        bool convertUtf8(const BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief lenを求める。strはUnicodeスカラー値数、bytes/listは要素数。
         * @param source 対象値。
         * @param length 成功時の長さ。失敗時は変更しない。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool length(const BytecodeVM::Value &source, size_t &length, Error &error);

        /**
         * @brief str/bytesのバイト数を求める。文字数とは区別する。
         * @param source 対象値。
         * @param length 成功時のバイト数。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool byteLength(const BytecodeVM::Value &source, size_t &length, Error &error);

        /**
         * @brief コピー可能な値だけをコピーする。所有するクラス・バッファを共有しない。
         * @param source 入力値。
         * @param result 空の出力スロット。
         * @param error 所有型等の失敗理由。識別子のコピーは対象の寿命を延長しない。
         * @return 成功ならtrue。
         */
        bool copy(const BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 本体を複製せずに所有スロットを移す。失敗時は両スロットを維持する。
         * @param source 成功時に使用不可にする移動元。
         * @param result 空の移動先。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool move(BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 所有部分木を独立して複製する。WeakRef/ObjectIDは識別子としてコピーする。
         * @param source 変更しない元の値。弱参照の参照先を複製・自動張り替えしない。
         * @param result 空の出力スロット。失敗時は部分構築した本体も破棄して空のまま。
         * @param error 型・深さ・容量・確保等の失敗理由。
         * @return 成功ならtrue。
         */
        bool clone(const BytecodeVM::Value &source, BytecodeVM::Value &result, Error &error);

        /**
         * @brief 所有部分木を解放し、valueを使用不可にする。GCを待って論理的な生存を延長しない。
         * @param value 有効な借用がない所有スロット。未初期化スロットを無条件に渡さない。
         * @details ホストで検証した深さの上限を守り、破棄中の確保・ユーザーデストラクタ呼出しは行わない。
         * 1-Dでストアを接続する際は関連ハンドルも失効させる。弱参照の辺をたどって本体を破棄しない。
         */
        void drop(BytecodeVM::Value &value);

        /**
         * @brief 所有値を置換し、親を未初期化にせず古い値をpreviousへ移す。
         * @param target 置換先。
         * @param replacement 成功時に移す新しい値。
         * @param previous 空のスロット。成功時に古い値を所有する。
         * @param error 型・深さ等の失敗理由。失敗時は三つとも変更しない。
         * @return 成功ならtrue。
         */
        bool replace(BytecodeVM::Value &target, BytecodeVM::Value &replacement,
            BytecodeVM::Value &previous, Error &error);

        /**
         * @brief クラスのフィールドまたはlist/bytesの要素をコピーする。所有型の要素は拒否する。
         * @param source 対象のコンテナ。
         * @param index フィールド番号または要素添字。負の添字の補正はlist/bytesだけ。
         * @param result 空の出力スロット。
         * @param error 型・境界等の失敗理由。
         * @return 成功ならtrue。
         */
        bool copyElement(const BytecodeVM::Value &source, int64_t index, BytecodeVM::Value &result, Error &error);

        /**
         * @brief フィールドまたは要素の所有値を置換し、古い値を所有して返す。
         * @param target 更新するコンテナ。
         * @param index フィールド番号または要素添字。
         * @param replacement 移す値。失敗時は維持する。
         * @param previous 古い値を受け取る空のスロット。
         * @param error 型・境界・深さ等の失敗理由。失敗時はコンテナも変更しない。
         * @return 成功ならtrue。
         */
        bool replaceElement(BytecodeVM::Value &target, int64_t index, BytecodeVM::Value &replacement,
            BytecodeVM::Value &previous, Error &error);

        /**
         * @brief listへ値を所有して追加する。確保失敗時はlistとvalueを維持する。
         * @param list 対象のlist。
         * @param value 移す値。成功時は使用不可。
         * @param error 型・容量・深さ・確保等の失敗理由。
         * @return 成功ならtrue。
         */
        bool append(BytecodeVM::Value &list, BytecodeVM::Value &value, Error &error);

        /**
         * @brief listの末尾から所有値を取り出す。
         * @param list 対象のlist。
         * @param result 空の出力スロット。
         * @param error 空のlist等の失敗理由。失敗時はlistを維持する。
         * @return 成功ならtrue。
         */
        bool pop(BytecodeVM::Value &list, BytecodeVM::Value &result, Error &error);

        /**
         * @brief Optionの内容の有無を調べる。所有権を移さない。
         * @param option 対象のOption。
         * @param result 成功時の真偽値。
         * @param error 型等の失敗理由。
         * @return 成功ならtrue。
         */
        bool isSome(const BytecodeVM::Value &option, bool &result, Error &error);

        /**
         * @brief Option全体を移して返し、元をNoneにする。元がNoneならNoneを返す。
         * @param option 元のOption。
         * @param result 空の出力スロット。元と同じOption型。
         * @param error 失敗理由。
         * @return 成功ならtrue。
         */
        bool takeOption(BytecodeVM::Value &option, BytecodeVM::Value &result, Error &error);

        /**
         * @brief Someの内容Tを移して返し、元をNoneにする。未検査の内容の直接読取りに使わない。
         * @param option Someであることを検査したOption。
         * @param result 空の出力スロット。結果はT。
         * @param error None等の失敗理由。失敗時は元を維持する。
         * @return 成功ならtrue。
         */
        bool takeSome(BytecodeVM::Value &option, BytecodeVM::Value &result, Error &error);

        /**
         * @brief bytesの長さを変更する。増えた部分はゼロ初期化する。
         * @param bytes 対象のbytes。有効な要素借用がないことを要求する。
         * @param length 新しいバイト数。
         * @param error 失敗理由。失敗時は長さ・内容を維持する。
         * @return 成功ならtrue。
         */
        bool resizeBytes(BytecodeVM::Value &bytes, size_t length, Error &error);

        /**
         * @brief bytesの範囲をコピーする。全境界を先に検査し、同一本体の重なりも扱う。
         * @param source コピー元。
         * @param sourceOffset 元のバイト位置。
         * @param target コピー先。
         * @param targetOffset 先のバイト位置。
         * @param length コピーするバイト数。
         * @param error 失敗理由。失敗時は内容を変更しない。
         * @return 成功ならtrue。
         */
        bool copyBytes(const BytecodeVM::Value &source, size_t sourceOffset, BytecodeVM::Value &target,
            size_t targetOffset, size_t length, Error &error);

        /**
         * @brief bytesから固定長整数を読む。C++の本体表現を直接復元しない。
         * @param bytes コピー元。
         * @param offset バイト位置。
         * @param type 整数の幅と符号。
         * @param order 明示したバイト順。
         * @param result 空の出力スロット。
         * @param error 型・境界等の失敗理由。
         * @return 成功ならtrue。
         */
        bool readInteger(const BytecodeVM::Value &bytes, size_t offset, const Type &type, ByteOrder order,
            BytecodeVM::Value &result, Error &error);

        /**
         * @brief 固定長整数をbytesへ書く。全範囲・値域を先に検査する。
         * @param bytes 更新するbytes。
         * @param offset バイト位置。
         * @param type 書き込む幅と符号。
         * @param order 明示したバイト順。
         * @param value 書き込む整数。暗黙の幅の切捨てをしない。
         * @param error 型・値域・境界等の失敗理由。失敗時は内容を変更しない。
         * @return 成功ならtrue。
         */
        bool writeInteger(BytecodeVM::Value &bytes, size_t offset, const Type &type, ByteOrder order,
            const BytecodeVM::Value &value, Error &error);

        private:
        friend class BorrowOperations;
        BytecodeVM &vm_; ///< 本体とスロットを所有する既存の共通VM。Operationsは所有しない。
    };
}
