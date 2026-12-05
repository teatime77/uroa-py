/** Formalの本体へ借用元・寿命を付け、1-Bの所有権と同じ制御フローで検査する。 */
import {
    AbstractSyntaxNode, App, BlockStatement, CallStatement, Fn, FormalBorrowWithStatement, FormalStoreResolveStatement,
    IfStatement, KeywordArgument, Module, RefVar, Statement, Term, Variable, WhileStatement, indexOpr
} from "./syntax.js";
import { analyzeFormalDeclarations } from "./formal-semantic.js";
import type { FormalDeclarationAnalysis, FormalType } from "./formal-semantic.js";
import { FormalBodyAnalyzer } from "./formal-body.js";
import { FormalOwnershipChecker } from "./ownership.js";
import { getFormalValueMode } from "./formal-types.js";
import type {
    FormalFlowState, FormalMemoryOperation, FormalPlace, FormalTemporary, FormalValueState, FormalVariable
} from "./formal-types.js";
import type {
    FormalBorrow, FormalBorrowAccess, FormalBorrowAnalysis, FormalBorrowBodyAnalysis, FormalBorrowFlowState,
    FormalBorrowKind, FormalBorrowOperation, FormalBorrowScope, FormalGuardLifetime
} from "./borrow-types.js";

/** 更新中の所有状態。1-Bの操作を複製せず、その解析器へ渡す。 */
type Flow = Map<FormalVariable | FormalTemporary, FormalValueState>;
/** 一つの経路で有効な借用とガード。分岐ごとに集合をコピーする。 */
type Loans = { active: Set<FormalBorrow>; guards: Set<FormalGuardLifetime> };

/**
 * @brief 借用の型注釈から参照先を取り出す。
 * @param type 検査・分類する型。
 * @return Borrow/MutBorrowなら参照先の型。それ以外は元の型。
 */
function target(type: FormalType): FormalType {
    return type.kind === "borrow" || type.kind === "mutBorrow" ? type.target : type;
}

/**
 * @brief 所有元へ正規化後は、初期版では同じ根の全てのフィールド・添字を重なるものとする。
 * @param left 比較する左の正規化した格納先。
 * @param right 比較する右の正規化した格納先。
 * @return 同じ所有元の根を持ち、重なり得る場合はtrue。
 */
export function formalPlacesMayOverlap(left: FormalPlace, right: FormalPlace): boolean {
    return left.root === right.root;
}

/**
 * @brief 型引数・クラスフィールドの内部に隠れた借用も検出し、型の再帰は宣言の同一性で打ち切る。
 * @param type 検査・分類する型。
 * @param declarations 1-Aで解決した宣言・クラス・関数署名と診断。
 * @return 型引数または所有フィールドを含めて借用が存在すればtrue。
 */
export function containsFormalBorrow(type: FormalType, declarations: FormalDeclarationAnalysis): boolean {
    const visited = new Set<object>();
    /**
     * @brief 現在の型とその型引数・所有フィールドに借用が含まれるかを再帰的に調べる。
     * @param current 再帰的に検査する現在の型。
     * @return 現在の型またはその内部に借用が含まれていればtrue。
     */
    const visit = (current: FormalType): boolean => {
        if (current.kind === "borrow" || current.kind === "mutBorrow" || current.kind === "resolution") {
            return true;
        }
        if (current.kind === "class") {
            if (visited.has(current.declaration)) {
                return false;
            }
            visited.add(current.declaration);
            return [...declarations.classes.get(current.declaration.name)?.fields.values() ?? []].some(field => visit(field.type));
        }
        return "target" in current && visit(current.target);
    };
    return visit(type);
}

/**
 * 型検査時に借用の構文を解決し、その結果へ元の所有者と字句的な寿命を付ける。
 * borrow/borrow_mutは引数、withの別名、借用仮引数だけに許し、別名の再定義・保存を認めない。
 */
export class FormalBorrowBodyAnalyzer {
    /** 解析中の結果。placesだけは借用別名から元の所有元への正規化で更新する。 */
    protected result!: FormalBorrowBodyAnalysis;
    /** 正規化した格納先。 */
    protected places = new Map<Term, FormalPlace>();
    /** 借用番号。関数をまたいでもこの解析内で一意。 */
    private nextBorrow = 0;
    /** 範囲番号。 */
    private nextScope = 0;
    /** 借用と別名の解決表。 */
    private readonly scopes = new Map<AbstractSyntaxNode, FormalBorrowScope>();
    private readonly parameters = new Map<Variable, FormalBorrow>();
    private readonly borrows = new Map<AbstractSyntaxNode, FormalBorrow>();
    /** 添字の評価に伴う再配置・置換から、先に得たコンテナを保護する。 */
    private readonly indexBorrows = new Map<App, FormalBorrow>();
    private readonly bindings = new Map<FormalVariable, FormalBorrow>();
    protected readonly through = new Map<Term, FormalBorrow>();

    /**
     * @brief 1-Aの型・署名と診断を引き継ぐ。
     * @param declarations 1-Aで解決した宣言・クラス・関数署名と診断。
     * @param storeEnabled trueなら1-Dの型と解決withも本体解析へ含める。
     */
    constructor(protected readonly declarations: FormalDeclarationAnalysis, private readonly storeEnabled = false) {
    }

