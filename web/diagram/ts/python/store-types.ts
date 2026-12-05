/**
 * Formalの1-Dのストア型・解決結果・中間操作と、Rust生成へ渡す実行時契約。
 */
import type { AbstractSyntaxNode, App, Term, FormalStoreResolveStatement } from "./syntax.js";
import type { PythonDiagnostic } from "./semantic.js";
import type { FormalDeclarationAnalysis, FormalType } from "./formal-semantic.js";
import type { FormalPlace, FormalVariable } from "./formal-types.js";
import type {
    FormalBorrow, FormalBorrowAnalysis, FormalBorrowBodyAnalysis, FormalBorrowFlowState,
    FormalBorrowOperation, FormalBorrowScope, FormalGuardLifetime
} from "./borrow-types.js";

/**
 * Store[T]はスロット列と格納値を単一所有する。コピー・cloneで登録対象やストアIDを複製しない。
 * 移動では同じストアの同一性を維持し、破棄では全ハンドルを失効させる。
 * ストアIDは0を使わず再利用しない。ID枯渇時は登録前に失敗し、周回させない。
 * 所有する親の上書き・dropでも部分木内のストアを失効させてから解放する。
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
     * 開始時の識別子を内部結果へコピーし、本体で元の変数が変わっても再評価しない。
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
         * insert(move(x))は独立したmoveの実行を遅延し、store-insertが成功時だけxを消費する。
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
 * 既存の型・署名・本体解析を拡張して作り、前段の診断も保持する。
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
 * insertは型・容量・深さ・確保・空きスロットを検査した後に所有inputを移す。失敗時はinputを保持する。
 * Copy型のinputは独立した値を格納し、WeakRefは識別子をそのままコピーする。
 * resolveはストアID・型・範囲・占有・世代を照合し、無効なら通常のNoneとする。
 * take/removeは世代を更新してから値を移動・解放する。世代は1から始め、u64上限到達時は永久欠番にする。
 * 世代の周回は禁止し、再配置でも識別子の意味を変えない。これらの動的検査は第2段階のRustで実装する。
 */
export type FormalStoreOperation = FormalBorrowOperation
    | {
        /**
         * 存在確認後に対象の借用を開始する。既に開始済みなら同じビューを使う。
         */
        kind: "store-borrow-value";
        /**
         * valueを読む評価位置。
         */
        node: AbstractSyntaxNode;
        /**
         * 型・元のストア借用・存在確認に結び付いた内部結果。
         */
        resolution: FormalStoreResolution;
    }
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
 * @brief Store[T]の要素型を取得する。
 * @param type 調べる型。
 * @return StoreならT、それ以外ならundefined。
 */
export function getFormalStoreElementType(type: FormalType): FormalType | undefined {
    return type.kind === "store" ? type.target : undefined;
}

/**
 * @brief 所有フィールドと型引数をたどり、ストアに登録できる型かを調べる。
 * @param type 登録する所有値の型。
 * @param declarations クラスフィールドを解決した宣言表。
 * @return 借用・内部解決結果・errorを含まず、フィールドも登録可能ならtrue。
 */
export function canStoreFormalType(type: FormalType, declarations: FormalDeclarationAnalysis): boolean {
    const visited = new Set<object>();
    /**
     * @brief クラスの再帰を宣言の同一性で打ち切り、格納できない型を検出する。
     * @param current 現在調べる型。
     * @return 所有する部分と型引数が登録可能ならtrue。
     */
    const visit = (current: FormalType): boolean => {
        if (["borrow", "mutBorrow", "resolution", "error"].includes(current.kind)) {
            return false;
        }
        if (current.kind === "class") {
            if (visited.has(current.declaration)) {
                return true;
            }
            visited.add(current.declaration);
            const signature = declarations.classes.get(current.declaration.name);
            return signature !== undefined && [...signature.fields.values()].every(field => visit(field.type));
        }
        return !("target" in current) || visit(current.target);
    };
    return visit(type);
}

