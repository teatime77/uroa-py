/**
 * serverの1-Bで使う型、本体解析結果、所有権フローとメモリ操作表を定義する。
 * server-body.tsとownership.tsで共有し、通常VMの型・wire形式とは区別する。
 */
import type {
    AbstractSyntaxNode, App, BlockStatement, Fn, Module, RefVar, Statement,
    Term, TypedDeclarationStatement, Variable
} from "./syntax.js";
import type {
    ServerClassSignature, ServerDeclarationAnalysis, ServerFunctionSignature, ServerType
} from "./server-semantic.js";
import type { PythonDiagnostic } from "./semantic.js";

/** intは符号付き32bit。64bit整数をJavaScriptのNumberへ変換せずに扱う。 */
export type ServerIntegerType = {
    /** 固定幅の整数スカラー。bool・浮動小数点とは区別する。 */
    kind: "scalar";
    /** 元の注釈で指定した幅と符号。 */
    name: "int" | "int64" | "uint8" | "uint32" | "uint64";
};

/** 型から決まる正確な整数範囲。 */
export interface ServerIntegerRange {
    /** 含む下限。 */
    minimum: bigint;
    /** 含む上限。 */
    maximum: bigint;
}

/** 所有値の暗黙コピーを許さず、借用と診断回復用の型も区別する。 */
export type ServerValueMode = "copy" | "owned" | "borrowed" | "invalid";

/** 元宣言を同一性として持つ変数。VMのスロット番号は後の生成段階で決定する。 */
export interface ServerVariable {
    /** ソースに書かれた名前。 */
    name: string;
    /** 仮引数、型付き宣言、または型を推論した最初の代入先。 */
    declaration: Variable | TypedDeclarationStatement | RefVar;
    /** 全経路で共通の単一型。局所変数の型推論もこの型へ統一する。 */
    type: ServerType;
    /** 名前の範囲。Pythonのif・while自体は変数スコープを作らない。 */
    scope: Fn | Module;
}

/** 引数評価・戻り値・所有権移動の途中でも、値を所有する一時スロット。 */
export interface ServerTemporary {
    /** 同じ関数の中で一意な番号。実行時ポインタや永続IDではない。 */
    id: number;
    /** 型と所有規則。 */
    type: ServerType;
    /** 一時値を生んだ元の式。 */
    expression: Term;
}

/** 所有スロットへの経路。動的な添字が異なることを証明できなければ重なり得るものとして扱う。 */
export type ServerPlacePart =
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
 * 一般的な部分ムーブは許さず、所有フィールド・要素からの取出しはreplace/pop/takeで表す。
 */
export interface ServerPlace {
    /** 所有する根、または借用引数等のアクセス元。借用の競合検査は1-Cで追加する。 */
    root: ServerVariable | ServerTemporary;
    /** 根から格納先までの順序付きの経路。根自身なら空配列。 */
    path: readonly ServerPlacePart[];
    /** この格納先の型。 */
    type: ServerType;
}

/**
 * コンパイラが直接認識する1-Bの組込み操作。ユーザー関数として別名化・再定義しない。
 * 引数の型、更新対象、所有権の移転先と成功・失敗時の状態を本体解析で確定する。
 * 借用の生成・ストアの操作・OS APIはここへ含めない。
 */
export type ServerBuiltinOperation =
    | "move" | "clone" | "replace" | "drop"
    | "convert-number" | "len" | "byte-length"
    | "new-bytes" | "new-list" | "new-option" | "new-string"
    | "concat-string" | "compare-string" | "encode-utf8" | "decode-utf8"
    | "get-item" | "set-item" | "copy-bytes" | "resize-bytes"
    | "list-append" | "list-pop" | "option-is-some" | "option-take" | "option-take-some"
    | "read-integer" | "write-integer";

