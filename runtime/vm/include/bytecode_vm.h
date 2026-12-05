/**
 * @file bytecode_vm.h
 * @brief Pythonの値スロットVM。呼出し・所有権の規約はbytecode_vm.cppの各処理を参照。
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <memory>
#include "bytecode_heap.h"

namespace FormalValues {
    struct Body;
    class Operations;
}

namespace uroa::tensor {
    /**
     * @brief CPUカーネルとの同期接続。宣言の正本はruntime/tensor/include/tensor_vm.h。
     */
    class VmTensorRuntime;
}

/**
 * @brief loop()だけが操作するVM。機器の実装は外部のNativeApiから接続する。
 */
class BytecodeVM {
    public:
    /**
     * @brief Formal用の残った所有本体も解放する。既存native APIのresetはstopの契約に従う。
     */
    ~BytecodeVM();
    static constexpr uint32_t MaxStack = 1024; ///< 管理領域・引数・局所・一時値の上限。
    static constexpr uint32_t MaxGlobals = 1024; ///< 大域変数・コンパイラー一時値のスロット上限。
    static constexpr uint32_t MaxFrames = 64; ///< 同時ユーザー関数呼出し上限。
    static constexpr uint32_t MaxStrings = 64; ///< 動的文字列の同時保持上限。
    static constexpr uint32_t MaxStringLength = 1024; ///< 整形・連結結果の最大UTF-8バイト長。
    static constexpr size_t MaxHeapBytes =
        128 * 1024; ///< GC本体と管理ヘッダーの合計上限。物理的な確保成功は保証しない。
    /**
     * @brief 実行状態。従来の番号0〜4を維持する。
     */
    enum class State : uint8_t {
        Idle,
        Running,
        Halted,
        Stopped,
        Error,
        Paused ///< 5: ブレークポイント／ステップの次の命令を未実行のまま値と機器ハンドルを保持する。
    };
    /**
     * @brief 一時停止からの実行方法。通信の10〜13に対応する。
     */
    enum class DebugAction : uint8_t {
        Continue,
        Over,
        In,
        Out
    };
    /**
     * @brief 実行エラー。0〜13は従来通り。errorPcが失敗命令を示す。
     */
    enum class Error : uint8_t {
        None,
        Format,
        Memory,
        Limit,
        StackUnderflow,
        StackOverflow,
        FrameOverflow,
        Operand,
        Uninitialized,
        Type,
        DivisionByZero,
        IntegerOverflow,
        NonFinite,
        Return,
        NativeUnavailable, ///< 14: スタブ未登録、またはIDがない。
        AbiMismatch, ///< 15: バイトコードと登録表のAPIハッシュが違う。
        NativeFailure, ///< 16: スタブが報告する機器エラー等。
        StringLimit, ///< 17: 動的文字列数・長さの上限。
        StringFormat, ///< 18: 未対応・不正な数値書式。
        NativePending, ///< 19: スタブからVMへの待機通知。Error状態にはせず、次のtickで再試行する。
        ArrayIndex, ///< 20: 軸数・整数添字・負の添字補正後の範囲が不正。
        ArrayShape, ///< 21: shape・次元数・要素数・バイト数が不正。
        ArrayOption, ///< 22: 未対応のdtype・order・device・like。
        NoneAccess ///< 23: Noneを対象とする属性・メソッド・配列操作。
    };
    /**
     * @brief スロット型。管理用のReturnPc/SavedBpはPythonに公開しない。
     */
    enum class Type : uint8_t {
        Uninitialized,
        Integer,
        Float,
        None,
        ReturnPc,
        SavedBp,
        String,
        Object,
        HeapReference, ///< 8: GC本体参照。SnapshotではclassIdだけを送る。
        FormalScalar, ///< 9: 1-Bの独立したスカラー。classIdはFormalValues::Kind。
        FormalOwned, ///< 10: GCで探索しない単一所有本体。formal_values.cppだけが移転・破棄する。
        Moved ///< 11: Formal用の移動済みスロット。既存wire形式へ出力しない。
    };

