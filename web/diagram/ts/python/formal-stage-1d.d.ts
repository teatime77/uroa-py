/**
 * Formalの1-Dで追加する型付きストア・弱参照の解析と操作表の宣言。
 * 実装時はformal-semantic/formal-bodyへStoreの型・組込み解決を、borrowへ解決結果の寿命検査を接続する。
 * 実行用モジュールは提供しない。実行時のストアとハンドルは第2段階でRustへ接続する。
 */
import { Statement } from "./syntax.js";
import type {
    AbstractSyntaxNode, App, BlockStatement, RefVar, Term
} from "./syntax.js";
import type { PythonDiagnostic } from "./semantic.js";
import type { FormalDeclarationAnalysis, FormalType } from "./formal-semantic.js";
import type { FormalPlace, FormalVariable } from "./formal-types.js";
import type {
    FormalBorrow, FormalBorrowAnalysis, FormalBorrowBodyAnalysis, FormalBorrowFlowState,
    FormalBorrowKind, FormalBorrowOperation, FormalBorrowScope, FormalGuardLifetime
} from "./borrow-types.js";

/**
 * Store[T]はスロット列と格納値を単一所有する。コピー・cloneで登録対象やストアIDを複製しない。
 * 移動では同じストアの同一性を維持し、破棄では全ハンドルを失効させる。
 * storeという型区分は宣言のみ。現行の型注釈の解決表へStore名を登録する処理はまだない。
 */
export type FormalStoreType = {
    /**
     * 借用・WeakRef・ObjectIDとは異なる所有型。
     */
    kind: "store";
    /**
     * 借用やerrorを含まない、スロットが所有する値の型。
     */
    target: FormalType;
};

/**
 * 比較・診断用の内部ハンドル値。Pythonから数値フィールドを組み立てるAPIは提供しない。
 * JS Numberへ丸めず、storeId/index/generationはRustのu64相当の整数として扱う。
 * コピー・cloneで識別子を変えず、対象やストアの寿命を延長しない。ObjectIDへ変換しない。
 */
export interface FormalWeakHandle {
    /**
     * 型付きの参照先。実行時のアドレスではない。
     */
    readonly target: FormalType;
    /**
     * 再利用しないストアID。0は無効。
     */
    readonly storeId: bigint;
    /**
     * スロット番号。コンテナの再配置で意味を変えない。
     */
    readonly index: bigint;
    /**
     * 登録時の世代番号。0は無効。
     */
    readonly generation: bigint;
}

/**
 * with store.resolve(handle) as candidate: / resolve_mut版の専用AST。
 * 本体は常に実行し、candidate.is_some()またはis not Noneで成功を確認した経路だけcandidate.valueを使う。
 * candidateは内部の任意借用結果であり、通常の保存可能なOption[Borrow[T]]にはしない。
 */
export declare class FormalStoreResolveStatement extends Statement {
    /**
     * 読取り解決か可変解決か。
     */
    readonly kind: FormalBorrowKind;
    /**
     * 一度だけ評価するStore[T]の式。
     */
    readonly store: Term;
    /**
     * ストアの評価後、一度だけ評価するWeakRef[T]の式。
     */
    readonly handle: Term;
    /**
     * このwithの中でだけ有効な解決結果の別名。
     */
    readonly binding: RefVar;
    /**
     * 有効・無効の双方を扱う文列。
     */
    readonly block: BlockStatement;

    /**
     * @brief 解決種別・ストア・ハンドル・別名・本体を保持する。
     * @param kind sharedならresolve、mutableならresolve_mut。
     * @param store 型付きストアの式。
     * @param handle その要素型を対象とする弱参照の式。
     * @param binding 範囲内だけで有効な解決結果の別名。
     * @param block 存在確認と対象へのアクセスを行う文列。
     */
    constructor(kind: FormalBorrowKind, store: Term, handle: Term, binding: RefVar, block: BlockStatement);

    /**
     * @brief ストア・ハンドル・別名・本体を構文上の評価順で返す。
     * @return 親参照と元位置の走査へ含める直接の子ノード。
     */
    get children(): AbstractSyntaxNode[];

    /**
     * @brief resolveまたはresolve_mutの専用withを再生成する。
     * @return 解決種別・別名・本体の字下げを保ったPythonソース。
     */
    toString(): string;
}

/**
 * 一つの解決結果と、ストア・対象・ガードに依存する寿命。
 * ストアの借用は解決前からwith終了まで、対象の借用は成功経路でだけ有効とする。
 * 初期版は同じストアの別スロットも重なるものとし、借用中の挿入・削除・再配置・破棄を拒否する。
 */