/** 本体の呼出し先。引数の評価順はソース順とし、評価済みの一時値も所有者として追跡する。 */
export type ServerResolvedCall =
    | {
        /** ユーザーの関数またはメソッド。 */
        kind: "function";
        /** 1-Aで確定した署名。 */
        signature: ServerFunctionSignature;
    }
    | {
        /** 所有するクラスの構築。 */
        kind: "constructor";
        /** 構築するクラス。 */
        signature: ServerClassSignature;
    }
    | {
        /** 静的に解決した組込み操作。 */
        kind: "builtin";
        /** 操作の種類。 */
        operation: ServerBuiltinOperation;
    };

/**
 * 1-Aに本体の名前解決・型検査を加えた結果。所有権検査はまだ済んでいない。
 * 新しい型の演算・添字・比較・条件・戻り値・明示変換の対応をここで決める。
 */
export interface ServerBodyAnalysis {
    /** 通常VMのPythonAnalysisと区別する言語プロファイル。 */
    profile: "server";
    /** 型・名前の解析まで。コード生成可能という意味にはしない。 */
    phase: "types";
    /** 1-Aの元ソース・型注釈・宣言・署名。 */
    declarations: ServerDeclarationAnalysis;
    /** 関数とモジュールごとの仮引数・変数。 */
    variables: ReadonlyMap<Fn | Module, ReadonlyMap<string, ServerVariable>>;
    /** 変数を指す名前参照の解決先。属性名・演算子名は含めない。 */
    references: ReadonlyMap<RefVar, ServerVariable>;
    /** 式ごとの型。整数リテラルは文脈から必要な幅を確定する。 */
    types: ReadonlyMap<Term, ServerType>;
    /** 範囲検査済みの整数リテラル。JavaScript Numberへ丸めない。 */
    integerLiterals: ReadonlyMap<Term, bigint>;
    /** 一度だけ評価する式と、その一時スロット。 */
    temporaries: ReadonlyMap<Term, ServerTemporary>;
    /** 代入先・移動元・フィールド・要素へのアクセス先。 */
    places: ReadonlyMap<Term, ServerPlace>;
    /** ユーザー呼出し・構築・組込み操作の区別。 */
    calls: ReadonlyMap<App, ServerResolvedCall>;
    /** 1-Aの診断も含む。診断があれば後段へ進めない。 */
    diagnostics: readonly PythonDiagnostic[];
}

/** 未初期化・移動済み・一部経路で使用不可を区別する。読取りはavailableの場合だけ許可する。 */
export type ServerAvailability = "uninitialized" | "available" | "moved" | "maybeUnavailable";

/** 一つの変数または一時値の、その経路における状態。 */
export interface ServerValueState {
    /** 読取り・移動・破棄が可能かの状態。上書きによる再初期化は別に検査する。 */
    availability: ServerAvailability;
    /** 構築中のselfの初期化済みフィールド。合流では全経路の共通部分だけを残す。 */
    initializedFields: ReadonlySet<string>;
    /** Optionの内容を直接取り出せるか。検査後でも更新・移動でunknownへ戻す。 */
    option: "some" | "none" | "unknown";
    /** 固定フィールド経路ごとのOption検査結果。添字の同一性は証明せず、更新・呼出しで無効化する。 */
    optionFields?: ReadonlyMap<string, "some" | "none">;
}

/**
 * 宣言の同一性をキーとする制御フロー状態。一時値も根に含め、評価途中の所有者を失わない。
 * 借用の有効範囲と競合はこの状態だけで証明したことにせず、1-Cで追加する。
 */
export type ServerFlowState = ReadonlyMap<ServerVariable | ServerTemporary, ServerValueState>;

