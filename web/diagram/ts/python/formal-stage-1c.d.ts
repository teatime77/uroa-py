/**
 * Formalの1-Cで追加する借用構文・本体解析・借用検査・終了操作の宣言。
 * 実装時は構文をsyntax/parser、本体をformal-body、検査をownershipへ接続する。
 * 実行用モジュールは提供しない。共通VM側の対応する宣言はformal_borrows.hに置く。
 */
import { Statement } from "./syntax.js";
import type {
    AbstractSyntaxNode, App, BlockStatement, Fn, RefVar, Term, Variable
} from "./syntax.js";
import type { PythonDiagnostic } from "./semantic.js";
import type { FormalDeclarationAnalysis, FormalType } from "./formal-semantic.js";
import type {
    FormalBodyAnalysis, FormalFlowState, FormalMemoryOperation, FormalOwnershipAnalysis,
    FormalPlace, FormalVariable
} from "./formal-types.js";

/** 同時に複数持てる読取り借用と、一つだけ持てる排他的な可変借用。 */
export type FormalBorrowKind = "shared" | "mutable";

/**
 * with borrow(source) as name: / with borrow_mut(source) as name: の専用AST。
 * formalでだけ受理する。一般のwith、複数のas、任意のコンテキストマネージャーは含めない。
 */
export declare class FormalBorrowWithStatement extends Statement {
    /** borrowまたはborrow_mutで指定した種別。 */
    readonly kind: FormalBorrowKind;
    /** 一度だけ評価し、正規化した所有元へ結び付ける対象式。 */
    readonly source: Term;
    /** ブロック内でだけ有効な別名。外側の既存変数への代入にはしない。 */
    readonly binding: RefVar;
    /** 借用が有効な文列。 */
    readonly block: BlockStatement;

    /** 型名や所有値を生成せず、種別・対象・別名・本体を保持する。 */
    constructor(kind: FormalBorrowKind, source: Term, binding: RefVar, block: BlockStatement);

    /** 対象・別名・本体を構文順に返し、親参照と元位置の走査へ参加する。 */
    get children(): AbstractSyntaxNode[];

    /** 借用種別・as・字下げを保って元の構文へ戻す。 */
    toString(): string;
}

/**
 * 借用の終了位置。呼出しの引数評価開始から復帰まで、関数本体、明示ブロックを区別する。
 * 最終使用位置まで寿命を縮める推論は初期版では行わない。
 */
export interface FormalBorrowScope {
    /** 一つの解析内で一意な番号。実行時アドレスではない。 */
    id: number;
    /** 対応する寿命の種類。 */
    kind: "call" | "function" | "block";
    /** 呼出し、関数、または借用with。 */
    node: App | Fn | FormalBorrowWithStatement;
    /** この寿命を包含する範囲。 */
    parent: FormalBorrowScope | undefined;
}

/**
 * 将来の組込みAPIが供給するガード寿命の依存先。Pythonから自由に作成・解除できない。
 * 1-Cは借用がこの範囲を越えないことを検査し、実ロック・ストア解決の導入は後続段階に残す。
 */
export interface FormalGuardLifetime {
    /** 解析内のガードの同一性。 */
    id: number;
    /** ガードを取得する元のノード。 */
    node: AbstractSyntaxNode;
    /** 借用を保持できる最大の範囲。 */
    scope: FormalBorrowScope;
}

/** 所有元と期限を持つ一つの借用。別名や再借用をたどって所有者を見失わない。 */
export interface FormalBorrow {
    /** 解析内で一意な番号。 */
    id: number;
    /** 読取りまたは排他的可変。 */
    kind: FormalBorrowKind;
    /** 元の所有変数・一時値へ正規化した対象。借用別名を独立した所有者にはしない。 */
    place: FormalPlace;
    /** 仮引数、明示したborrow、暗黙のメソッドself、または借用with。 */
    origin: AbstractSyntaxNode;
    /** 遅くともこの範囲の終了時に失効する。 */
    scope: FormalBorrowScope;
    /** 再借用元。子の寿命は親を越えず、sharedからmutableへ昇格しない。 */
    parent: FormalBorrow | undefined;
    /** 存在する場合、親の借用に加えてこのガードの寿命にも依存する。 */
    guard: FormalGuardLifetime | undefined;
}

/**
 * 1-Bの本体型を基に、借用式・借用仮引数・ブロック別名を解決した結果。
 * 実装時はformal-bodyへborrow/borrow_mut/借用withの処理を追加してから生成する。
 * 現行の1-B解析へ借用構文を渡し、その診断を無視して作る結果ではない。
 */