    /**
     * @brief 1-Bへ借用を型解決する指定を渡し、その診断を保持したまま寿命を解決する。
     * @return 型・名前・元の所有者・借用範囲と診断を保持する本体解析結果。
     */
    analyze(): FormalBorrowBodyAnalysis {
        const body = new FormalBodyAnalyzer(this.declarations, true, this.storeEnabled).analyze();
        this.places = new Map(body.places);
        this.result = { ...body, places: this.places, scopes: this.scopes, parameterBorrows: this.parameters,
            borrows: this.borrows, indexBorrows: this.indexBorrows,
            bindings: this.bindings, through: this.through, guards: new Map() };
        if (body.diagnostics.length === 0) {
            this.block(this.declarations.module.block, undefined);
            for (const scope of body.variables.keys()) {
                if (!(scope instanceof Fn)) {
                    continue;
                }
                const lifetime = this.scope(scope, "function", undefined);
                for (const parameter of scope.args) {
                    const variable = body.variables.get(scope)?.get(parameter.name);
                    if (variable !== undefined && getFormalValueMode(variable.type) === "borrowed") {
                        const loan = this.loan(parameter, variable.type.kind === "mutBorrow" ? "mutable" : "shared",
                            { root: variable, path: [], type: target(variable.type) }, lifetime);
                        this.parameters.set(parameter, loan);
                        this.bindings.set(variable, loan);
                    }
                }
                this.block(scope.block, lifetime);
            }
        }
        return this.result;
    }

    /**
     * @brief 同じ構文ノードの範囲は一つだけ作る。
     * @param node 範囲を開始する呼出し・関数・借用with。
     * @param kind 呼出し・関数・明示ブロックの寿命の種類。
     * @param parent この範囲を包含する借用範囲。最外の範囲では省略する。
     * @return 登録した借用範囲。
     */
    protected scope(node: FormalBorrowScope["node"], kind: FormalBorrowScope["kind"], parent?: FormalBorrowScope): FormalBorrowScope {
        const value = { id: this.nextScope++, kind, node, parent };
        this.scopes.set(node, value);
        return value;
    }

    /**
     * @brief 所有する一時値も、借用の元として追跡する。
     * @param term 解析・評価する元の式。
     * @return 元の所有元へ正規化した格納先。場所を持たない式では一時所有者の根。
     */
    protected place(term: Term): FormalPlace {
        const temporary = this.result.temporaries.get(term)!;
        return this.places.get(term) ?? { root: temporary, path: [], type: target(temporary.type) };
    }

    /**
     * @brief 参照先の所有者へ結び付ける。借用そのものを新しい所有者にはしない。
     * @param origin 借用を開始する元の構文ノード。
     * @param kind 読取り借用か排他的可変借用かの種別。
     * @param place 所有元へ正規化した対象の格納先。
     * @param scope 借用が有効な範囲。
     * @param parent 再借用元。所有者から直接借りる場合は省略する。
     * @return 所有元・親・寿命へ結び付けて登録した借用。
     */
    protected loan(origin: AbstractSyntaxNode, kind: FormalBorrowKind, place: FormalPlace,
        scope: FormalBorrowScope, parent?: FormalBorrow): FormalBorrow {
        const loan = { id: this.nextBorrow++, kind, place, scope, origin, parent, guard: parent?.guard };
        this.borrows.set(origin, loan);
        return loan;
    }

    /**
     * @brief 対象式を評価してから開始する借用を登録する。明示借用の二重開始はしない。
     * @param term 解析・評価する元の式。
     * @param kind 引数に必要な読取りまたは可変の権限。
     * @param scope 借用を保持する範囲。呼出し引数では評価開始から同期呼出し終了まで。
     * @return 既存の明示借用、または引数用に登録した新しい借用。
     */
    private argument(term: Term, kind: FormalBorrowKind, scope: FormalBorrowScope): FormalBorrow {
        const existing = this.borrows.get(term);
        if (existing !== undefined) {
            return existing;
        }
        return this.loan(term, kind, this.place(term), scope, this.through.get(term));
    }