    /**
     * @brief 1個の値。record・ユーザー本体・ndarrayはポインター1個を保持する。
     */
    struct Value {
        Type type = Type::Uninitialized; ///< 未初期化・数値・管理値・文字列・機器・GC本体を区別する。
        uint16_t classId = 0; ///< Object/HeapReferenceの型ID、FormalScalarのKind。ほかの型では使用しない。
        union {
            int32_t integer = 0; ///< Integerの符号付き32bit整数値。初期値は0。
            float real; ///< Floatの単精度値。演算と外部呼出しでは有限性も検査する。
            uint32_t address; ///< 管理値・文字列ID・機器ハンドル。C++ポインターではない。
            BytecodeHeap::Block *reference; ///< HeapReferenceだけが使うGCヘッダーへのポインター。整数から復元しない。
            int64_t signedInteger; ///< FormalScalarの符号付き整数。
            uint64_t unsignedInteger; ///< FormalScalarの符号なし整数・bool。
            double doubleReal; ///< FormalScalarのfloat32/float64。float32は丸めた値を格納する。
            FormalValues::Body *owned; ///< FormalOwnedの単一所有本体。通常VMの参照コピー経路へ渡さない。
        };
    };

    /**
     * @brief 不変の配列情報。数値配列は本体先頭、object配列はValue要素列の直後に置く。
     * @details 数値データはこの情報の直後。object要素は本体先頭のValue列をGCでたどる。
     * VMが設定し、確保後は形状・dtype・要素数を変更しない。数値の生データを参照として走査しない。
     * ブラウザの数値カーネルは、float32要素へNaN・Infもそのまま書き戻す。
     */
    struct Array {
        /**
         * @brief 配列の要素型。型表の既存の番号と一致させる。
         */
        enum Dtype : uint8_t {
            Float32 = 1, ///< 単精度浮動小数点。
            UInt8 = 2, ///< 8bit符号なし整数。
            Object = 3 ///< VMの参照値。
        };

        uint32_t shape[4]{}; ///< 軸長。未使用軸は0。各軸はint32の非負範囲。
        uint32_t elements = 0; ///< 全軸長の積。0長の軸があれば0。
        uint8_t rank = 0; ///< 次元数1～4。
        uint8_t dtype = 0; ///< Dtypeの要素型。allocateArray()が設定する。
        uint16_t reserved = 0; ///< 常に0。データをfloat境界へ整列する。

        /**
         * @brief 添字を検査し、C順の要素位置へ変換する。
         * @param indices 軸ごとの整数添字。
         * @param count 添字の個数。rankと一致させる。
         * @param offset 成功時の要素単位の位置。
         * @return 全軸の添字が範囲内ならtrue。
         * @details 負の添字は軸長を一度加えて補正する。shapeと要素数は確保時に検証済み。
         */
        bool getOffset(const Value *indices, uint8_t count, uint32_t &offset) const;
    };

