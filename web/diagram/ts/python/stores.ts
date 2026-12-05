/**
 * Formalの1-Dを既存の型・所有権・借用の解析へ統合し、Rust生成用の操作表を作る。
 */
import {
    AbstractSyntaxNode, App, BlockStatement, FormalStoreResolveStatement, RefVar, Statement, Term
} from "./syntax.js";
import { analyzeFormalDeclarations } from "./formal-semantic.js";
import type { FormalDeclarationAnalysis, FormalType } from "./formal-semantic.js";
import { FormalBorrowBodyAnalyzer, BorrowOwnershipChecker, containsFormalBorrow } from "./borrow.js";
import { getFormalValueMode } from "./formal-types.js";
import type {
    FormalFlowState, FormalPlace, FormalTemporary, FormalValueState, FormalVariable
} from "./formal-types.js";
import type { FormalBorrowAnalysis, FormalBorrowOperation, FormalBorrowScope } from "./borrow-types.js";
import { canStoreFormalType } from "./store-types.js";
import type {
    FormalStoreAnalysis, FormalStoreBodyAnalysis, FormalStoreCall, FormalStoreFlowState, FormalStoreOperation,
    FormalStoreResolution, FormalStoreType
} from "./store-types.js";

/**
 * 所有・Option事実と同じ経路で管理する更新可能な状態。
 */
type Flow = Map<FormalVariable | FormalTemporary, FormalValueState>;

/**
 * @brief 借用付きのストア型から所有対象の型を読む。
 * @param type 元の式の型。
 * @return Borrow/MutBorrowなら対象、それ以外なら元の型。
 */
function target(type: FormalType): FormalType {
    return type.kind === "borrow" || type.kind === "mutBorrow" ? type.target : type;
}

/**
 * Store・組込み・解決結果を、1-Cと同じ型解決と借用元の表へ結び付ける。
 */
export class FormalStoreBodyAnalyzer extends FormalBorrowBodyAnalyzer {
    /**
     * 解決withと内部結果の対応。
     */
    private readonly resolutions = new Map<FormalStoreResolveStatement, FormalStoreResolution>();
    /**
     * 別名宣言から解決元を探す表。
     */
    private readonly resolveBindings = new Map<FormalVariable, FormalStoreResolution>();
    /**
     * 存在確認・value・弱参照生成の元となるアクセス。
     */
    private readonly resolvedAccesses = new Map<Term, FormalStoreResolution>();
    /**
     * 静的に解決したストア呼出し。
     */
    private readonly storeCalls = new Map<App, FormalStoreCall>();

    /**
     * @brief 1-D用の型解決を有効にして宣言と診断を保持する。
     * @param declarations Storeも含めて解決した宣言・署名。
     */
    constructor(declarations: FormalDeclarationAnalysis) {
        super(declarations, true);
    }

    /**
     * @brief 前段の診断を保ち、ストアの型・呼出し・解決範囲を確定する。
     * @return ストアと解決結果を含む本体解析結果。
     */
    analyze(): FormalStoreBodyAnalysis {
        const body = super.analyze();
        const storeTypes = new Map<Term, FormalStoreType>();
        for (const [term, input] of body.types) {
            const type = target(input);
            if (type.kind === "store") {
                storeTypes.set(term, { kind: "store", target: type.target });
                if (!canStoreFormalType(type.target, this.declarations)) {
                    this.diagnostic(term, "Storeの要素型に借用・内部解決結果・未解決の型を含めることはできません");
                }
            }
        }
        return { ...body, storeTypes, storeCalls: this.storeCalls, resolutions: this.resolutions,
            resolvedAccesses: this.resolvedAccesses };
    }

    /**
     * @brief 元位置付きの本体診断を追加する。
     * @param node 問題のある元ノード。
     * @param message 診断内容。
     */
    private diagnostic(node: AbstractSyntaxNode, message: string): void {
        (this.result.diagnostics as { node: AbstractSyntaxNode; charPos: number; message: string }[])
            .push({ node, charPos: node.charPos, message });
    }

