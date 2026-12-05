/**
 * formalの1-Bで使う型、本体解析結果、所有権フローとメモリ操作表を定義する。
 * formal-body.tsとownership.tsで共有し、通常VMの型・wire形式とは区別する。
 */
import type {
    AbstractSyntaxNode, App, BlockStatement, Fn, Module, RefVar, Statement,
    Term, TypedDeclarationStatement, Variable
} from "./syntax.js";
import type {
    FormalClassSignature, FormalDeclarationAnalysis, FormalFunctionSignature, FormalType
} from "./formal-semantic.js";
import type { PythonDiagnostic } from "./semantic.js";

/** intは符号付き32bit。64bit整数をJavaScriptのNumberへ変換せずに扱う。 */
export type FormalIntegerType = {
    /** 固定幅の整数スカラー。bool・浮動小数点とは区別する。 */
    kind: "scalar";
    /** 元の注釈で指定した幅と符号。 */
    name: "int" | "int64" | "uint8" | "uint32" | "uint64";
};

/** 型から決まる正確な整数範囲。 */
export interface FormalIntegerRange {
    /** 含む下限。 */
    minimum: bigint;
    /** 含む上限。 */
    maximum: bigint;
}

/**
 * 所有値の暗黙コピーを許さず、コピー可能な値と診断回復用の型を区別する。
 */
export type FormalValueMode = "copy" | "owned" | "invalid";

/**
 * 元宣言を同一性として持つ変数。Rust側の格納先は後の生成段階で決定する。
 */
export interface FormalVariable {
    /** ソースに書かれた名前。 */
    name: string;
    /** 仮引数、型付き宣言、または型を推論した最初の代入先。 */
    declaration: Variable | TypedDeclarationStatement | RefVar;
    /** 全経路で共通の単一型。局所変数の型推論もこの型へ統一する。 */
    type: FormalType;
    /** 名前の範囲。Pythonのif・while自体は変数スコープを作らない。 */
    scope: Fn | Module;
}

/** 引数評価・戻り値・所有権移動の途中でも、値を所有する一時スロット。 */
export interface FormalTemporary {
    /** 同じ関数の中で一意な番号。実行時ポインタや永続IDではない。 */
    id: number;
    /** 型と所有規則。 */
    type: FormalType;
    /** 一時値を生んだ元の式。 */
    expression: Term;
}

/** 所有スロットへの経路。動的な添字が異なることを証明できなければ重なり得るものとして扱う。 */
export type FormalPlacePart =
    | {
        /** 固定フィールド。 */
        kind: "field";
        /** フィールド名。 */
        name: string;
    }
    | {
        /** 添字付き要素。 */
        kind: "item";
        /** 一度だけ評価する添字の式。 */
        index: Term;
    };

/**
 * 変数または一時値を根とする、所有値の格納先。フィールド・要素への別名経路を追うために使う。
 * 既存の所有フィールド・要素を別所有者へ移さず、置換の古い値は内部で破棄する。
 */
export interface FormalPlace {
    /**
     * 格納先を所有する変数または構築中の一時値。
     */
    root: FormalVariable | FormalTemporary;
    /** 根から格納先までの順序付きの経路。根自身なら空配列。 */
    path: readonly FormalPlacePart[];
    /** この格納先の型。 */
    type: FormalType;
}

/**
 * コンパイラが直接認識する値・コンテナの組込み操作。別名化・再定義しない。
 * 引数の型、更新対象、所有権の移転先と成功・失敗時の状態を本体解析で確定する。
 * 新仕様の弱参照アクセスと実OS APIへの接続はまだ含めない。
 */
export type FormalBuiltinOperation =
    | "drop"
    | "convert-number" | "len" | "byte-length"
    | "new-bytes" | "new-list" | "new-option" | "new-string"
    | "concat-string" | "compare-string" | "encode-utf8" | "decode-utf8"
    | "get-item" | "set-item" | "copy-bytes" | "resize-bytes"
    | "list-append" | "option-is-some"
    | "read-integer" | "write-integer";

/** 本体の呼出し先。引数の評価順はソース順とし、評価済みの一時値も所有者として追跡する。 */
export type FormalResolvedCall =
    | {
        /** ユーザーの関数またはメソッド。 */
        kind: "function";
        /** 1-Aで確定した署名。 */
        signature: FormalFunctionSignature;
    }
    | {
        /** 所有するクラスの構築。 */
        kind: "constructor";
        /** 構築するクラス。 */
        signature: FormalClassSignature;
    }
    | {
        /** 静的に解決した組込み操作。 */
        kind: "builtin";
        /** 操作の種類。 */
        operation: FormalBuiltinOperation;
    };

/**
 * 1-Aに本体の名前解決・型検査を加えた結果。所有権検査はまだ済んでいない。
 * 新しい型の演算・添字・比較・条件・戻り値・明示変換の対応をここで決める。
 */