    /**
     * @brief スタブ呼出し領域。arguments/resultsは同期コールバック中だけ有効。
     * @details コールバック中はGCを行わない。構築を完了して結果をVMへ返し、GC対象のValue・本体・
     * 内部領域への参照をcontext・静的変数・別タスク・待機状態へ持ち越さない。VM再入は禁止。
     */
    struct NativeCall {
        BytecodeVM &vm; ///< 文字列参照・GC本体確保に使用。GC対象の参照をC++側へ持ち越さず、VMへ返す。VM再入は禁止。
        const Value *arguments; ///< self、明示引数の順。recordも1個のGC参照。
        Value *results; ///< 必ずresultSlots個すべてを設定する。Noneも1個返す。
        uint16_t argumentSlots; ///< selfと明示引数の入力スロット数。各値は1スロット。
        uint16_t resultSlots; ///< 戻り値の出力スロット数。Noneも参照も1個を使う。
        void *context; ///< 登録元が所有する機器管理状態。
        uint16_t nativeId; ///< VMが呼出しIDを設定する。動的RPC登録表の配送用で、バイナリ形式には含めない。
    };
    /**
     * @brief 単一nativeIdとスタブ・入出力スロット幅の対応。
     */
    struct NativeEntry {
        uint16_t id; ///< API定義の全呼出しで共有する非0のnativeId。登録表では昇順に並べる。
        uint16_t argumentSlots; ///< selfと明示引数の入力スロット数。各値は1スロット。
        uint16_t resultSlots; ///< 戻り値の出力スロット数。Noneも参照も1個を使う。
        Error (*invoke)(NativeCall &call); ///< 同期実行。成功時Error::None。
    };
    /**
     * @brief 自動生成する登録表。表・ハッシュ・contextは登録中ずっと有効に保つ。
     */
    struct NativeApi {
        const uint8_t *abiHash; ///< JSONのabiHashを復号した32バイト。
        const NativeEntry *entries; ///< 非0のID昇順、重複なし。
        size_t count; ///< entries内の登録件数。bindNativeApi()が上限と並び順を検証する。
        void *context; ///< 登録元が所有し、スタブとresetへ渡す機器管理状態。VMは解放しない。
        void (*reset)(void *context); ///< 任意。stop/再開始/登録変更時に機器ハンドルを解放する。
    };

    State state = State::Idle; ///< 外部は参照のみ。以下の診断情報はVMが更新する。
#ifdef __EMSCRIPTEN__
    /**
     * @brief ブラウザの計算用Wasmへ同期接続する専用表。呼出し中は引数をVMが根として保持する。
     */
    struct KernelApi {
        const uint8_t *hash; ///< 登録済み集合のSHA-256。
        uint16_t (*argumentCount)(uint16_t id); ///< 未登録ならUINT16_MAX。nを除くVM引数数。
        Error (*invoke)(BytecodeVM &vm, uint16_t id, const Value *arguments, uint16_t count); ///< nと引数。有限性検査は行わない。
    };
    /**
     * @brief 停止中にブラウザの専用表を登録する。
     * @param api ホストが停止まで保持する登録表。
     * @return 実行中ならfalse。
     */
    bool bindKernelApi(const KernelApi *api);
    /**
     * @brief 初期化終了後の大域オブジェクトをselfとして、登録済み関数を開始する。
     * @param entry ホストが関数表と照合した入口PC。
     * @param slot selfを保持する大域スロット。
     * @param classId 公開時に照合したselfの型ID。
     * @param arguments 明示引数。同期処理中だけ有効で、スタックへコピーする。
     * @param count ホストが署名と照合した引数数。
     * @return 開始成功ならtrue。Running・未解放の結果・不正selfは拒否する。
     * @details ブラウザ専用。RETでHaltedへ戻り、releaseBrowserCall()まで結果をVM内に保持する。
     */
    bool beginBrowserCall(uint16_t entry, uint16_t slot, uint16_t classId, const Value *arguments, uint16_t count);
    /**
     * @brief ブラウザRPCへ渡すUTF-8をVM所有の文字列へコピーする。
     * @param data ホストが検証したUTF-8。
     * @param length バイト数。MaxStringLength以下。
     * @param value 成功時の文字列値。直後のbeginBrowserCall()でVMへ渡す。
     * @return 成功時true。確保失敗はVMエラー。
     * @details 構築中はGCを行わず、ホストは次の非同期イベントへ値を持ち越さない。
     */
    bool copyBrowserText(const char *data, size_t length, Value &value);
    /**
     * @brief 完了したRPCの1個の戻り値を借用する。
     * @return 完了時の値、未完了ならnull。次のrelease・stopまで有効。
     */
    const Value *browserCallResult() const;
    /**
     * @brief 初期化・RPC終了後の一時値を消し、大域を根としてGCを行う。
     * @return 成功時true。Running・Errorでは拒否する。
     * @details 結果をJSへコピーした後だけ呼ぶ。大域のRemoteとそのメンバーは保持する。
     */
    bool releaseBrowserCall();
#endif
    Error error = Error::None; ///< VMが記録する実行エラー。外部は参照のみで、start()がNoneへ戻す。
    uint32_t errorPc = 0; ///< step()が記録する実行対象命令のPC。エラー・ネイティブ再試行に使う。
    uint32_t pc = 0; ///< 命令列先頭を0とする次の命令位置。Pausedでは未実行の停止命令を指す。
    uint32_t sp = 0; ///< 値スタックの使用末尾の直後。固定領域と一時値を含むスロット数。
    uint32_t bp = 0; ///< 現在の関数フレームの先頭スロット。BP+0/1は戻りPCと旧BP。
    uint32_t instructions = 0; ///< step()が加算する実行命令数。NativePendingによる再試行も数える。
    uint8_t pauseReason = 1; ///< VMが更新する。1=ブレークポイント、2=ステップ。
    std::unique_ptr<Value[]> globals; ///< stopではString/Object/HeapReferenceを無効化し、数値は保持する。
    uint32_t globalCount = 0; ///< start()が確保した大域値スロット数。record・ndarrayも1スロット。