    /**
     * @brief 解決withへストア全体の借用と、成功後だけ使う対象の借用を付ける。
     * @param block 元の文列。
     * @param enclosing 外側の借用範囲。モジュール直下ならundefined。
     */
    protected block(block: BlockStatement, enclosing: FormalBorrowScope | undefined): void {
        for (const node of block.statements) {
            if (!(node instanceof FormalStoreResolveStatement)) {
                super.block(new BlockStatement([node]), enclosing);
                continue;
            }
            this.term(node.store, enclosing);
            const scope = this.scope(node, "block", enclosing);
            const store = this.place(node.store);
            const storeBorrow = this.loan(node, node.kind, store, scope, this.through.get(node.store));
            this.term(node.handle, scope);
            const type = target(this.result.types.get(node.store)!);
            const element = type.kind === "store" ? type.target : { kind: "error" } as FormalType;
            const binding = this.result.references.get(node.binding)!;
            const targetBorrow = this.loan(node.binding, node.kind,
                { root: store.root, path: [...store.path, { kind: "item", index: node.handle }], type: element }, scope, storeBorrow);
            const resolution: FormalStoreResolution = { id: this.resolutions.size, node, store, handle: node.handle,
                target: element, binding, scope, storeBorrow, targetBorrow, guard: storeBorrow.guard };
            this.resolutions.set(node, resolution);
            this.resolveBindings.set(binding, resolution);
            this.block(node.block, scope);
        }
    }

    /**
     * @brief valueを登録対象へ正規化し、静的なストア組込みを解決する。
     * @param term 解決する式。
     * @param enclosing 式の外側の借用範囲。
     * @param argument 借用引数へ渡す位置ならtrue。
     */
    protected term(term: Term, enclosing: FormalBorrowScope | undefined, argument = false): void {
        if (term instanceof App && term.fncName === "." && term.args[0] instanceof RefVar
            && term.args[1] instanceof RefVar && term.args[1].name === "value") {
            const variable = this.result.references.get(term.args[0]);
            const resolution = variable === undefined ? undefined : this.resolveBindings.get(variable);
            if (resolution !== undefined) {
                this.term(term.args[0], enclosing);
                this.places.set(term, resolution.targetBorrow.place);
                this.through.set(term, resolution.targetBorrow);
                this.resolvedAccesses.set(term, resolution);
                return;
            }
        }
        super.term(term, enclosing, argument);
        if (term instanceof RefVar) {
            const variable = this.result.references.get(term);
            const resolution = variable === undefined ? undefined : this.resolveBindings.get(variable);
            if (resolution !== undefined) {
                if (!term.ancestors().includes(resolution.node)) {
                    this.diagnostic(term, "解決結果の別名は元のwithの外では使用できません");
                }
                this.resolvedAccesses.set(term, resolution);
            }
        }
        if (!(term instanceof App)) {
            return;
        }
        const call = this.result.calls.get(term);
        if (call?.kind !== "builtin") {
            return;
        }
        const output = this.result.types.get(term)!;
        if (call.operation === "new-store" && output.kind === "store") {
            this.storeCalls.set(term, { kind: "new-store", type: { kind: "store", target: output.target } });
        }
        else if (["store-insert", "store-take", "store-remove"].includes(call.operation)) {
            const member = term.args[0] as App;
            const store = member.args[0];
            const type = target(this.result.types.get(store)!);
            if (type.kind === "store") {
                this.storeCalls.set(term, call.operation === "store-insert"
                    ? { kind: "store-insert", store, value: term.args[1], target: type.target }
                    : { kind: call.operation as "store-take" | "store-remove", store, handle: term.args[1], target: type.target });
            }
        }
        else if (call.operation === "store-weak-ref") {
            const value = term.args[0];
            const resolution = this.resolvedAccesses.get(value);
            if (!(value instanceof App) || value.fncName !== "." || resolution === undefined) {
                this.diagnostic(term, "weak_refは解決with内の登録対象全体candidate.valueにだけ使用できます");
            }
            else {
                this.storeCalls.set(term, { kind: "store-weak-ref", resolution, value });
            }
        }
    }
}

/**
 * 所有権と借用の同じフローへ、成功確認とストアの原子的な所有効果を追加する。
 */
class StoreOwnershipChecker extends BorrowOwnershipChecker {
    /**
     * ストア固有の操作。既存の所有・借用操作と元位置で統合する。
     */
    private readonly storeOperations = new Map<AbstractSyntaxNode, FormalStoreOperation[]>();