export interface FormalStoreResolution {
    /**
     * 解析内で一意な番号。実行時のストアIDではない。
     */
    id: number;
    /**
     * 対応する専用with。
     */
    node: FormalStoreResolveStatement;
    /**
     * 検査・操作の対象となる所有ストアの場所。
     */
    store: FormalPlace;
    /**
     * 評価済みハンドルを保持する元の式。
     */
    handle: Term;
    /**
     * Store[T]・WeakRef[T]・解決先で一致させるT。
     */
    target: FormalType;
    /**
     * 解決結果の別名。フィールド・大域・戻り値へ保存できない内部値。
     */
    binding: FormalVariable;
    /**
     * 解決結果と借用の最大の範囲。
     */
    scope: FormalBorrowScope;
    /**
     * 検査開始から対象の借用終了まで保持するストアの借用。
     */
    storeBorrow: FormalBorrow;
    /**
     * 成功を確認した経路でのみ開始できる対象の借用。
     */
    targetBorrow: FormalBorrow;
    /**
     * 共有ストアなら必須の、ホストが供給するロックガードの寿命。
     */
    guard: FormalGuardLifetime | undefined;
}

/**
 * 型付きのストア組込み。Store()は注釈等からTを得る。insertはWeakRef[T]を返す。
 * takeはOption[T]、removeはboolを返し、いずれも成功した削除で旧ハンドルを失効させる。
 * weak_ref(candidate.value)は成功した解決先の全体にだけ許し、未登録の局所値やその一部からは作らない。
 */
export type FormalStoreCall =
    | {
        /**
         * 空の所有ストアを生成する。
         */
        kind: "new-store";
        /**
         * ストアの要素型。
         */
        type: FormalStoreType;
    }
    | {
        /**
         * 所有値を格納する。
         */
        kind: "store-insert";
        /**
         * 格納先。
         */
        store: Term;
        /**
         * 新しい一時所有値または明示的なmove/clone。
         */
        value: Term;
        /**
         * 格納するT。
         */
        target: FormalType;
    }
    | {
        /**
         * 削除して所有値を返すか、破棄する。
         */
        kind: "store-take" | "store-remove";
        /**
         * 検査するストア。
         */
        store: Term;
        /**
         * 検査する弱参照。
         */
        handle: Term;
        /**
         * 対象のT。
         */
        target: FormalType;
    }
    | {
        /**
         * 生存中の登録対象から識別子をコピーする。
         */
        kind: "store-weak-ref";
        /**
         * 成功を確認した解決結果。
         */
        resolution: FormalStoreResolution;
        /**
         * candidate.valueを指す式。一部分のフィールド等は認めない。
         */
        value: Term;
    };

/**
 * Storeの型・組込み・解決withを含めて本体を解決した結果。
 * 実装時に既存の型・署名・本体解析を拡張して作り、未対応の1-C診断を捨てて後付けしない。
 */
export interface FormalStoreBodyAnalysis extends FormalBorrowBodyAnalysis {
    /**
     * ストアを指す式とその要素型。
     */
    storeTypes: ReadonlyMap<Term, FormalStoreType>;
    /**
     * 専用の静的組込み呼出し。
     */
    storeCalls: ReadonlyMap<App, FormalStoreCall>;
    /**
     * スコープ付きの解決結果。
     */
    resolutions: ReadonlyMap<FormalStoreResolveStatement, FormalStoreResolution>;
    /**
     * candidateの検査、valueへのアクセス、weak_refの元を結び付ける表。
     */
    resolvedAccesses: ReadonlyMap<Term, FormalStoreResolution>;
}

/**
 * 世代や生存を静的に推測せず、実行時の解決結果を検査した経路だけsomeとする。
 */
export interface FormalStoreFlowState {
    /**
     * 1-Cと共有する所有・借用・ガードの状態。
     */
    borrows: FormalBorrowFlowState;
    /**
     * 内部解決結果の存在確認。合流では全到達経路で確認できた事実だけを残す。
     */
    resolutions: ReadonlyMap<FormalStoreResolution, "some" | "none" | "unknown">;
}

/**
 * 所有・借用と統合する1-Dの操作。各APIは全ての失敗する検査・確保を終えてから所有権を移す。
 * dropは既存の中間操作を使い、所有部分木内のストアも登録解除してから解放する契約をRust生成へ渡す。
 */