    /**
     * @brief 停止中にスタブ表を検証・登録する。
     * @param api nullで解除。
     * @return 登録できればtrue。
     */
    bool bindNativeApi(const NativeApi *api);
    /**
     * @brief 停止中に、PC／Colab用のCPU数値カーネル接続を登録または解除する。
     * @param runtime このVMを登録先とする接続。nullで解除する。
     * @return 登録できればtrue。Running・Paused、または別VM用の接続ならfalse。
     * @details 登録元は解除まで接続と生成集合の寿命を保証する。実装はtensor_vm.cpp。
     * ブラウザーKernelApiとは別のネイティブ用接続で、同時には登録しない。
     * 通常VMはtensorライブラリーをリンクせずに使用できる。
     */
    bool bindTensorRuntime(uroa::tensor::VmTensorRuntime *runtime);
    /**
     * @brief CPUカーネル集合付きのイメージを検証して実行開始する。
     * @param image 停止または実行終了まで不変に保持するバイトコード。
     * @param length バイトコードの全バイト数。
     * @return 登録集合との一致と検証・開始に成功したらtrue。
     * @details bindTensorRuntimeで登録した集合のハッシュと全CALL_KERNELのIDを開始前に照合する。
     * version 8の全体検証後に実行する。引数の個数・型・長さは各呼出し時に検査する。
     * 既存のstartとversion 7検証は、通常のネイティブ入口ではversion 8を引き続き拒否する。
     */
    bool startTensor(const uint8_t *image, size_t length);
    /**
     * @brief 構造検証済みイメージを借用して開始する。
     * @param image BytecodeDebuggerによる命令先頭bit7以外は不変のバッファ。
     * @param length 全長。
     * @return 成功時true。
     */
    bool start(const uint8_t *image, size_t length);
    /**
     * @brief 最大budget命令を実行する。
     * @param budget loop()1回の割当量。
     */
    void tick(uint32_t budget = 128);
    /**
     * @brief 本体型表に一致するValue列をGCヒープへ確保する。
     * @param classId 非0の本体型ID。
     * @param valueCount 本体先頭に置くValueの個数。参照型のスロットだけをGCでたどる。
     * @param byteCount 0だけ許可する。配列はallocateArray()で確保する。
     * @param value 結果の参照。出力前の値は変更しない。C++側へ持ち越さず、VMの値へ渡す。
     * @return 成功時true。型・サイズ・メモリーの失敗は実行エラーにする。
     * @details Runningで、同期C++処理からのみ呼ぶ。確保中にGC・再試行を行わず、失敗はMemoryとする。
     * classIdとvalueCountは借用イメージの型表に一致させる。生成途中の未初期化フィールドもGCで安全に走査する。
     */
    bool allocateHeapValue(uint16_t classId, uint32_t valueCount, size_t byteCount, Value &value);
    /**
     * @brief shapeと型表を検査し、数値をゼロ、object要素をNoneで初期化する。
     * @param classId dtype・rankが一致する本体型ID。
     * @param dtype 1=float32、2=uint8、3=object。
     * @param shape rank個の非負軸長。
     * @param rank 1～4。
     * @param value 成功時だけ設定する本体参照。
     * @return 成功時true。失敗時はエラー状態にする。
     * @details 確保失敗時にGCを起動しない。数値データは参照探索しない。
     */
    bool allocateArray(uint16_t classId, uint8_t dtype, const uint32_t *shape, uint8_t rank, Value &value);
    /**
     * @brief 配列の不変ヘッダーを借用する。
     * @param value 本体参照。
     * @param array 成功時の不変ヘッダー。数値はarray+1、object要素はvalue.reference->dataにある。
     * @return 配列参照ならtrue。借用は同期処理中だけ有効で、C++側へ持ち越さない。
     * @details すべての配列のdtype・shape・要素数・配置はallocateArray()が保証し、ここでは再検証しない。
     * 本体参照はVMの確保APIで生成したものだけを使い、確保一覧や型表を探索しない。
     */
    bool arrayData(const Value &value, const Array *&array) const;
    /**
     * @brief object配列へ格納する値のタグとクラスIDを照合する。
     * @param classId arrayData()で確認済みのobject配列の本体型ID。
     * @param value VMが生成した参照値、またはNone。
     * @return 要素型に一致する参照またはNoneならtrue。確保やGCを起動しない。
     * @details 型表の要素タグ@10と要素クラスID@12だけを格納時に照合する。
     * 本体や参照先は再検証しない。全要素をNoneで初期化し、格納時に型を保つため、読出し時の照合は不要。
     */
    bool arrayElementValue(uint16_t classId, const Value &value) const;
    /**
     * @brief 型・所属・フィールド数を検査して本体のValue列を借用する。
     * @param value 検査対象の参照。
     * @param classId 要求する型ID。
     * @param count 要求するValue数。
     * @param fields 成功時だけ設定する読取り用列。別のGCをまたぐならvalueを根として保持する。
     * @return 有効な本体ならtrue。
     */
    bool heapFields(const Value &value, uint16_t classId, uint32_t count, const Value *&fields) const;
    /**
     * @brief 借用参照・動的文字列・機器ハンドル・GC本体を解放する。数値と診断情報は保持する。
     */
    void stop();
    /**
     * @brief Stringを検査して長さ付きUTF-8を借用する。
     * @param value 対象。
     * @param data 出力先。
     * @param length バイト長。
     * @return 有効ならtrue。
     */
    bool stringBytes(const Value &value, const char *&data, size_t &length) const;
    /**
     * @brief 停止値と参照中の文字列を含むSnapshot長を計算する。
     * @return 不正状態・上限超過時0。
     */
    size_t debugSnapshotLength() const;
    /**
     * @brief 一時停止中の値を通信形式へコピーする。
     * @param data 出力。
     * @param length debugSnapshotLength()の値。
     * @return 成功時true。
     */
    bool copyDebugSnapshot(uint8_t *data, size_t length) const;
    /**
     * @brief 文・関数入口・暗黙returnのPCを検証し停止点bitsetへ全置換する。
     * @param points 昇順のPC。
     * @param count 個数。
     * @param code 検証済み命令列。
     * @param length 命令列長。
     * @return 成功時true。Runningでは変更不可。旧設定は失敗時も維持する。
     */
    bool configureDebugPoints(const uint16_t *points, uint32_t count, const uint8_t *code, uint32_t length);
    /**
     * @brief 接続・プログラム世代変更時に停止点と保留ステップを破棄する。loop()だけが呼ぶ。
     */
    void clearDebugPoints();
    /**
     * @brief Pausedから値・機器を保持して実行する。
     * @param action 実行方法。
     * @return 設定済みの有効な操作ならtrue。
     */
    bool resumeDebug(DebugAction action);