export interface FormalBorrowBodyAnalysis extends FormalBodyAnalysis {
    /** 関数、呼出し、借用withの範囲。 */
    scopes: ReadonlyMap<AbstractSyntaxNode, FormalBorrowScope>;
    /** Borrow/MutBorrow型の仮引数。呼出し元で所有者の生存と引数間の競合を検査する。 */
    parameterBorrows: ReadonlyMap<Variable, FormalBorrow>;
    /** 明示したborrow式、with、メソッドself等が作る借用。型は既存のtypesへ保持する。 */
    borrows: ReadonlyMap<AbstractSyntaxNode, FormalBorrow>;
    /** withの別名を保持する局所スロット。名前の有効性は借用範囲で検査する。 */
    bindings: ReadonlyMap<FormalVariable, FormalBorrow>;
    /** 借用経由の名前・フィールド・要素アクセスに対応する借用元。 */
    through: ReadonlyMap<Term, FormalBorrow>;
    /** ガードに依存する借用の寿命上限。実OS資源やロックの実装ではない。 */
    guards: ReadonlyMap<AbstractSyntaxNode, FormalGuardLifetime>;
}

/** 所有権と借用の状態を同じ制御フロー上で検査する。 */
export interface FormalBorrowFlowState {
    /** 1-Bの初期化・move・Optionの状態。借用経由の更新も反映する。 */
    ownership: FormalFlowState;
    /** この経路で有効な借用。合流では一部経路で残る借用も競合対象にする。 */
    active: ReadonlySet<FormalBorrow>;
    /** 再借用の間、元の可変借用からの通常アクセスを停止する。 */
    suspended: ReadonlySet<FormalBorrow>;
    /** 有効なガード。借用の使用には依存する全ガードの生存が必要。 */
    guards: ReadonlySet<FormalGuardLifetime>;
}

/** 借用と競合する操作を、通常の所有元アクセスと借用経由のアクセスに分けて検査する。 */
export interface FormalBorrowAccess {
    /** 元の操作位置。 */
    node: AbstractSyntaxNode;
    /** 正規化した対象。 */
    place: FormalPlace;
    /** resizeはlistの再配置やpop、Optionのtake等、子の配置・寿命が変わる操作も含む。 */
    kind: "read" | "write" | "move" | "drop" | "replace" | "resize";
    /** undefinedなら所有者から直接アクセスする。指定時はその借用の権限と停止状態を検査する。 */
    through: FormalBorrow | undefined;
}

/** 1-Bの操作と借用の開始・終了を、同じ評価順・終了順に配置する。 */
export type FormalBorrowOperation = FormalMemoryOperation
    | {
        /** 評価を完了した対象から借用を開始する。所有権は移さない。 */
        kind: "borrow" | "reborrow";
        /** 操作位置。 */
        node: AbstractSyntaxNode;
        /** 再借用ではparentが必須。 */
        borrow: FormalBorrow;
    }
    | {
        /** 子の借用を先に終了し、最後の子の終了後に元の可変借用を再開する。 */
        kind: "end-borrow";
        /** 通常終了、return、break/continue、または失敗の位置。 */
        node: AbstractSyntaxNode;
        /** 終了する借用。対象の本体はdropしない。 */
        borrow: FormalBorrow;
        /** 短絡・分岐・引数評価途中の失敗では、開始済みの場合だけ終了する。 */
        ifActive: boolean;
    };

/**
 * 元のASTと一組で使う1-Cの操作表。1-Bの表へ機械的に後付けせず、評価・失敗位置ごとに揃える。
 * 子のend-borrow、親のend-borrow、対象のdropの順を守り、ガード解放前に依存借用を全て終える。
 */
export interface FormalBorrowPlan {
    /** 引数はソース順に評価し、先に得た借用は後続引数の評価中も有効とする。 */
    operations: ReadonlyMap<AbstractSyntaxNode, readonly FormalBorrowOperation[]>;
    /** 呼出し・with・関数の正常終了と早期脱出。 */
    normalCleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalBorrowOperation[]>;
    /** 開始済みの借用だけを終了してから、構築済みの所有値を解放する。 */
    errorCleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalBorrowOperation[]>;
}

/**
 * 1-Cまでの検査結果。1-Dのストア、1-Eの例外・一般のwith、VM/Rust生成への接続は含めない。
 * diagnosticsが空でも実行許可・自動証明済みの印にはしない。
 */
export interface FormalBorrowAnalysis {
    /** 通常教材の解析と区別する。 */
    profile: "formal";
    /** 借用の検査までの段階。 */
    phase: "borrows";
    /** 借用を含めた本体の型・名前解決。 */
    body: FormalBorrowBodyAnalysis;
    /** 借用の効果も反映して検査した1-Bの所有権結果。 */
    ownership: FormalOwnershipAnalysis;
    /** 各ノードの直前・正常終了後の状態。 */
    before: ReadonlyMap<AbstractSyntaxNode, FormalBorrowFlowState>;
    /** 正常終了しないノードに、使用可能な後続状態を作らない。 */
    after: ReadonlyMap<AbstractSyntaxNode, FormalBorrowFlowState>;
    /** 生成時にはこの統合表を使い、ownership.memoryの操作を二重に実行しない。 */
    memory: FormalBorrowPlan;
    /** 前段の型・所有権診断も含む。 */
    diagnostics: readonly PythonDiagnostic[];
}