    /**
     * @brief 解決元と正規化した借用の表を既存の検査器と共有する。
     * @param stores 型・借用元・ストア組込みの解析結果。
     */
    constructor(private readonly stores: FormalStoreBodyAnalysis) {
        super(stores);
    }

    /**
     * @brief 固定点の再解析中は操作を増やさず、評価順にストア操作を記録する。
     * @param operation 検査済みのストア操作。
     */
    private record(operation: FormalStoreOperation): void {
        if (this.emitEnabled) {
            const previous = this.storeOperations.get(operation.node) ?? [];
            if (operation.kind !== "store-borrow-value" || !previous.some(item => item.kind === "store-borrow-value")) {
                this.storeOperations.set(operation.node, [...previous, operation]);
            }
        }
    }

    /**
     * @brief 各操作の成功前の所有者を基準に、借用終了と所有値の解放を登録する。
     * @param node 失敗し得る操作の元位置。
     * @param flow 所有権を移す前の経路の状態。
     */
    private recordFailure(node: AbstractSyntaxNode, flow: Flow): void {
        if (this.emitEnabled) {
            this.errorCleanup.set(node, this.cleanup(node, flow));
        }
    }

    /**
     * @brief 存在確認と寿命を検査してから、登録対象の借用を必要時に開始する。
     * @param resolution 利用する解決結果。
     * @param node valueを使う位置。
     * @param flow 現在の所有・借用・存在確認の状態。
     */
    private checkResolution(resolution: FormalStoreResolution, node: AbstractSyntaxNode, flow: Flow): void {
        const value = flow.get(resolution.binding);
        if (value?.availability !== "available" || value.option !== "some") {
            this.fail(node, "解決結果のvalueはwith内で存在を確認した経路だけで使用できます");
            return;
        }
        this.begin(resolution.targetBorrow, flow, false);
        this.record({ node, kind: "store-borrow-value", resolution });
    }

    /**
     * @brief valueの読取りも既存の借用権限・Option・初期化検査と同じ位置で検査する。
     * @param place 元の所有者へ正規化した場所。
     * @param node アクセスの元位置。
     * @param flow 現在の経路の状態。
     * @param writing 格納先として使う場合true。
     */
    protected read(place: FormalPlace, node: AbstractSyntaxNode, flow: FormalFlowState, writing = false): void {
        const resolution = node instanceof App ? this.stores.resolvedAccesses.get(node) : undefined;
        if (resolution !== undefined) {
            this.checkResolution(resolution, node, flow as Flow);
        }
        super.read(place, node, flow, writing);
    }

    /**
     * @brief insertの全検査が終わるまで明示moveを遅延し、失敗時に入力の所有者を保持する。
     * @param app 呼出しの元位置。
     * @param call 型解決済みのinsert。
     * @param flow 登録前の経路の状態。
     * @return 成功時に格納へ使う入力場所。
     */
    private checkInsert(app: App, call: Extract<FormalStoreCall, { kind: "store-insert" }>, flow: Flow): FormalPlace {
        const value = call.value;
        const valueCall = value instanceof App ? this.stores.calls.get(value) : undefined;
        const move = value instanceof App && valueCall?.kind === "builtin" && valueCall.operation === "move" ? value : undefined;
        let input: FormalPlace;
        if (move !== undefined) {
            input = this.address(move.args[0], flow) ?? this.temporary(move.args[0]);
            if (!this.stores.places.has(move.args[0])) {
                this.evaluate(move.args[0], flow);
            }
            if (input.path.length !== 0 || getFormalValueMode(input.root.type) === "borrowed") {
                this.fail(move, "ストアへのmoveは所有する根に限ります。借用・フィールド・要素からは移せません");
            }
        }
        else {
            this.evaluate(value, flow);
            input = this.stores.places.get(value) ?? this.temporary(value);
            if (this.stores.places.has(value) && getFormalValueMode(call.target) === "owned") {
                this.fail(value, "ストアへの登録には新しい所有値または明示的なmove/cloneが必要です");
            }
        }
        const store = this.stores.places.get(call.store) ?? this.temporary(call.store);
        if (input.root === store.root && getFormalValueMode(call.target) === "owned") {
            this.fail(app, "ストア自身を含む所有部分木をそのストアへ移せません");
        }
        this.read(input, move?.args[0] ?? value, flow);
        return input;
    }