    private:
    /**
     * @brief 根・本体のValue列から本体参照だけを再帰探索する。
     * @param values Value列。
     * @param count 要素数。
     */
    void markValues(const Value *values, uint32_t count);
    /**
     * @brief メインループの安全点だけで回収する。
     * @param entry 0=モジュール、非0=直接呼ぶ入口関数のPC。
     */
    void collectHeap(uint16_t entry);
    /**
     * @brief 型表と値を照合する。参照型のNoneも許可する。
     * @param value 格納・参照する値。
     * @param field 4バイトの検証済みフィールド記述。
     * @return 型と本体参照が正しければtrue。
     */
    bool fieldValue(const Value &value, const uint8_t *field) const;
    /**
     * @brief 使用スロット順で文字列IDの初出か調べる。
     * @param index 大域、スタックの順の添字。
     * @return 初出Stringならtrue。
     */
    bool firstDebugString(uint32_t index) const;
    /**
     * @brief 値スタックと大域のValue数を求める。本体内の値を送らない。
     * @return Snapshotで文字列参照を収集するスロット数。
     */
    uint32_t debugValueCount() const;
    /**
     * @brief Snapshotの文字列収集順でスロットを借用する。
     * @param index 大域・スタックの順の位置。
     * @return 存在するスロット。範囲外ならnull。
     */
    const Value *debugValueAt(uint32_t index) const;