/** メモリ操作の種類。数値はバイトコードの命令番号として固定しない。 */
export type ServerMemoryOperation = {
    /** 対応する元ソース。cleanupでも脱出元の位置を保持する。 */
    node: AbstractSyntaxNode;
} & (
    | {
        /** 新しい所有値の確保。 */
        kind: "allocate";
        /** 確保する型。 */
        type: ServerType;
        /** 空の根の所有スロット。フィールドへの格納はinitialize/replaceで表す。 */
        output: ServerPlace;
        /** 必要な長さの評価済み一時値。 */
        length?: ServerTemporary;
    }
    | {
        /** コピー可能な値のコピー、所有権移動、所有部分の明示複製。 */
        kind: "copy" | "move" | "clone";
        /** 入力。 */
        input: ServerPlace;
        /** 空の根の所有スロット。 */
        output: ServerPlace;
    }
    | {
        /** 構築中の空のフィールドを初期化する。 */
        kind: "initialize";
        /** まだ初期化していない固定フィールド。 */
        target: ServerPlace;
        /** 移す新しい値を所有する根。 */
        input: ServerPlace;
    }
    | {
        /** 所有部分木の破棄。 */
        kind: "drop";
        /** 破棄する所有先。 */
        input: ServerPlace;
        /** 分岐で初期化・移動の状態が分かれる場合だけ条件付きで破棄する。 */
        ifAvailable: boolean;
    }
    | {
        /** 親を未初期化にしない所有値の置換。 */
        kind: "replace";
        /** 元の値を持つ格納先。 */
        target: ServerPlace;
        /** 移す新しい所有値。 */
        replacement: ServerPlace;
        /** 取り出した古い値の所有先。 */
        previous: ServerPlace;
    }
    | {
        /** Optionの内容を移し、元をNoneにする。 */
        kind: "take";
        /** Optionの格納先。 */
        input: ServerPlace;
        /** 元のOptionを受け取る空の所有先。 */
        output: ServerPlace;
    }
);

/**
 * ASTの制御構造と一組で使う操作表。汎用の別VMは作らない。
 * allocate/clone/置換等は失敗前に入力の所有権を消さず、途中の一時値もcleanupで破棄する。
 */
export interface ServerMemoryPlan {
    /** ソース順に評価する操作。命令の入出力は所有する根を必ず持つ。 */
    operations: ReadonlyMap<AbstractSyntaxNode, readonly ServerMemoryOperation[]>;
    /** スコープ終了、早期return等の正常な脱出で、構築の逆順に実行する破棄。 */
    normalCleanup: ReadonlyMap<AbstractSyntaxNode, readonly ServerMemoryOperation[]>;
    /** 演算・確保等の失敗時に、構築済みの子・一時値だけを逆順に解放する。例外構文の実装とは分ける。 */
    errorCleanup: ReadonlyMap<AbstractSyntaxNode, readonly ServerMemoryOperation[]>;
}

/**
 * 1-Bの型・所有権・初期化検査の結果。1-Cの借用検査、1-Dのストア、VM接続は未完了。
 * diagnosticsが空でも現在のgenerateBytecodeへ渡せず、serverの実行許可にはしない。
 */
export interface ServerOwnershipAnalysis {
    /** サーバー用の制限プロファイル。 */
    profile: "server";
    /** 1-Bの検査までであることを示す。 */
    phase: "ownership";
    /** 本体の型・名前・格納先の解析結果。 */
    body: ServerBodyAnalysis;
    /** 各文・式を評価する前の状態。 */
    before: ReadonlyMap<AbstractSyntaxNode, ServerFlowState>;
    /** 各文・式の正常終了後の状態。 */
    after: ReadonlyMap<AbstractSyntaxNode, ServerFlowState>;
    /** 所有スロットの移動、複製、破棄と終了処理。 */
    memory: ServerMemoryPlan;
    /** 型・名前・二重所有・循環・初期化・移動後使用・不正な取出し等の診断。 */
    diagnostics: readonly PythonDiagnostic[];
}