    /**
     * @brief ストア操作の評価・失敗時の解放・成功時の所有権移転を記録する。
     * @param app 呼出しの構文木。
     * @param flow 現在の経路の状態。
     */
    protected call(app: App, flow: Flow): void {
        const call = this.stores.storeCalls.get(app);
        if (call === undefined) {
            super.call(app, flow);
            return;
        }
        const output = this.temporary(app);
        if (call.kind === "new-store") {
            this.recordFailure(app, flow);
            this.record({ node: app, kind: "new-store", type: call.type, output });
        }
        else if (call.kind === "store-weak-ref") {
            this.evaluate(call.value, flow);
            this.recordFailure(app, flow);
            this.record({ node: app, kind: "store-weak-ref", resolution: call.resolution, output });
        }
        else {
            if (this.address(call.store, flow) === undefined) {
                this.evaluate(call.store, flow);
            }
            const store = this.stores.places.get(call.store) ?? this.temporary(call.store);
            const through = this.stores.through.get(app);
            if (call.kind === "store-insert") {
                const input = this.checkInsert(app, call, flow);
                this.access({ node: app, place: store, kind: "resize", through }, flow);
                if (getFormalValueMode(call.target) === "owned") {
                    this.access({ node: app, place: input, kind: "move", through: undefined }, flow);
                }
                this.recordFailure(app, flow);
                this.record({ node: app, kind: "store-insert", store, input, output });
                if (getFormalValueMode(call.target) === "owned" || !("name" in input.root)) {
                    flow.set(input.root, { availability: "moved", initializedFields: new Set(), option: "unknown" });
                }
            }
            else {
                this.evaluate(call.handle, flow);
                const handle = this.stores.places.get(call.handle) ?? this.temporary(call.handle);
                this.access({ node: app, place: store, kind: "resize", through }, flow);
                this.recordFailure(app, flow);
                this.record({ node: app, kind: call.kind, store, handle, output });
            }
        }
        flow.set(output.root, this.available(output.type));
    }

    /**
     * @brief 解決の検査前にストアを借り、本体の正常終了で内部結果を失効させる。
     * @param node 検査する文。
     * @param flow 現在の経路の状態。
     * @return 正常に後続へ進む状態。return等で脱出した場合undefined。
     */
    protected statement(node: Statement, flow: Flow): Flow | undefined {
        if (!(node instanceof FormalStoreResolveStatement)) {
            return super.statement(node, flow);
        }
        const resolution = this.stores.resolutions.get(node)!;
        this.evaluate(node.store, flow);
        this.enterGuards(node, flow);
        this.begin(resolution.storeBorrow, flow);
        this.evaluate(node.handle, flow);
        this.recordFailure(node, flow);
        this.record({ node, kind: "store-resolve", resolution });
        flow.set(resolution.binding, this.available(resolution.binding.type));
        const result = this.checkBlock(node.block, flow);
        if (result !== undefined) {
            this.endScope(node, resolution.scope, result);
            result.set(resolution.binding, { availability: "moved", initializedFields: new Set(), option: "unknown" });
        }
        return result;
    }

    /**
     * @brief 所有・借用の結果とストア操作を、実行順と解放順を保って統合する。
     * @return 1-Dまでの診断・フロー・Rust生成用の操作表。
     */
    analyzeStores(): FormalStoreAnalysis {
        const borrow = this.analyzeBorrows();
        const operations = new Map<AbstractSyntaxNode, readonly FormalStoreOperation[]>();
        for (const node of new Set([...borrow.memory.operations.keys(), ...this.storeOperations.keys()])) {
            const additional = this.storeOperations.get(node) ?? [];
            operations.set(node, [...additional.filter(item => item.kind === "store-borrow-value"),
                ...borrow.memory.operations.get(node) ?? [], ...additional.filter(item => item.kind !== "store-borrow-value")]);
        }
        return { profile: "formal", phase: "stores", body: this.stores, borrow,
            before: this.snapshots(borrow.before), after: this.snapshots(borrow.after),
            memory: { operations, normalCleanup: this.cleanupResolutions(borrow.memory.normalCleanup),
                errorCleanup: this.cleanupResolutions(borrow.memory.errorCleanup) }, diagnostics: borrow.diagnostics };
    }