    /**
     * @brief 呼出し元の命令範囲・一時値下限・戻り値幅。
     */
    struct Frame {
        uint32_t base; ///< 呼出し元の命令範囲の先頭PC。ret()でbase_へ復元する。
        uint32_t end; ///< 呼出し元の命令範囲の末尾直後のPC。ret()でend_へ復元する。
        uint32_t floor; ///< 呼出し元の一時スタック下限。ret()でfloor_へ復元する。
        uint32_t results; ///< 呼出し元関数の戻り値スロット数。ret()でresultSlots_へ復元する。
        uint32_t id; ///< 呼出し元フレームの識別子。再帰と同じ深さの別呼出しを区別する。
    };
    /**
     * @brief プール内の文字列。Valueは添字だけを保持する。
     */
    struct Text {
        std::unique_ptr<char[]> bytes; ///< この動的文字列が所有するバイト領域。末尾に補助NULを置く。
        size_t length = 0; ///< bytesのUTF-8バイト長。末尾の補助NULは含めない。
    };
    /**
     * @brief エラー状態へ移る。
     * @param code 理由。
     * @return false。
     */
    bool fail(Error code);
    /**
     * @brief 1命令を実行する。
     */
    void step();
    /**
     * @brief 値を積む。
     * @param value 値。
     * @return 成功時true。
     */
    bool push(const Value &value);
    /**
     * @brief 固定領域を侵さず値を取り出す。
     * @param value 出力先。
     * @return 成功時true。
     */
    bool pop(Value &value);
    /**
     * @brief 数値型か検査する。
     * @param value 値。
     * @return 数値ならtrue。
     */
    static bool numeric(const Value &value);
    /**
     * @brief 外部から返せるスロットか検査する。
     * @param value 値。
     * @return 有効ならtrue。
     */
    bool validValue(const Value &value) const;
    /**
     * @brief 条件値を変換する。
     * @param value 値。
     * @param result 真偽。
     * @return 成功時true。
     */
    bool truth(const Value &value, bool &result);
    /**
     * @brief 四則・比較を行う。
     * @param opcode 命令番号。
     */
    void calculate(uint8_t opcode);
    /**
     * @brief ユーザー関数フレームを作る。
     * @param entry 入口PC。
     */
    void call(uint16_t entry);
    /**
     * @brief 宣言された幅の戻り値を呼出し元へコピーする。
     */
    void ret();
    /**
     * @brief 登録表のスタブを同期実行する。
     * @param id 単一ネイティブID。
     */
    void callNative(uint16_t id);
    /**
     * @brief 登録済みのCPUカーネルへnと配列引数を同期的に渡す。
     * @param id イメージと登録集合で照合済みのカーネルID。
     * @details 成功時は引数をNoneへ置換してtickを終える。
     * 数値計算中はGC・VM再入・停止処理を行わず、呼出しの前後で停止を扱う。
     * 呼出し元と同じVMに登録されたVmTensorRuntime::invokeを使う。
     */
    void callNativeTensorKernel(uint16_t id);
    /**
     * @brief 停止中に登録・解除するCPU接続の借用先。
     */
    uroa::tensor::VmTensorRuntime *tensorRuntime_ = nullptr;
    const uint8_t *tensorHash_ = nullptr; ///< 登録集合の借用SHA-256。bindTensorRuntimeで更新する。
    uint16_t (*tensorArgumentCount_)(uroa::tensor::VmTensorRuntime *, uint16_t) = nullptr; ///< tensorへリンクする場合だけ設定。
    Error (*tensorInvoke_)(uroa::tensor::VmTensorRuntime *, uint16_t, const Value *, uint16_t) = nullptr; ///< 同期接続。
    bool tensorImage_ = false; ///< 現在の命令列がカーネル集合付きか。startImageが設定する。
    /**
     * @brief 既存の開始処理を、許可したイメージ版で実行する。
     * @param image 借用するバイトコード。
     * @param length バイト数。
     * @param allowKernels カーネル集合付きイメージも許可する場合true。
     * @return 初期化してRunningになればtrue。
     */
    bool startImage(const uint8_t *image, size_t length, bool allowKernels);
#ifdef __EMSCRIPTEN__
    /**
     * @brief スタックのnと明示引数を保持したまま同期実行し、Noneへ置換してtickを終える。
     * @param id カーネルID。
     */
    void callKernel(uint16_t id);
    const KernelApi *kernelApi_ = nullptr; ///< ブラウザ用ホストが所有する借用表。
#endif
    /**
     * @brief shapeとoptionId/値の組を取り出してNumPyのC++実装へ渡す。
     * @param classId コンパイル時のdtype・rankを持つ戻り値型。
     */
    void callNumpy(uint16_t classId);
    /**
     * @brief スタック上の配列と全軸の添字を参照し、スカラー1個を読書きする。
     * @param rank 命令に記録した軸数。
     * @param write SET_ITEMならtrue。右辺は対象より前に積まれている。
     */
    void arrayItem(uint16_t rank, bool write);
    /**
     * @brief 配列の長さ・数値属性・shapeの軸長を返す。
     * @param kind 0=len、1=size、2=ndim、3=itemsize、4=shapeの軸。
     */
    void arrayAttribute(uint16_t kind);
    /**
     * @brief 到達不能文字列を回収して結果領域を確保する。
     * @param length バイト長。
     * @param value 出力値。
     * @param bytes 書込先。
     * @return 成功時true。
     */
    bool allocateText(size_t length, Value &value, char *&bytes);
    /**
     * @brief 数値を整形する。
     * @param format 定数文字列ID。
     */
    void formatValue(uint16_t format);
    /**
     * @brief スタック上の断片を連結する。
     * @param count 断片数。
     */
    void buildString(uint16_t count);