export type FormalStoreOperation = FormalBorrowOperation
    | {
        /**
         * 空のストアを生成する。
         */
        kind: "new-store";
        /**
         * 元位置。
         */
        node: AbstractSyntaxNode;
        /**
         * 要素型。
         */
        type: FormalStoreType;
        /**
         * 空の所有先。
         */
        output: FormalPlace;
    }
    | {
        /**
         * 成功時に値を移して登録する。
         */
        kind: "store-insert";
        /**
         * 元位置。
         */
        node: AbstractSyntaxNode;
        /**
         * 所有ストア。
         */
        store: FormalPlace;
        /**
         * 移す値の所有先。
         */
        input: FormalPlace;
        /**
         * WeakRef[T]の出力先。
         */
        output: FormalPlace;
    }
    | {
        /**
         * 確認済みの登録対象から弱参照を作る。
         */
        kind: "store-weak-ref";
        /**
         * 元位置。
         */
        node: AbstractSyntaxNode;
        /**
         * 生存確認済みの解決結果。
         */
        resolution: FormalStoreResolution;
        /**
         * 識別子の出力先。
         */
        output: FormalPlace;
    }
    | {
        /**
         * ストアID・型・添字・世代・生存を検査する。
         */
        kind: "store-resolve";
        /**
         * 元位置。
         */
        node: AbstractSyntaxNode;
        /**
         * Noneまたは内部借用結果を受け取る、保存不可の解決先。
         */
        resolution: FormalStoreResolution;
    }
    | {
        /**
         * 旧ハンドルを失効させて取出しまたは破棄する。
         */
        kind: "store-take" | "store-remove";
        /**
         * 元位置。
         */
        node: AbstractSyntaxNode;
        /**
         * 所有ストア。
         */
        store: FormalPlace;
        /**
         * 評価済みのWeakRef[T]。
         */
        handle: FormalPlace;
        /**
         * Option[T]またはboolの出力先。
         */
        output: FormalPlace;
    }
    | {
        /**
         * 解決先の子の借用終了後、ストアの借用終了前に内部ビューを失効させる。
         */
        kind: "end-store-resolve";
        /**
         * 正常・失敗・早期脱出の位置。
         */
        node: AbstractSyntaxNode;
        /**
         * 閉じる解決結果。
         */
        resolution: FormalStoreResolution;
        /**
         * 引数評価・解決開始の途中で失敗した場合は、開始済みのものだけ終了する。
         */
        ifActive: boolean;
    };

/**
 * 元のASTと一組で使う、世代管理と借用・所有値の終了順序を揃えた操作表。
 */
export interface FormalStorePlan {
    /**
     * ソースの評価位置に対応する操作。
     */
    operations: ReadonlyMap<AbstractSyntaxNode, readonly FormalStoreOperation[]>;
    /**
     * 子の借用、解決ビュー、ストアの借用、所有値の順に終了する。
     */
    normalCleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalStoreOperation[]>;
    /**
     * 開始済みの解決と構築済みの所有値だけを終了する。
     */
    errorCleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalStoreOperation[]>;
}

/**
 * 1-Dまでの解析結果。例外構文・実OSロック・コード生成・実行接続・自動証明の完了を意味しない。
 */
export interface FormalStoreAnalysis {
    /**
     * 通常教材と区別するプロファイル。
     */
    profile: "formal";
    /**
     * 型付きストアの検査までの段階。
     */
    phase: "stores";
    /**
     * ストア・解決元を含む型と名前の解析結果。
     */
    body: FormalStoreBodyAnalysis;
    /**
     * 解決の成功経路・終了処理を反映して検査した所有権・借用の結果。
     */
    borrow: FormalBorrowAnalysis;
    /**
     * 各ノードの直前の状態。
     */
    before: ReadonlyMap<AbstractSyntaxNode, FormalStoreFlowState>;
    /**
     * 正常に続行するノードの後の状態。
     */
    after: ReadonlyMap<AbstractSyntaxNode, FormalStoreFlowState>;
    /**
     * 生成時はこの統合表を使い、borrow.memoryの操作を二重に実行しない。
     */
    memory: FormalStorePlan;
    /**
     * 前段を含めた型・所有権・寿命等の診断。
     */
    diagnostics: readonly PythonDiagnostic[];
}

/**
 * @brief Store[T]とWeakRef[T]の型・静的組込み・解決withを既存の本体解析へ統合する予定のクラス。
 */
export declare class FormalStoreBodyAnalyzer {
    /**
     * 1-Aで解決した宣言・署名。実装時にはStoreの注釈解決も含める。
     */
    private readonly declarations: FormalDeclarationAnalysis;