    /**
     * @brief ソース順に式を解決する。呼出し引数以外のborrow式は診断する。
     * @param term 解析・評価する元の式。
     * @param enclosing 対象式を包含する借用範囲。モジュール直下などではundefined。
     * @param argument 借用型の仮引数やメソッドselfへ渡す式ならtrue。
     */
    protected term(term: Term, enclosing: FormalBorrowScope | undefined, argument = false): void {
        if (term instanceof RefVar) {
            const variable = this.result.references.get(term);
            const parent = variable === undefined ? undefined : this.bindings.get(variable);
            if (parent !== undefined) {
                this.through.set(term, parent);
                this.places.set(term, { ...parent.place, type: target(this.result.types.get(term)!) });
            }
            return;
        }
        if (!(term instanceof App)) {
            return;
        }
        const call = this.result.calls.get(term);
        if (call?.kind === "builtin" && (call.operation === "borrow" || call.operation === "borrow-mut")) {
            this.term(term.args[0], enclosing);
            if (!argument || enclosing === undefined) {
                (this.result.diagnostics as { node: AbstractSyntaxNode; charPos: number; message: string }[]).push({ node: term,
                    charPos: term.charPos, message: "borrow/borrow_mutは呼出し引数かwithの別名にだけ使用できます" });
                return;
            }
            const loan = this.loan(term, call.operation === "borrow" ? "shared" : "mutable",
                this.place(term.args[0]), enclosing, this.through.get(term.args[0]));
            this.through.set(term, loan);
            return;
        }
        if (term.fncName === "." || term.fncName === indexOpr) {
            const scope = term.fncName === indexOpr ? this.scope(term, "call", enclosing) : enclosing;
            this.term(term.args[0], scope);
            if (term.fncName === indexOpr) {
                const loan = this.loan(term, "shared", this.place(term.args[0]), scope!, this.through.get(term.args[0]));
                this.indexBorrows.set(term, loan);
                this.borrows.delete(term);
                this.term(term.args[1], scope);
            }
            const base = this.places.get(term.args[0]);
            const old = this.places.get(term);
            if (base !== undefined && old !== undefined) {
                this.places.set(term, { ...old, root: base.root, path: [...base.path, old.path[old.path.length - 1]] });
            }
            const parent = this.through.get(term.args[0]);
            if (parent !== undefined) {
                this.through.set(term, parent);
            }
            return;
        }
        const scope = this.scope(term, "call", enclosing);
        const member = term.fncName === "()" && term.args[0] instanceof App && term.args[0].fncName === "." ? term.args[0] : undefined;
        const args = member === undefined ? term.args : term.args.slice(1);
        if (member !== undefined) {
            const receiver = member.args[0];
            this.term(receiver, scope, true);
            if (!(call?.kind === "builtin" && call.operation === "store-is-some")) {
                const mutable = call?.kind === "function" ? call.signature.parameters[0]?.type.kind === "mutBorrow"
                    : call?.kind === "builtin" && ["list-append", "list-pop", "option-take", "option-take-some", "resize-bytes",
                        "store-insert", "store-take", "store-remove"].includes(call.operation);
                const loan = this.argument(receiver, mutable ? "mutable" : "shared", scope);
                this.through.set(term, loan);
            }
        }
        const parameters = call?.kind === "function" ? call.signature.parameters.slice(member === undefined ? 0 : 1)
            : call?.kind === "constructor" ? call.signature.methods.get("__init__")?.parameters.slice(1) ?? [] : [];
        for (const [index, item] of args.entries()) {
            if (call?.kind === "builtin" && ["read-integer", "write-integer"].includes(call.operation) && (index === 2 || index === 3)) {
                continue;
            }
            const value = item instanceof KeywordArgument ? item.value : item;
            const parameter = item instanceof KeywordArgument ? parameters.find(entry => entry.declaration.name === item.name) : parameters[index];
            this.term(value, scope, getFormalValueMode(parameter?.type ?? { kind: "error" }) === "borrowed");
            if (parameter !== undefined && getFormalValueMode(parameter.type) === "borrowed") {
                this.argument(value, parameter.type.kind === "mutBorrow" ? "mutable" : "shared", scope);
            }
            else if ((call?.kind === "builtin" && ["len", "byte-length", "clone", "concat-string", "copy-bytes", "read-integer", "write-integer"].includes(call.operation))
                || (term.fncName === "<compare>" && target(this.result.types.get(value)!).kind === "str")) {
                const type = target(this.result.types.get(value)!);
                if (getFormalValueMode(type) === "owned") {
                    const mutable = call?.kind === "builtin" && ((call.operation === "copy-bytes" && index === 2)
                        || (call.operation === "write-integer" && index === 0));
                    const loan = this.argument(value, mutable ? "mutable" : "shared", scope);
                    if (["len", "byte-length", "clone", "read-integer", "write-integer"].includes(call?.kind === "builtin" ? call.operation : "")
                        || mutable) {
                        this.through.set(term, loan);
                    }
                }
            }
            if (call?.kind === "builtin" && call.operation === "replace" && index === 0) {
                const loan = this.argument(value, "mutable", scope);
                this.through.set(term, loan);
            }
        }
    }

    /**
     * @brief withの別名は関数全体で名前を重ねず、範囲外の参照も同じ借用の失効として診断する。
     * @param block ソース順に検査する文列。
     * @param scope 文列を包含する借用範囲。モジュール直下ではundefined。
     */
    protected block(block: BlockStatement, scope: FormalBorrowScope | undefined): void {
        for (const statement of block.statements) {
            if (statement instanceof FormalBorrowWithStatement) {
                this.term(statement.source, scope);
                const lifetime = this.scope(statement, "block", scope);
                const loan = this.loan(statement, statement.kind, this.place(statement.source), lifetime, this.through.get(statement.source));
                this.bindings.set(this.result.references.get(statement.binding)!, loan);
                this.block(statement.block, lifetime);
            }
            else if (statement instanceof IfStatement) {
                this.term(statement.condition, scope);
                this.block(statement.ifBlock, scope);
                if (statement.elseIf !== undefined) {
                    this.block(new BlockStatement([statement.elseIf]), scope);
                }
                if (statement.elseBlock !== undefined) {
                    this.block(statement.elseBlock, scope);
                }
            }
            else if (statement instanceof WhileStatement) {
                this.term(statement.condition, scope);
                this.block(statement.block, scope);
            }
            else if (statement instanceof CallStatement && statement.app.isAssignmentApp()) {
                const app = statement.app as App;
                if (app.fncName !== "=") {
                    const lifetime = this.scope(app, "call", scope);
                    this.term(app.args[0], lifetime);
                    if (app.args[0] instanceof App) {
                        this.argument(app.args[0], "shared", lifetime);
                    }
                    this.term(app.args[1], lifetime);
                }
                else {
                    this.term(app.args[1], scope);
                    this.term(app.args[0], scope);
                }
            }
            else if (!(statement instanceof Fn)) {
                for (const child of statement.children) {
                    if (child instanceof Term) {
                        this.term(child, scope);
                    }
                }
            }
        }
    }
}