    const NativeApi *nativeApi_ = nullptr; ///< bindNativeApi()が登録する借用表。登録元が表・ハッシュ・contextを保持する。
    bool nativeActive_ = false; ///< 現在の実行でスタブを呼んだか。stop()がresetを一度呼んで解除する。
#ifdef __EMSCRIPTEN__
    bool browserCallActive_ = false; ///< ブラウザRPCの開始から結果解放まで。RETで実行だけを終了する。
#endif
    bool yielded_ = false; ///< ネイティブ呼出し後はloop()へ戻す。tick()が更新する。
    bool nativePending_ = false; ///< 同じnative命令の再試行は新しい停止点到達ではない。
    bool skipDebugArrival_ = false; ///< 再開直後の1回の到達だけを消費する。
    DebugAction debugAction_ = DebugAction::Continue; ///< resumeDebug()で選択した実行方法。停止または解除でContinueへ戻す。
    std::unique_ptr<uint8_t[]> debugPoints_; ///< configureDebugPoints()が所有するステップ停止点の1PC=1bit表。
    uint32_t debugCodeLength_ = 0; ///< debugPoints_が対応する命令列のバイト長。再開時に現コードと照合する。
    uint32_t frameId_ = 1; ///< 現在のフレームの識別子。再帰や同じ深さの別呼出しを区別する。
    uint32_t nextFrameId_ = 1; ///< call()が増加させるフレーム識別子の採番状態。start()で初期化する。
    uint32_t debugFrameId_ = 0; ///< resumeDebug()時点のフレーム識別子。Overの停止判定に使う。
    uint32_t debugDepth_ = 0; ///< resumeDebug()時点の呼出し深さ。復帰とOutの停止判定に使う。
    uint8_t abiHash_[32]{}; ///< start()が保持するversion=7イメージの32バイトABI指紋。呼出し直前も照合する。
    const uint8_t *table_ = nullptr; ///< 借用イメージ内の関数表。stop()で参照を解除する。
    const uint8_t *types_ = nullptr; ///< GC本体型とフィールド表。イメージと同じ寿命。
    uint16_t typeCount_ = 0; ///< 本体型レコード数。
    const uint8_t *code_ = nullptr; ///< 借用イメージ内の命令列。命令先頭のデバッグbit7以外は変更しない。
    const uint8_t *strings_ = nullptr; ///< 借用イメージ内の文字列定数表。各レコードはoffsetとlengthの8バイト。
    const uint8_t *stringData_ = nullptr; ///< 借用イメージ内のUTF-8定数データ。長さで参照しNUL終端を要求しない。
    uint16_t stringCount_ = 0; ///< 借用イメージの文字列定数数。Stringの定数IDの上限判定に使う。
    uint32_t stringDataLength_ = 0; ///< UTF-8定数データ全体のバイト数。stringBytes()が参照範囲を検査する。
    uint32_t codeLength_ = 0; ///< 命令列全体のバイト長。start()で最大65536バイトに制限する。
    uint16_t functionCount_ = 0; ///< 関数表の件数。call()が入口PCを二分探索するときに使う。
    std::unique_ptr<Value[]> nativeResults_; ///< start()で最大結果幅を確保し、callNative()が初期化・再利用する。
    uint32_t nativeResultSlots_ = 0; ///< 再利用領域のスロット数。stop()で0へ戻す。
    friend class FormalValues::Operations;
    /**
     * @brief stop/破棄でFormal用の全本体を解放する。GC探索や外部型表の参照はしない。
     */
    void clearFormalValues();
    FormalValues::Body *formalBodies_ = nullptr; ///< Formal本体の確保一覧。到達性回収には使わない。
    size_t formalBytes_ = 0; ///< Formal所有本体の確保バイト数。formal_values.cppが更新する。
    BytecodeHeap heap_{MaxHeapBytes}; ///< 通常VMのGC本体の確保・解放を所有する。
    uint16_t globalRootCount_ = 0; ///< コンパイラー一時領域を除く大域の根の数。
    std::unique_ptr<Value[]> stack_; ///< VMの値スタック。stop()が解放する。
    Text texts_[MaxStrings]; ///< 動的文字列の所有プール。GC_LOOPとブラウザRPCの終了境界で未参照領域を回収する。
    Frame frames_[MaxFrames]{}; ///< 呼出し元の実行範囲と戻り値幅を保存する配列。call()/ret()が更新する。
    uint32_t depth_ = 0; ///< frames_の使用件数。0はモジュール本体。
    uint32_t base_ = 0; ///< 現在の実行範囲の先頭PC。関数内分岐の相対PCの基準。
    uint32_t end_ = 0; ///< 現在の実行範囲の末尾直後のPC。step()が範囲外の実行を防ぐ。
    uint32_t floor_ = 0; ///< 現在の一時値スタックの下限。pop()が固定フレーム領域を保護する。
    uint32_t resultSlots_ = 1; ///< 現在の関数が返すスロット数。ret()が一時値の幅と一致するか検査する。
};