    /**
     * @brief 既存の宣言と診断を引き継ぎ、ストア操作の本体解析を準備する。
     * @param declarations Storeの注釈も含めて解決する宣言・署名の解析結果。
     */
    constructor(declarations: FormalDeclarationAnalysis);

    /**
     * @brief Store[T]、WeakRef[T]、内部解決結果の型・対象・借用範囲を結び付ける。
     * @return 前段の診断とストア操作の解決結果を含む本体解析結果。
     */
    analyze(): FormalStoreBodyAnalysis;
}

/**
 * @brief 登録・世代管理・成功確認を、1-Cの所有権・借用と同じフローで検査する予定のクラス。
 */
export declare class FormalStoreChecker {
    /**
     * 型付きストアと解決先を含む本体。
     */
    private readonly body: FormalStoreBodyAnalysis;

    /**
     * @brief 型とストア操作の解決結果を引き継ぐ。
     * @param body 前段の診断・ストア型・解決結果を持つ本体解析結果。
     */
    constructor(body: FormalStoreBodyAnalysis);

    /**
     * @brief move、登録、成功分岐、削除、借用終了を一体で検査する。
     * @return 元位置付きの診断・フロー状態・統合操作表を持つ1-Dの結果。
     */
    analyze(): FormalStoreAnalysis;

    /**
     * @brief 登録する値の型・所有元・競合借用と、失敗時の所有権保持を検査する。
     * @param app insertの呼出し位置。
     * @param state 登録直前の所有・借用・解決の状態。
     */
    private checkInsert(app: App, state: FormalStoreFlowState): void;

    /**
     * @brief 解決の型・ストア借用・ガード寿命と、対象を使う前の存在確認を検査する。
     * @param resolution 対象と寿命を結び付けた解決結果。
     * @param state 解決または参照直前のフロー状態。
     */
    private checkResolution(resolution: FormalStoreResolution, state: FormalStoreFlowState): void;

    /**
     * @brief 未登録値や登録対象の一部分からweak_refを作る操作を拒否する。
     * @param value 弱参照を生成しようとする式。
     * @param state 登録対象への借用と存在確認の状態。
     */
    private checkWeakRef(value: Term, state: FormalStoreFlowState): void;

    /**
     * @brief 解決結果の内部借用の保存・返却・範囲外使用と、Storeのコピー・cloneを拒否する。
     * @param node 検査する代入・返却・呼出し等の位置。
     * @param state 対象位置のフロー状態。
     */
    private checkEscape(node: AbstractSyntaxNode, state: FormalStoreFlowState): void;

    /**
     * @brief 所有部分木の破棄前にストアの借用と登録解除の順序を検査する。
     * @param place 破棄する所有値の格納先。
     * @param state 破棄直前のフロー状態。
     */
    private checkDrop(place: FormalPlace, state: FormalStoreFlowState): void;
}

/**
 * @brief Store[T]の要素型を取得する。
 * @param type 調べる型。
 * @return StoreならT。それ以外ならundefined。
 */
export declare function getFormalStoreElementType(type: FormalType): FormalType | undefined;

/**
 * @brief 型引数や所有フィールドに借用・errorを含まない、登録可能な型かを調べる。
 * @param type スロットが所有する型。
 * @param declarations クラスの所有フィールドを調べる宣言と署名。
 * @return 登録する型として有効ならtrue。型の再帰は宣言の同一性で打ち切る。
 */
export declare function canStoreFormalType(type: FormalType, declarations: FormalDeclarationAnalysis): boolean;

/**
 * @brief ストア・弱参照・専用withを含めて本体を型解決する予定の入口。
 * @param declarations Storeも含めて解決する宣言と署名。
 * @return 前段の診断を保持した、ストア操作を含む本体解析結果。
 */
export declare function analyzeFormalStoreBodies(declarations: FormalDeclarationAnalysis): FormalStoreBodyAnalysis;

/**
 * @brief 型付きストアを所有・借用・存在確認と同じフローで検査する予定の入口。
 * @param body 解決済みの型・ストア・弱参照・スコープを持つ本体。
 * @return 1-Dまでの診断・状態・統合操作表。
 */
export declare function analyzeFormalStores(body: FormalStoreBodyAnalysis): FormalStoreAnalysis;

/**
 * @brief formalソースの1-A〜1-Dを同期で解析する予定の入口。
 * @param source 解析するPythonソース文字列。
 * @return ストア・弱参照の検査までの結果。生成・実行・自動証明は行わない。
 * @throws {SyntaxError} 構文が不正な場合。意味エラーはdiagnosticsへ蓄積する。
 */
export declare function analyzeFormalStage1D(source: string): FormalStoreAnalysis;