/** 所有する値とコピー可能な値を区別する。借用を所有コンテナへ隠してもownedにはしない。 */
export function getServerValueMode(type: ServerType): ServerValueMode {
    switch (type.kind) {
        case "scalar":
        case "none":
        case "weakRef":
        case "objectId":
            return "copy";
        case "borrow":
        case "mutBorrow":
            return "borrowed";
        case "error":
            return "invalid";
        case "option":
            return getServerValueMode(type.target);
        default:
            return "owned";
    }
}

/** 幅・符号・型引数とクラス宣言の同一性を比較する。暗黙の数値変換はしない。 */
export function sameServerType(left: ServerType, right: ServerType): boolean {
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
        return "target" in right && sameServerType(left.target, right.target);
    }
    return true;
}

/** 固定幅整数の上下限を、丸めのないBigIntで求める。 */
export function getServerIntegerRange(type: ServerIntegerType): ServerIntegerRange {
    const bits = type.name === "uint8" ? 8n : type.name === "int" || type.name === "uint32" ? 32n : 64n;
    const signed = type.name === "int" || type.name === "int64";
    return signed ? { minimum: -(1n << (bits - 1n)), maximum: (1n << (bits - 1n)) - 1n }
        : { minimum: 0n, maximum: (1n << bits) - 1n };
}

/**
 * lexerが受理する10進整数の原文を解析する。単項負号を別に渡し、最小負数も受理する。
 * @throws {SyntaxError} 整数以外の原文の場合。
 * @throws {RangeError} 対象の整数型の範囲を超える場合。
 */
export function parseServerIntegerLiteral(text: string, type: ServerIntegerType, negative = false): bigint {
    if (!/^[0-9]+$/.test(text)) {
        throw new SyntaxError(`整数リテラルではありません: ${text}`);
    }
    const value = BigInt(text) * (negative ? -1n : 1n);
    const range = getServerIntegerRange(type);
    if (value < range.minimum || value > range.maximum) {
        throw new RangeError(`${type.name}の整数範囲を超えています: ${negative ? "-" : ""}${text}`);
    }
    return value;
}

/** 型の再帰は宣言の同一性で打ち切り、借用と診断用errorを含む値は複製しない。 */
export function canCloneServerType(type: ServerType, declarations: ServerDeclarationAnalysis): boolean {
    const visited = new Set<object>();
    const check = (current: ServerType): boolean => {
        if (current.kind === "borrow" || current.kind === "mutBorrow" || current.kind === "error") {
            return false;
        }
        if (current.kind === "class") {
            if (visited.has(current.declaration)) {
                return true;
            }
            visited.add(current.declaration);
            const signature = declarations.classes.get(current.declaration.name);
            return signature !== undefined && [...signature.fields.values()].every(field => check(field.type));
        }
        return current.kind === "list" || current.kind === "option" ? check(current.target) : true;
    };
    return check(type);
}

/** 直接のフィールドとOptionを通る無限サイズの型を拒否する。list・識別子は間接格納として止める。 */
export function validateServerOwnedTypes(declarations: ServerDeclarationAnalysis): readonly PythonDiagnostic[] {
    const diagnostics: PythonDiagnostic[] = [];
    const complete = new Set<object>();
    const active = new Set<object>();
    const visit = (type: ServerType): void => {
        if (type.kind === "option") {
            visit(type.target);
        }
        else if (type.kind === "class" && !complete.has(type.declaration)) {
            if (active.has(type.declaration)) {
                diagnostics.push({ node: type.declaration, charPos: type.declaration.charPos,
                    message: `固定フィールドの所有型が再帰して無限サイズになります: ${type.declaration.name}` });
                return;
            }
            active.add(type.declaration);
            for (const field of declarations.classes.get(type.declaration.name)?.fields.values() ?? []) {
                visit(field.type);
            }
            active.delete(type.declaration);
            complete.add(type.declaration);
        }
    };
    for (const signature of declarations.classes.values()) {
        visit({ kind: "class", declaration: signature.declaration });
    }
    return diagnostics;
}