/** 所有権の解析器を拡張し、同じ状態の分岐・反復・移動位置で借用を検査する。 */
export class BorrowOwnershipChecker extends FormalOwnershipChecker {
    /** 所有状態と同じ同一性で持つ、分岐ごとの借用状態。 */
    private readonly loans = new WeakMap<FormalFlowState, Loans>();
    /** 所有操作と借用開始を評価順に保持する。 */
    private readonly combined = new Map<AbstractSyntaxNode, FormalBorrowOperation[]>();
    /** 正常・失敗時に、所有値のdropより先に行う借用終了。 */
    private readonly normalEnds = new Map<AbstractSyntaxNode, FormalBorrowOperation[]>();
    private readonly errorEnds = new Map<AbstractSyntaxNode, FormalBorrowOperation[]>();

    /**
     * @brief 同じ型・所有元の表を1-Bと共有する。
     * @param borrowed 型・借用元・寿命を解決した1-Cの本体解析結果。
     */
    constructor(private readonly borrowed: FormalBorrowBodyAnalysis) {
        super(borrowed);
    }

    /**
     * @brief 初回の状態も空の借用集合を持つ。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @return この所有状態と同じ経路に対応する借用・ガードの集合。未登録なら空の集合を作る。
     */
    private state(flow: FormalFlowState): Loans {
        let state = this.loans.get(flow);
        if (state === undefined) {
            state = { active: new Set(), guards: new Set() };
            this.loans.set(flow, state);
        }
        return state;
    }

    /**
     * @brief 所有状態と借用集合を同時にコピーする。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @return 分岐から独立して更新できる所有・初期化状態。
     */
    protected copyFlow(flow: FormalFlowState): Flow {
        const result = super.copyFlow(flow);
        const source = this.state(flow);
        this.loans.set(result, { active: new Set(source.active), guards: new Set(source.guards) });
        return result;
    }

    /**
     * @brief 合流では残り得る借用を全て保ち、全経路で生存するガードだけを保つ。
     * @param states 合流する到達経路の状態一覧。
     * @return 分岐から独立して更新できる所有・初期化状態。
     */
    protected mergeStates(states: readonly FormalFlowState[]): Flow {
        const result = super.mergeStates(states);
        this.loans.set(result, { active: new Set(states.flatMap(state => [...this.state(state).active])),
            guards: new Set([...this.state(states[0]).guards].filter(guard => states.every(state => this.state(state).guards.has(guard)))) });
        return result;
    }

    /**
     * @brief 有限個の借用と所有状態がともに収束するまで反復を検査する。
     * @param left 比較する左のフロー状態。
     * @param right 比較する右のフロー状態。
     * @return 所有状態と有効な借用・ガードの集合が全て一致すればtrue。
     */
    protected flowsEqual(left: FormalFlowState, right: FormalFlowState): boolean {
        const a = this.state(left);
        const b = this.state(right);
        return super.flowsEqual(left, right) && a.active.size === b.active.size && [...a.active].every(loan => b.active.has(loan))
            && a.guards.size === b.guards.size && [...a.guards].every(guard => b.guards.has(guard));
    }

    /**
     * @brief 短絡の合流でも所有状態と借用集合を分離しない。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param merged 到達経路を合流した状態。
     */
    protected overwriteFlow(flow: Flow, merged: FormalFlowState): void {
        super.overwriteFlow(flow, merged);
        const source = this.state(merged);
        this.loans.set(flow, { active: new Set(source.active), guards: new Set(source.guards) });
    }