export interface FormalBodyAnalysis {
    /** 通常VMのPythonAnalysisと区別する言語プロファイル。 */
    profile: "formal";
    /** 型・名前の解析まで。コード生成可能という意味にはしない。 */
    phase: "types";
    /** 1-Aの元ソース・型注釈・宣言・署名。 */
    declarations: FormalDeclarationAnalysis;
    /** 関数とモジュールごとの仮引数・変数。 */
    variables: ReadonlyMap<Fn | Module, ReadonlyMap<string, FormalVariable>>;
    /** 変数を指す名前参照の解決先。属性名・演算子名は含めない。 */
    references: ReadonlyMap<RefVar, FormalVariable>;
    /** 式ごとの型。整数リテラルは文脈から必要な幅を確定する。 */
    types: ReadonlyMap<Term, FormalType>;
    /** 範囲検査済みの整数リテラル。JavaScript Numberへ丸めない。 */
    integerLiterals: ReadonlyMap<Term, bigint>;
    /** 一度だけ評価する式と、その一時スロット。 */
    temporaries: ReadonlyMap<Term, FormalTemporary>;
    /** 代入先・移動元・フィールド・要素へのアクセス先。 */
    places: ReadonlyMap<Term, FormalPlace>;
    /** ユーザー呼出し・構築・組込み操作の区別。 */
    calls: ReadonlyMap<App, FormalResolvedCall>;
    /** 1-Aの診断も含む。診断があれば後段へ進めない。 */
    diagnostics: readonly PythonDiagnostic[];
}

/** 未初期化・移動済み・一部経路で使用不可を区別する。読取りはavailableの場合だけ許可する。 */
export type FormalAvailability = "uninitialized" | "available" | "moved" | "maybeUnavailable";

/** 一つの変数または一時値の、その経路における状態。 */
export interface FormalValueState {
    /** 読取り・移動・破棄が可能かの状態。上書きによる再初期化は別に検査する。 */
    availability: FormalAvailability;
    /** 構築中のselfの初期化済みフィールド。合流では全経路の共通部分だけを残す。 */
    initializedFields: ReadonlySet<string>;
    /**
     * Optionの存在確認。更新・内部移送でunknownへ戻す。
     */
    option: "some" | "none" | "unknown";
    /** 固定フィールド経路ごとのOption検査結果。添字の同一性は証明せず、更新・呼出しで無効化する。 */
    optionFields?: ReadonlyMap<string, "some" | "none">;
}

/**
 * 宣言の同一性をキーとする制御フロー状態。一時値も根に含め、評価途中の所有者を失わない。
 * 新仕様の固定所有者と共通管理テーブルへの接続は、後続の改修で追加する。
 */
export type FormalFlowState = ReadonlyMap<FormalVariable | FormalTemporary, FormalValueState>;

/** メモリ操作の種類。数値はバイトコードの命令番号として固定しない。 */
export type FormalMemoryOperation = {
    /** 対応する元ソース。cleanupでも脱出元の位置を保持する。 */
    node: AbstractSyntaxNode;
} & (
    | {
        /** 新しい所有値の確保。 */
        kind: "allocate";
        /** 確保する型。 */
        type: FormalType;
        /** 空の根の所有スロット。フィールドへの格納はinitialize/replaceで表す。 */
        output: FormalPlace;
        /** 必要な長さの評価済み一時値。 */
        length?: FormalTemporary;
    }
    | {
        /**
         * 値コピー、または生成した一時所有値の限定した内部移送。Pythonの明示moveではない。
         */
        kind: "copy" | "transfer";
        /** 入力。 */
        input: FormalPlace;
        /** 空の根の所有スロット。 */
        output: FormalPlace;
    }
    | {
        /** 構築中の空のフィールドを初期化する。 */
        kind: "initialize";
        /** まだ初期化していない固定フィールド。 */
        target: FormalPlace;
        /** 移す新しい値を所有する根。 */
        input: FormalPlace;
    }
    | {
        /** 所有部分木の破棄。 */
        kind: "drop";
        /** 破棄する所有先。 */
        input: FormalPlace;
        /** 分岐で初期化・移動の状態が分かれる場合だけ条件付きで破棄する。 */
        ifAvailable: boolean;
    }
    | {
        /** 親を未初期化にしない所有値の置換。 */
        kind: "replace";
        /** 元の値を持つ格納先。 */
        target: FormalPlace;
        /** 移す新しい所有値。 */
        replacement: FormalPlace;
        /** 取り出した古い値の所有先。 */
        previous: FormalPlace;
    }
);

/**
 * ASTの制御構造と一組で使い、Rust生成へ所有権と終了順序を渡す操作表。
 * 確保・置換等は失敗前に入力の所有権を消さず、途中の一時値もcleanupで破棄する。
 */
