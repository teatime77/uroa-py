/**
 * Formalの1-Cの解析結果・借用・寿命・操作表。borrow.tsとRust生成で使う型の契約。
 */
import type { AbstractSyntaxNode, App, BlockStatement, Fn, RefVar, Term, Variable, FormalBorrowWithStatement } from "./syntax.js";
import type { PythonDiagnostic } from "./semantic.js";
import type { FormalType } from "./formal-semantic.js";
import type { FormalBodyAnalysis, FormalFlowState, FormalMemoryOperation, FormalOwnershipAnalysis, FormalPlace, FormalVariable } from "./formal-types.js";
import type { FormalStoreResolveStatement } from "./syntax.js";


/** 同時に複数持てる読取り借用と、一つだけ持てる排他的な可変借用。 */
export type FormalBorrowKind = "shared" | "mutable";


/**
 * 借用の終了位置。呼出しの引数評価開始から復帰まで、関数本体、明示ブロックを区別する。
 * 最終使用位置まで寿命を縮める推論は初期版では行わない。
 */
export interface FormalBorrowScope {
    /** 一つの解析内で一意な番号。実行時アドレスではない。 */
    id: number;
    /** 対応する寿命の種類。 */
    kind: "call" | "function" | "block";
    /**
     * 呼出し、関数、借用with、またはストアの解決with。
     */
    node: App | Fn | FormalBorrowWithStatement | FormalStoreResolveStatement;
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
 * formal-bodyの1-C用の型解決後に、borrow.tsが所有元と寿命を結び付ける。
 * 借用を未対応として拒否した1-Bの診断を無視して作る結果ではない。
 */
export interface FormalBorrowBodyAnalysis extends FormalBodyAnalysis {
    /** 関数、呼出し、借用withの範囲。 */
    scopes: ReadonlyMap<AbstractSyntaxNode, FormalBorrowScope>;
    /** Borrow/MutBorrow型の仮引数。呼出し元で所有者の生存と引数間の競合を検査する。 */
    parameterBorrows: ReadonlyMap<Variable, FormalBorrow>;
    /** 明示したborrow式、with、メソッドself等が作る借用。型は既存のtypesへ保持する。 */
    borrows: ReadonlyMap<AbstractSyntaxNode, FormalBorrow>;
    /** 添字を評価する間、先に評価したコンテナの配置・寿命を保つ短い読取り借用。 */
    indexBorrows: ReadonlyMap<App, FormalBorrow>;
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
        /**
         * コンテナ評価後の添字評価前、またはストア評価後のハンドル評価前に開始する。
         * 省略時は値評価の直後。解決中のストアをハンドルの評価からも保護する。
         */
        phase?: "before-index" | "before-handle";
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
        /** 添字評価後、または複合代入のRHS評価後で格納前に終了する。省略時は範囲終了。 */
        phase?: "after-index" | "before-store";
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
 * 1-Cまでの検査結果。1-Dのストア、1-Eの例外・一般のwith、Rust生成への接続は含めない。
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