/**
 * 借用構文、借用仮引数、withの別名、メソッドselfを本体の型・所有元へ結び付ける宣言。
 * borrow/borrow_mutは静的な組込み名とし、再定義・別名化を拒否する。
 * r = borrow(x)の保存は認めず、引数またはwithの別名へだけ束縛する。
 */
export declare class FormalBorrowBodyAnalyzer {
    /** 1-Aの宣言と署名。 */
    private readonly declarations: FormalDeclarationAnalysis;

    /** 前段の診断を保持し、構文解析・型解決の失敗を無視しない。 */
    constructor(declarations: FormalDeclarationAnalysis);

    /** 関数内の別名が範囲外で再利用される場合も、元の借用へ解決して後段で診断できるようにする。 */
    analyze(): FormalBorrowBodyAnalysis;
}

/**
 * M3〜M5・M9を中心に、所有権と借用を同じ経路で検査する宣言。
 * 同じ所有元の別フィールド・添字も重なり得るものとして保守的に扱う。
 * 所有値を返すこと、関数内で作った値をMutBorrow経由で格納することは許す。
 */
export declare class FormalBorrowChecker {
    /** 借用を解決した本体。 */
    private readonly body: FormalBorrowBodyAnalysis;

    /** 借用を未対応として拒否した1-B結果を単に再利用せず、所有操作と合わせて検査する。 */
    constructor(body: FormalBorrowBodyAnalysis);

    /** 競合、寿命超過、借用の格納・返却・コピー、停止した親の使用を診断する。 */
    analyze(): FormalBorrowAnalysis;

    /** 同じ関数内のブロック順と、呼出し・明示ブロックの包含関係を検査する。 */
    private checkBlock(block: BlockStatement, state: FormalBorrowFlowState): FormalBorrowFlowState;

    /** 既存の重複借用・対象の初期化・親とガードの生存を開始前に検査する。 */
    private checkBorrow(borrow: FormalBorrow, state: FormalBorrowFlowState): FormalBorrowFlowState;

    /** 親の権限を越える再借用を拒否し、可変の親からの通常アクセスを停止する。 */
    private checkReborrow(borrow: FormalBorrow, state: FormalBorrowFlowState): FormalBorrowFlowState;

    /** 借用中の移動・破棄・上書き・再確保と、他の経路からの競合アクセスを検査する。 */
    private checkAccess(access: FormalBorrowAccess, state: FormalBorrowFlowState): void;

    /** borrowに含まれる全ての親とガードの有効範囲内であることを検査する。 */
    private checkLifetime(borrow: FormalBorrow, scope: FormalBorrowScope, node: AbstractSyntaxNode): void;

    /** フィールド・要素・大域・戻り値等への借用の逃避を拒否する。 */
    private checkEscape(type: FormalType, node: AbstractSyntaxNode): void;

    /** 全到達経路の所有状態と借用を合流し、ループの次の反復にも適用する。 */
    private mergeStates(states: readonly FormalBorrowFlowState[]): FormalBorrowFlowState;

    /** 内側の借用から終了し、失敗経路では開始済みの操作だけを終了する。 */
    private cleanup(node: AbstractSyntaxNode, state: FormalBorrowFlowState,
        scope: FormalBorrowScope): readonly FormalBorrowOperation[];
}

/**
 * 借用別名を元の所有元へ正規化した二つの場所が重なり得るかを判定する宣言。
 * 初期版では同じ根は重なる。借用仮引数間の非競合条件は呼出し側で保証する。
 */
export declare function formalPlacesMayOverlap(left: FormalPlace, right: FormalPlace): boolean;

/** 型引数やクラスの所有フィールドに借用が隠れていないか、宣言の再帰を打ち切って調べる。 */
export declare function containsFormalBorrow(type: FormalType, declarations: FormalDeclarationAnalysis): boolean;

/** 1-Aの署名を利用し、1-Cの本体の型・借用元を解決する予定の入口。 */
export declare function analyzeFormalBorrowBodies(declarations: FormalDeclarationAnalysis): FormalBorrowBodyAnalysis;

/** 借用・所有権・初期化とその終了処理を一体で検査する予定の入口。 */
export declare function analyzeFormalBorrows(body: FormalBorrowBodyAnalysis): FormalBorrowAnalysis;

/**
 * formalソースの構文・宣言・型・所有権・借用を順に検査する予定の同期入口。
 * parserへの借用withの追加は実装時に行う。VM起動・コード生成・Rust生成は行わない。
 * @throws {SyntaxError} 構文が不正な場合。意味エラーはdiagnosticsへ蓄積する。
 */
export declare function analyzeFormalStage1C(source: string): FormalBorrowAnalysis;