    /**
     * @brief 借用のスナップショットから、同じ経路の内部結果の存在確認を取り出す。
     * @param states 1-Cの所有・借用の状態表。
     * @return 内部結果の存在確認も持つ1-Dの状態表。
     */
    private snapshots(states: FormalBorrowAnalysis["before"]): ReadonlyMap<AbstractSyntaxNode, FormalStoreFlowState> {
        return new Map([...states].map(([node, borrows]) => [node, { borrows,
            resolutions: new Map([...this.stores.resolutions.values()].filter(item => borrows.ownership.has(item.binding))
                .map(item => [item, borrows.ownership.get(item.binding)!.option])) }]));
    }

    /**
     * @brief 子の借用終了後・ストア借用終了前に、開始済みの内部結果を閉じる。
     * @param cleanup 正常または失敗時の既存の終了表。
     * @return return・break・continue・失敗も含む統合終了表。
     */
    private cleanupResolutions(cleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalBorrowOperation[]>):
        ReadonlyMap<AbstractSyntaxNode, readonly FormalStoreOperation[]> {
        const results = new Map<AbstractSyntaxNode, readonly FormalStoreOperation[]>();
        for (const [node, entries] of cleanup) {
            const operations: FormalStoreOperation[] = [];
            for (const entry of entries) {
                if (entry.kind === "end-borrow") {
                    for (const resolution of this.stores.resolutions.values()) {
                        if (entry.borrow === resolution.storeBorrow) {
                            operations.push({ node, kind: "end-store-resolve", resolution, ifActive: true });
                        }
                    }
                }
                operations.push(entry);
            }
            results.set(node, operations);
        }
        return results;
    }
}

/**
 * 所有・借用と存在確認を同じフローで検査する1-Dの公開クラス。
 */
export class FormalStoreChecker {
    /**
     * @brief 型・ストア・借用元と前段の診断を保持する。
     * @param body 1-Dの本体解析結果。
     */
    constructor(private readonly body: FormalStoreBodyAnalysis) {
    }

    /**
     * @brief 所有・借用・登録・存在確認・終了処理を一体で検査する。
     * @return 1-Dまでの解析結果。Rust生成・実行・自動証明は行わない。
     */
    analyze(): FormalStoreAnalysis {
        const diagnostics = [...this.body.diagnostics];
        for (const [node, type] of this.body.types) {
            if (getFormalValueMode(type) !== "borrowed" && containsFormalBorrow(type, this.body.declarations)) {
                diagnostics.push({ node, charPos: node.charPos, message: "所有値の内部へ借用・解決結果を保存できません" });
            }
        }
        return new StoreOwnershipChecker({ ...this.body, diagnostics }).analyzeStores();
    }
}

/**
 * @brief 宣言からストアを含む本体と借用元を解決する。
 * @param declarations 1-Aの宣言・署名と診断。
 * @return 前段の診断も保持した本体解析結果。
 */
export function analyzeFormalStoreBodies(declarations: FormalDeclarationAnalysis): FormalStoreBodyAnalysis {
    return new FormalStoreBodyAnalyzer(declarations).analyze();
}

/**
 * @brief 型解決済みのストア・所有権・借用・存在確認を検査する。
 * @param body ストアと解決元を含む本体解析結果。
 * @return 1-Dまでの診断と統合操作表。
 */
export function analyzeFormalStores(body: FormalStoreBodyAnalysis): FormalStoreAnalysis {
    return new FormalStoreChecker(body).analyze();
}

/**
 * @brief Formalソースの1-A〜1-Dを同期で解析する。
 * @param source 解析するPythonソース文字列。
 * @return 診断・ストアの状態・統合操作表。実行可能なプログラムではない。
 * @throws {SyntaxError} ソースの構文が不正な場合。
 */
export function analyzeFormalStage1D(source: string): FormalStoreAnalysis {
    return analyzeFormalStores(analyzeFormalStoreBodies(analyzeFormalDeclarations(source)));
}