    /**
     * @brief 再借用元をたどる。先祖の借用自体は子の許可されたアクセスと競合させない。
     * @param parent 先祖かどうかを調べる借用。
     * @param loan 親をたどり始める借用。undefinedなら先祖は存在しない。
     * @return parentがloan自身またはその再借用元の先祖であればtrue。
     */
    private ancestor(parent: FormalBorrow, loan: FormalBorrow | undefined): boolean {
        for (; loan !== undefined; loan = loan.parent) {
            if (parent === loan) {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief 範囲の包含関係は明示した親だけで判定する。最終使用位置の推論はしない。
     * @param scope 包含されているかを調べる内側の範囲。
     * @param limit 越えてはならない外側の借用範囲。
     * @return scope自身またはその外側の範囲にlimitがあればtrue。
     */
    private within(scope: FormalBorrowScope, limit: FormalBorrowScope): boolean {
        for (let current: FormalBorrowScope | undefined = scope; current !== undefined; current = current.parent) {
            if (current === limit) {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief 有効な子を持つ可変の親は通常アクセスを停止する。
     * @param loan 対象と寿命を検査する借用。
     * @param state この経路で有効な借用とガードの集合。
     * @return 可変の親が有効な子を持ち、通常アクセスを停止していればtrue。
     */
    private suspended(loan: FormalBorrow, state: Loans): boolean {
        return loan.kind === "mutable" && [...state.active].some(child => child !== loan && this.ancestor(loan, child));
    }

    /**
     * @brief 再借用元と、その全てのガード依存がまだ有効かを確認する。
     * @param loan 対象と寿命を検査する借用。
     * @param state この経路で有効な借用とガードの集合。
     * @return 借用自身・全ての再借用元・依存ガードが有効ならtrue。
     */
    private live(loan: FormalBorrow, state: Loans): boolean {
        for (let current: FormalBorrow | undefined = loan; current !== undefined; current = current.parent) {
            if (!state.active.has(current) || (current.guard !== undefined && !state.guards.has(current.guard))) {
                return false;
            }
        }
        return true;
    }

    /**
     * @brief 組込みAPIの型付きメタデータで宣言された寿命だけを有効にする。Pythonの任意値は使わない。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected enterGuards(node: AbstractSyntaxNode, flow: Flow): void {
        for (const guard of this.borrowed.guards.values()) {
            if (guard.scope.node === node) {
                this.state(flow).guards.add(guard);
            }
        }
    }

    /**
     * @brief 元位置付きで開始を記録し、未初期化・競合・寿命・権限を先に検査する。
     * @param loan 対象と寿命を検査する借用。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param record falseなら開始の実行を1-Dのstore-borrow-valueへ委ね、ここでは状態だけを検査する。
     */
    protected begin(loan: FormalBorrow, flow: Flow, record = true): void {
        const state = this.state(flow);
        if (state.active.has(loan)) {
            return;
        }
        if (flow.get(loan.place.root)?.availability !== "available") {
            this.fail(loan.origin, "借用の所有元が未初期化または移動済みです");
        }
        if (loan.parent !== undefined) {
            if (!this.live(loan.parent, state) || !this.within(loan.scope, loan.parent.scope)) {
                this.fail(loan.origin, "再借用が元の借用の有効範囲を越えています");
            }
            if (loan.kind === "mutable" && loan.parent.kind !== "mutable") {
                this.fail(loan.origin, "BorrowからMutBorrowへ昇格できません");
            }
        }
        if (loan.guard !== undefined && (!state.guards.has(loan.guard) || !this.within(loan.scope, loan.guard.scope))) {
            this.fail(loan.origin, "借用が依存するガードの有効範囲を越えています");
        }
        for (const other of state.active) {
            if (!this.ancestor(other, loan.parent) && formalPlacesMayOverlap(other.place, loan.place)
                && (loan.kind === "mutable" || other.kind === "mutable")) {
                this.fail(loan.origin, "同じ所有元への借用が競合しています");
            }
        }
        if (this.emitEnabled && record) {
            this.recordErrorEnds(loan.origin, flow);
            this.errorCleanup.set(loan.origin, super.cleanup(loan.origin, flow));
            const ops = this.combined.get(loan.origin) ?? [];
            ops.push({ node: loan.origin, kind: loan.parent === undefined ? "borrow" : "reborrow", borrow: loan,
                phase: loan.origin instanceof FormalStoreResolveStatement ? "before-handle"
                    : loan.origin instanceof App && this.borrowed.indexBorrows.get(loan.origin) === loan ? "before-index" : undefined });
            this.combined.set(loan.origin, ops);
        }
        state.active.add(loan);
    }

    /**
     * @brief 仮引数の借用は関数に入ってから出るまで有効。所有権は増やさない。
     * @param scope 借用仮引数とガードを有効にする関数またはモジュール。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected enterScope(scope: Fn | Module, flow: Flow): void {
        this.enterGuards(scope, flow);
        if (scope instanceof Fn) {
            for (const parameter of scope.args) {
                const loan = this.borrowed.parameterBorrows.get(parameter);
                if (loan !== undefined) {
                    this.begin(loan, flow);
                }
            }
        }
    }

    /**
     * @brief 操作がどの借用の権限で行われるかを、元の式から求める。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param place 所有元へ正規化した対象の格納先。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @return 対象へのアクセスに使う借用。対応する借用経路がなければundefined。
     */
    private through(node: AbstractSyntaxNode, place: FormalPlace, flow: FormalFlowState): FormalBorrow | undefined {
        const first = node instanceof App ? node.args[0] : undefined;
        const terms = [node, first].filter((term): term is Term => term instanceof Term);
        for (const term of terms) {
            const own = this.borrowed.borrows.get(term);
            const loan = own !== undefined && this.state(flow).active.has(own) ? own : this.borrowed.through.get(term);
            if (loan !== undefined && formalPlacesMayOverlap(loan.place, place)) {
                return loan;
            }
        }
        return undefined;
    }

    /**
     * @brief 有効な借用によるアクセスだけを許し、所有者からの競合する直接操作を拒否する。
     * @param access 対象・操作種別・借用経路・元位置を持つアクセス。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected access(access: FormalBorrowAccess, flow: FormalFlowState): void {
        const state = this.state(flow);
        const through = access.through;
        if (through !== undefined) {
            if (!this.live(through, state) || this.suspended(through, state)) {
                this.fail(access.node, "借用が失効しているか、再借用の間は使用できません");
            }
            if ((access.kind !== "read" && through.kind !== "mutable") || ["move", "drop"].includes(access.kind)) {
                this.fail(access.node, "この借用の権限では更新・移動・破棄できません");
            }
        }
        for (const loan of state.active) {
            if (!this.ancestor(loan, through) && formalPlacesMayOverlap(loan.place, access.place)
                && (access.kind !== "read" || loan.kind === "mutable")) {
                this.fail(access.node, "有効な借用と操作が競合しています");
            }
        }
    }

    /**
     * @brief 1-Bの初期化・Option検査と同じ位置で借用権限を検査する。
     * @param place 所有元へ正規化した対象の格納先。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param writing trueなら格納先としてのアクセス、falseなら値の読取りとして検査する。
     */
    protected read(place: FormalPlace, node: AbstractSyntaxNode, flow: FormalFlowState, writing = false): void {
        this.access({ node, place, kind: writing ? "write" : "read", through: this.through(node, place, flow) }, flow);
        super.read(place, node, flow, writing);
    }

    /**
     * @brief 移動・破棄・格納の効果も同じ表へ記録する。
     * @param operation 元位置と入出力を持つ所有操作。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected emit(operation: FormalMemoryOperation, flow: FormalFlowState): void {
        const place = operation.kind === "replace" || operation.kind === "initialize" ? operation.target
            : operation.kind === "move" || operation.kind === "drop" ? operation.input : undefined;
        if (place !== undefined && (operation.kind !== "drop" || !operation.ifAvailable || flow.get(place.root)?.availability === "available")) {
            const kind = operation.kind === "initialize" ? "write" : operation.kind === "replace" ? "replace" : operation.kind as "move" | "drop";
            this.access({ node: operation.node, place, kind, through: this.through(operation.node, place, flow) }, flow);
        }
        super.emit(operation, flow);
        if (this.emitEnabled) {
            const ops = this.combined.get(operation.node) ?? [];
            ops.push(operation);
            this.combined.set(operation.node, ops);
        }
    }

    /**
     * @brief 引数評価後の借用開始。後続の引数を評価する前に有効にする。
     * @param term 解析・評価する元の式。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param writing trueなら格納先としてのアクセス、falseなら値の読取りとして検査する。
     * @return 解決した格納先。新しい値を生成する式など、格納先がない場合はundefined。
     */
    protected address(term: Term, flow: Flow, writing = false): FormalPlace | undefined {
        const place = super.address(term, flow, writing);
        const loan = this.borrowed.borrows.get(term);
        if (loan !== undefined && !(term instanceof App && ["borrow", "borrow_mut"].includes(term.fncName))) {
            this.begin(loan, flow);
        }
        return place;
    }

    /**
     * @brief 一つの式の評価が終わったら、その同期呼出しの借用を終了する。
     * @param term 解析・評価する元の式。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected evaluate(term: Term, flow: Flow): void {
        this.enterGuards(term, flow);
        super.evaluate(term, flow);
        const scope = this.borrowed.scopes.get(term);
        if (scope?.kind === "call") {
            this.endScope(term, scope, flow);
        }
        const loan = this.borrowed.borrows.get(term);
        if (loan !== undefined) {
            this.begin(loan, flow);
        }
        this.after.set(term, this.copyFlow(flow));
    }

    /**
     * @brief 更新組込みはreceiverや出力バッファの借用権限で実行する。子の借用中の配置変更を拒否する。
     * @param app 解析・評価する演算または呼出しの構文木。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected call(app: App, flow: Flow): void {
        super.call(app, flow);
        const call = this.borrowed.calls.get(app);
        if (call?.kind !== "builtin") {
            return;
        }
        const member = app.fncName === "()" && app.args[0] instanceof App ? app.args[0] : undefined;
        const receiver = member?.args[0];
        const mutating = ["list-append", "list-pop", "option-take", "option-take-some", "resize-bytes"].includes(call.operation);
        const term = mutating ? receiver : call.operation === "write-integer" ? app.args[0]
            : call.operation === "copy-bytes" ? app.args[2] : undefined;
        if (term !== undefined) {
            const place = this.borrowed.places.get(term) ?? this.temporary(term);
            const through = this.borrowed.borrows.get(term) ?? this.borrowed.through.get(term);
            this.access({ node: app, place, kind: mutating ? "resize" : "write", through }, flow);
        }
    }

    /**
     * @brief withが借りている一時所有者を、文末の一時値解放から除外する。
     * @param root 変数または一時値の所有する根。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @return 有効な借用がこの根を参照し、所有者を保持する必要があればtrue。
     */
    protected keepTemporary(root: FormalVariable | FormalTemporary, flow: FormalFlowState): boolean {
        return [...this.state(flow).active].some(loan => loan.place.root === root);
    }

    /**
     * @brief 開始の逆順なら子が親より先に終了する。所有者のdropはこの後に行う。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param scope 終了対象を絞る範囲。省略時はこの経路の全ての借用を対象とする。
     * @return 子から親の順に並べた、開始済みの場合だけ実行する借用終了操作。
     */
    private ends(node: AbstractSyntaxNode, flow: FormalFlowState, scope?: FormalBorrowScope): FormalBorrowOperation[] {
        return [...this.state(flow).active].reverse().filter(loan => scope === undefined || this.within(loan.scope, scope))
            .map(borrow => ({ node, kind: "end-borrow", borrow, ifActive: true }));
    }

    /**
     * @brief 同じ式内のclone・結果移転等の各失敗位置をまとめ、開始済みの子を必ず先に終了する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    private recordErrorEnds(node: AbstractSyntaxNode, flow: FormalFlowState): void {
        const loans = new Set<FormalBorrow>();
        for (const operation of [...this.errorEnds.get(node) ?? [], ...this.ends(node, flow)]) {
            if (operation.kind === "end-borrow") {
                loans.add(operation.borrow);
            }
        }
        this.errorEnds.set(node, [...loans].sort((a, b) => b.id - a.id)
            .map(borrow => ({ node, kind: "end-borrow", borrow, ifActive: true })));
    }

    /**
     * @brief 通常の範囲終了では状態からも借用を除き、親の可変借用を再開する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param scope 終了する借用範囲。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param phase 添字評価後または格納前という終了位置。省略時は通常の範囲終了。
     */
    protected endScope(node: AbstractSyntaxNode, scope: FormalBorrowScope, flow: Flow,
        phase?: "after-index" | "before-store"): void {
        const ends = this.ends(node, flow, scope);
        if (this.emitEnabled && ends.length !== 0) {
            if (phase === undefined) {
                this.normalEnds.set(node, [...this.normalEnds.get(node) ?? [], ...ends]);
            }
            else {
                const operations = ends.map(operation => operation.kind === "end-borrow" ? { ...operation, phase } : operation);
                this.combined.set(node, [...this.combined.get(node) ?? [], ...operations]);
            }
        }
        for (const operation of ends) {
            if (operation.kind === "end-borrow") {
                this.state(flow).active.delete(operation.borrow);
            }
        }
        for (const guard of this.state(flow).guards) {
            if (this.within(guard.scope, scope)) {
                this.state(flow).guards.delete(guard);
            }
        }
    }

    /**
     * @brief コンテナを得てから添字を評価する間、借用を開始する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected beforeIndex(node: App, flow: Flow): void {
        const loan = this.borrowed.indexBorrows.get(node);
        if (loan !== undefined) {
            this.begin(loan, flow);
        }
    }

    /**
     * @brief 添字を得たら短い借用を終了し、元の可変借用の権限で要素へアクセスする。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected afterIndex(node: App, flow: Flow): void {
        const loan = this.borrowed.indexBorrows.get(node);
        if (loan !== undefined) {
            this.endScope(node, loan.scope, flow, "after-index");
        }
    }

    /**
     * @brief RHSの間に保持した場所を解放してから、複合代入の最終格納を行う。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected beforeStore(node: App, flow: Flow): void {
        const scope = this.borrowed.scopes.get(node);
        if (scope !== undefined) {
            this.endScope(node, scope, flow, "before-store");
        }
    }

    /**
     * @brief 正常終了と失敗の両方で、借用を終了してから所有者を破棄する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @param normal trueなら正常終了、falseなら失敗時の解放として扱う。
     * @return 1-Bの所有値の解放操作。借用終了は対応する統合表へ先行登録する。
     */
    protected cleanup(node: AbstractSyntaxNode, flow: FormalFlowState, normal = false): readonly FormalMemoryOperation[] {
        if (this.emitEnabled) {
            if (normal) {
                this.normalEnds.set(node, this.ends(node, flow));
            }
            else {
                this.recordErrorEnds(node, flow);
            }
        }
        return super.cleanup(node, flow, normal);
    }

    /**
     * @brief ループの外へ出るときだけ、そのループ内で開始したwithを終了する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     */
    protected jump(node: Statement, flow: Flow): void {
        for (const ancestor of node.ancestors()) {
            if (ancestor instanceof WhileStatement) {
                break;
            }
            if (ancestor instanceof FormalBorrowWithStatement || ancestor instanceof FormalStoreResolveStatement) {
                this.endScope(node, this.borrowed.scopes.get(ancestor)!, flow);
            }
        }
        this.releaseTemporaries(node, flow);
    }

    /**
     * @brief withに入ってから別名を有効にし、ブロック内で作った所有値の外部格納も通常どおり検査する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
     * @return 後続へ進める正常経路の状態。全経路でreturnやループ脱出となる場合はundefined。
     */
    protected statement(node: Statement, flow: Flow): Flow | undefined {
        if (node instanceof FormalBorrowWithStatement) {
            this.evaluate(node.source, flow);
            this.enterGuards(node, flow);
            this.begin(this.borrowed.borrows.get(node)!, flow);
            const variable = this.borrowed.references.get(node.binding)!;
            flow.set(variable, this.available(variable.type));
            const result = this.checkBlock(node.block, flow);
            if (result !== undefined) {
                this.endScope(node, this.borrowed.scopes.get(node)!, result);
            }
            return result;
        }
        const result = super.statement(node, flow);
        if (result !== undefined && node instanceof CallStatement && node.app instanceof App
            && node.app.isAssignmentApp() && node.app.fncName !== "=") {
            const place = this.borrowed.places.get(node.app.args[0])!;
            this.access({ node: node.app, place, kind: "write", through: this.through(node.app, place, flow) }, flow);
        }
        return result;
    }

    /**
     * @brief 1-Bの結果へ統合した借用状態と操作表を付ける。実行許可や自動証明の結果ではない。
     * @return 所有権・借用・寿命の診断、経路の状態、統合した操作表を持つ解析結果。実行許可ではない。
     */
    analyzeBorrows(): FormalBorrowAnalysis {
        const ownership = super.analyze();
        /**
         * @brief 所有状態に対応する借用・停止・ガードの集合を結果用にコピーする。
         * @param flow 対象経路の所有・初期化状態。対応する借用状態も同じ経路として扱う。
         * @return 借用・停止した親・ガードの集合をコピーした、所有状態に対応するスナップショット。
         */
        const snapshot = (flow: FormalFlowState): FormalBorrowFlowState => ({ ownership: flow,
            active: new Set(this.state(flow).active), guards: new Set(this.state(flow).guards),
            suspended: new Set([...this.state(flow).active].filter(loan => this.suspended(loan, this.state(flow)))) });
        /**
         * @brief 借用終了と所有値の解放を、同じノードの終了操作へ統合する。
         * @param ends 所有値の解放より先に実行する、ノードごとの借用終了操作。
         * @param cleanup 1-Bが各ノードへ登録した所有値の解放操作。
         * @return 各ノードで借用終了を所有値の解放より先に並べた操作表。
         */
        const merge = (ends: Map<AbstractSyntaxNode, FormalBorrowOperation[]>, cleanup: ReadonlyMap<AbstractSyntaxNode, readonly FormalMemoryOperation[]>) =>
            new Map([...new Set([...ends.keys(), ...cleanup.keys()])].map(node => [node, [...ends.get(node) ?? [], ...cleanup.get(node) ?? []]]));
        return { profile: "formal", phase: "borrows", body: this.borrowed, ownership,
            before: new Map([...ownership.before].map(([node, flow]) => [node, snapshot(flow)])),
            after: new Map([...ownership.after].map(([node, flow]) => [node, snapshot(flow)])),
            memory: { operations: this.combined, normalCleanup: merge(this.normalEnds, ownership.memory.normalCleanup),
                errorCleanup: merge(this.errorEnds, ownership.memory.errorCleanup) }, diagnostics: ownership.diagnostics };
    }
}

/** 所有権・初期化・借用を同じフローで検査する1-Cの公開クラス。 */
export class FormalBorrowChecker {
    /**
     * @brief 型と借用元の解決結果を保持する。
     * @param body 前段の型・名前・格納先の解析結果。診断も引き継ぐ。
     */
    constructor(private readonly body: FormalBorrowBodyAnalysis) {
    }

    /**
     * @brief 借用型を含む所有コンテナ・返却等の逃避も拒否する。
     * @return 所有権・借用・寿命の診断、経路の状態、統合した操作表を持つ解析結果。実行許可ではない。
     */
    analyze(): FormalBorrowAnalysis {
        const diagnostics = [...this.body.diagnostics];
        for (const [term, type] of this.body.types) {
            if (getFormalValueMode(type) !== "borrowed" && containsFormalBorrow(type, this.body.declarations)) {
                diagnostics.push({ node: term, charPos: term.charPos, message: "所有コンテナ・クラスの内部へ借用を保存できません" });
            }
        }
        return new BorrowOwnershipChecker({ ...this.body, diagnostics }).analyzeBorrows();
    }
}

/**
 * @brief 借用構文を含めて本体を型解決する。
 * @param declarations 1-Aで解決した宣言・クラス・関数署名と診断。
 * @return 型・名前・元の所有者・借用範囲と診断を保持する本体解析結果。
 */
export function analyzeFormalBorrowBodies(declarations: FormalDeclarationAnalysis): FormalBorrowBodyAnalysis {
    return new FormalBorrowBodyAnalyzer(declarations).analyze();
}

/**
 * @brief 宣言済みの型・借用元を使って所有権と借用を検査する。
 * @param body 前段の型・名前・格納先の解析結果。診断も引き継ぐ。
 * @return 所有権・借用・寿命の診断、経路の状態、統合した操作表を持つ解析結果。実行許可ではない。
 */
export function analyzeFormalBorrows(body: FormalBorrowBodyAnalysis): FormalBorrowAnalysis {
    return new FormalBorrowChecker(body).analyze();
}

/**
 * @brief formalソースの1-A〜1-Cを同期で解析する。構文エラーはSyntaxError、意味エラーはdiagnosticsに保持する。
 * @param source formalとして解析するPythonソース文字列。
 * @return 所有権・借用・寿命の診断、経路の状態、統合した操作表を持つ解析結果。実行許可ではない。
 */
export function analyzeFormalStage1C(source: string): FormalBorrowAnalysis {
    return analyzeFormalBorrows(analyzeFormalBorrowBodies(analyzeFormalDeclarations(source)));
}