export interface FormalMemoryPlan {
    /** ソース順に評価する操作。命令の入出力は所有する根を必ず持つ。 */
    operations: ReadonlyMap<AbstractSyntaxNode, readonly FormalMemoryOperation[]>;
    /** スコープ終了、早期return等の正常な脱出で、構築の逆順に実行する破棄。 */
    normalCleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalMemoryOperation[]>;
    /** 演算・確保等の失敗時に、構築済みの子・一時値だけを逆順に解放する。例外構文の実装とは分ける。 */
    errorCleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalMemoryOperation[]>;
}

/**
 * 型・所有状態・初期化検査の結果。新仕様の弱参照・固定所有者・Rust生成への移行は未完了。
 * diagnosticsが空でも現在のgenerateBytecodeへ渡せず、formalの実行許可にはしない。
 */
export interface FormalOwnershipAnalysis {
    /** Formal用の制限プロファイル。 */
    profile: "formal";
    /** 1-Bの検査までであることを示す。 */
    phase: "ownership";
    /** 本体の型・名前・格納先の解析結果。 */
    body: FormalBodyAnalysis;
    /** 各文・式を評価する前の状態。 */
    before: ReadonlyMap<AbstractSyntaxNode, FormalFlowState>;
    /** 各文・式の正常終了後の状態。 */
    after: ReadonlyMap<AbstractSyntaxNode, FormalFlowState>;
    /** 所有スロットの移動、複製、破棄と終了処理。 */
    memory: FormalMemoryPlan;
    /** 型・名前・二重所有・循環・初期化・移動後使用・不正な取出し等の診断。 */
    diagnostics: readonly PythonDiagnostic[];
}

/**
 * @brief 所有する値とコピー可能な値を区別する。
 * @param type 検査・分類する型。
 * @return copy・owned・invalidの区分。Optionは内容の区分に従う。
 */
export function getFormalValueMode(type: FormalType): FormalValueMode {
    switch (type.kind) {
        case "scalar":
        case "none":
        case "weakRef":
        case "objectId":
            return "copy";
        case "error":
            return "invalid";
        case "option":
            return getFormalValueMode(type.target);
        default:
            return "owned";
    }
}

/**
 * @brief 幅・符号・型引数とクラス宣言の同一性を比較する。暗黙の数値変換はしない。
 * @param left 比較する左の型。
 * @param right 比較する右の型。
 * @return 種類・幅・符号・型引数・クラス宣言の同一性が一致すればtrue。
 */
export function sameFormalType(left: FormalType, right: FormalType): boolean {
    if (left.kind !== right.kind) {
        return false;
    }
    if (left.kind === "scalar") {
        return right.kind === "scalar" && left.name === right.name;
    }
    if (left.kind === "class") {
        return right.kind === "class" && left.declaration === right.declaration;
    }
    if ("target" in left) {
        return "target" in right && sameFormalType(left.target, right.target);
    }
    return true;
}

/**
 * @brief 固定幅整数の上下限を、丸めのないBigIntで求める。
 * @param type 検査・分類する型。
 * @return BigIntで表した、両端を含む整数の下限と上限。
 */
export function getFormalIntegerRange(type: FormalIntegerType): FormalIntegerRange {
    const bits = type.name === "uint8" ? 8n : type.name === "int" || type.name === "uint32" ? 32n : 64n;
    const signed = type.name === "int" || type.name === "int64";
    return signed ? { minimum: -(1n << (bits - 1n)), maximum: (1n << (bits - 1n)) - 1n }
        : { minimum: 0n, maximum: (1n << bits) - 1n };
}

/**
 * @brief lexerが受理する10進整数の原文を解析する。単項負号を別に渡し、最小負数も受理する。
 * @param text 負号を含まない10進整数リテラルの原文。
 * @param type 範囲検査に使う整数の幅と符号。
 * @param negative trueなら原文の整数へ単項負号を適用する。
 * @return 負号を適用し、対象の整数範囲内であることを検査したBigInt値。
 * @throws {SyntaxError} 整数以外の原文の場合。
 * @throws {RangeError} 対象の整数型の範囲を超える場合。
 *
 */
export function parseFormalIntegerLiteral(text: string, type: FormalIntegerType, negative = false): bigint {
    if (!/^[0-9]+$/.test(text)) {
        throw new SyntaxError(`整数リテラルではありません: ${text}`);
    }
    const value = BigInt(text) * (negative ? -1n : 1n);
    const range = getFormalIntegerRange(type);
    if (value < range.minimum || value > range.maximum) {
        throw new RangeError(`${type.name}の整数範囲を超えています: ${negative ? "-" : ""}${text}`);
    }
    return value;
}
