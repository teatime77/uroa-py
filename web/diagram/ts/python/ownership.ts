/** formalの1-Bの所有権・初期化を検査し、元のASTと一組の所有操作・終了処理を作る。 */
import {
    AbstractSyntaxNode, App, BlockStatement, CallStatement, Fn, IfStatement, KeywordArgument,
    Module, RefVar, ReturnStatement, Statement, Term, TypedDeclarationStatement, WhileStatement, indexOpr
} from "./syntax.js";
import { analyzeFormalDeclarations } from "./formal-semantic.js";
import type { FormalFunctionSignature, FormalType } from "./formal-semantic.js";
import type { PythonDiagnostic } from "./semantic.js";
import { analyzeFormalBodies } from "./formal-body.js";
import { canCloneFormalType, getFormalValueMode } from "./formal-types.js";
import type {
    FormalBodyAnalysis, FormalFlowState, FormalMemoryOperation, FormalOwnershipAnalysis,
    FormalPlace, FormalTemporary, FormalValueState, FormalVariable
} from "./formal-types.js";

/** 更新可能な解析中のフロー。結果に渡す際は各状態をコピーする。 */
type Flow = Map<FormalVariable | FormalTemporary, FormalValueState>;

/**
 * @brief Optionを含む所有部分木の終了を操作表へ記録する。Rust生成時は不要なdropを省ける。
 * @param type 検査・分類する型。
 * @return 所有型、または内容の終了処理を明示するOptionならtrue。
 */
function needsDrop(type: FormalType): boolean {
    return getFormalValueMode(type) === "owned" || type.kind === "option";
}

/**
 * @brief 集合や状態を分岐間で共有して書き換えない。
 * @param state 対象経路の所有・初期化・Optionの状態。
 * @return 分岐から独立して更新できる所有・初期化状態。
 */
function copyFlow(state: FormalFlowState): Flow {
    return new Map([...state].map(([root, value]) => [root, { ...value, initializedFields: new Set(value.initializedFields) }]));
}

/**
 * @brief 同じ有限の抽象状態に収束したか比較する。数値そのものをループ解析の状態にしない。
 * @param left 比較する左のフロー状態。
 * @param right 比較する右のフロー状態。
 * @return 使用可能性・初期化済みフィールド・Optionの事実が全て一致すればtrue。
 */
function sameFlow(left: FormalFlowState, right: FormalFlowState): boolean {
    if (left.size !== right.size) {
        return false;
    }
    for (const [root, value] of left) {
        const other = right.get(root);
        if (other === undefined || value.availability !== other.availability || value.option !== other.option
            || value.initializedFields.size !== other.initializedFields.size
            || [...value.initializedFields].some(field => !other.initializedFields.has(field))
            || (value.optionFields?.size ?? 0) !== (other.optionFields?.size ?? 0)
            || [...value.optionFields ?? []].some(([path, fact]) => other.optionFields?.get(path) !== fact)) {
            return false;
        }
    }
    return true;
}

/**
 * 所有する根と一時値を追跡する。借用引数の本体は所有せず、1-Cのborrow.tsが同じフローで競合・寿命を検査する。
 * 入出力は型付きASTの評価順に対応する。組込みの内部のallocate等はその呼出しの所有効果であり、
 * 後段は同じ確保を二度実行しない。ここから既存のバイトコード生成器へは接続しない。
 */
export class FormalOwnershipChecker {
    /** 全段階の診断。 */
    private readonly diagnostics: PythonDiagnostic[];
    /** 各ノードの直前・正常終了後の状態。 */
    private readonly before = new Map<AbstractSyntaxNode, FormalFlowState>();
    protected readonly after = new Map<AbstractSyntaxNode, FormalFlowState>();
    /** 所有効果と正常・異常終了時の解放。 */
    private readonly operations = new Map<AbstractSyntaxNode, FormalMemoryOperation[]>();
    private readonly normalCleanup = new Map<AbstractSyntaxNode, readonly FormalMemoryOperation[]>();
    protected readonly errorCleanup = new Map<AbstractSyntaxNode, readonly FormalMemoryOperation[]>();
    /** ループのbreak/continueの経路。 */
    private readonly loops: { breaks: Flow[]; continues: Flow[] }[] = [];
    /** 現在の関数。 */
    private signature: FormalFunctionSignature | undefined;
    /** 呼出し元へ返す根を、関数内の正常終了処理から除外する。 */
    private readonly returnRoots = new Map<ReturnStatement, FormalTemporary>();
    /** 置換で取り出して捨てる古い値。元の代入式のNone型とは区別する。 */
    private readonly discardedRoots = new Map<App, FormalTemporary>();
    /** ループの再解析で操作表を重複生成しない。検査自体は繰り返す。 */
    protected emitEnabled = true;
    /** 本体解析の一時値と重ならない追加スロット番号。 */
    private nextTemporaryId: number;

    /**
     * @brief 本体解析の診断を引き継ぐ。
     * @param body 前段の型・名前・格納先の解析結果。診断も引き継ぐ。
     */
    constructor(private readonly body: FormalBodyAnalysis) {
        this.diagnostics = [...body.diagnostics];
        this.nextTemporaryId = body.temporaries.size;
    }

    /**
     * @brief 1-Cは所有状態のコピーと同時に借用状態もコピーする。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @return 分岐から独立して更新できる所有・初期化状態。
     */
    protected copyFlow(state: FormalFlowState): Flow {
        return copyFlow(state);
    }

    /**
     * @brief 反復の収束判定。1-Cでは借用の状態も含める。
     * @param left 比較する左のフロー状態。
     * @param right 比較する右のフロー状態。
     * @return 所有状態の使用可能性・初期化・Optionの事実が一致すればtrue。
     */
    protected flowsEqual(left: FormalFlowState, right: FormalFlowState): boolean {
        return sameFlow(left, right);
    }

    /**
     * @brief 1-Cの借用仮引数を関数の入口で有効にする。1-Bには追加状態がない。
     * @param _scope 借用仮引数を有効にする関数またはモジュール。
     * @param _state 入口の所有・初期化状態。1-Bの既定実装は変更しない。
     */
    protected enterScope(_scope: Fn | Module, _state: Flow): void {
    }

    /**
     * @brief 内側のwithを抜けるbreak/continueの借用終了を1-Cで記録する。
     * @param _node ループから脱出するbreakまたはcontinueの文。
     * @param _state 脱出時の所有・初期化状態。1-Bの既定実装は変更しない。
     */
    protected jump(_node: Statement, _state: Flow): void {
    }

    /**
     * @brief 1-Cのwithが借りている一時所有者は、その借用終了まで保持する。
     * @param _root 1-Cで保持の要否を調べる一時値の根。
     * @param _state 対象経路の所有・初期化状態。
     * @return 1-Bの既定実装はfalse。1-Cでは借用中の根ならtrue。
     */
    protected keepTemporary(_root: FormalVariable | FormalTemporary, _state: FormalFlowState): boolean {
        return false;
    }

    /**
     * @brief 短絡評価の合流を元の状態へ反映する。1-Cでは借用集合も同時に移す。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @param merged 到達経路を合流した状態。
     */
    protected overwriteFlow(state: Flow, merged: FormalFlowState): void {
        state.clear();
        for (const [root, value] of merged) {
            state.set(root, value);
        }
    }

    /**
     * @brief 1-Cはコンテナを評価した後、添字の評価中にその配置を保つ。
     * @param _node コンテナを評価し終えた添字アクセス。
     * @param _state 添字を評価する直前の所有・初期化状態。
     */
    protected beforeIndex(_node: App, _state: Flow): void {
    }

    /**
     * @brief 添字の評価を終え、格納先を読む前に短い借用を終了する。
     * @param _node 添字を評価し終えたアクセス。
     * @param _state 要素を読む前の所有・初期化状態。
     */
    protected afterIndex(_node: App, _state: Flow): void {
    }

    /**
     * @brief 複合代入でRHSの評価中だけ保持した格納先の借用を終了する。
     * @param _node RHSを評価し終えた代入。
     * @param _state 格納前の所有・初期化状態。
     */
    protected beforeStore(_node: App, _state: Flow): void {
    }

    /**
     * @brief 所有権・初期化を検査する。診断なしでも借用検査・実行接続は未完了。
     * @return 所有権・初期化の診断、経路の状態とメモリ操作表を持つ解析結果。
     */
    analyze(): FormalOwnershipAnalysis {
        if (this.diagnostics.length === 0) {
            const declarations = this.body.declarations;
            this.checkScope(declarations.module, declarations.module.block);
            for (const signature of declarations.functions.values()) {
                this.signature = signature;
                this.checkScope(signature.declaration, signature.declaration.block);
            }
            for (const owner of declarations.classes.values()) {
                if (owner.fields.size !== 0 && !owner.methods.has("__init__")) {
                    this.fail(owner.declaration, "フィールドを初期化する__init__が必要です");
                }
                for (const signature of owner.methods.values()) {
                    this.signature = signature;
                    this.checkScope(signature.declaration, signature.declaration.block);
                }
            }
        }
        this.diagnostics.sort((a, b) => a.charPos - b.charPos);
        return { profile: "formal", phase: "ownership", body: this.body, before: this.before, after: this.after,
            memory: { operations: this.operations, normalCleanup: this.normalCleanup, errorCleanup: this.errorCleanup },
            diagnostics: this.diagnostics };
    }

    /**
     * @brief 同じ反復で同じ問題を何度も報告しない。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param message 元位置とともに記録する診断メッセージ。
     */
    protected fail(node: AbstractSyntaxNode, message: string): void {
        if (!this.diagnostics.some(diagnostic => diagnostic.node === node && diagnostic.message === message)) {
            this.diagnostics.push({ node, charPos: node.charPos, message });
        }
    }

    /**
     * @brief 初期化済みの型の状態。構築中のselfだけは空のフィールド集合から開始する。
     * @param type 検査・分類する型。
     * @param constructing trueなら構築中のselfとして初期化済みフィールドを空にする。
     * @return 利用可能な値の状態。構築中のself以外のクラスは全フィールドを初期化済みとする。
     */
    protected available(type: FormalType, constructing = false): FormalValueState {
        const target = type.kind === "borrow" || type.kind === "mutBorrow" ? type.target : type;
        return { availability: "available", option: "unknown", initializedFields: new Set(!constructing && target.kind === "class"
            ? this.body.declarations.classes.get(target.declaration.name)?.fields.keys() ?? [] : []) };
    }

    /**
     * @brief 引数は利用可能、局所変数は未初期化として開始する。
     * @param scope 本体の所有権を検査する関数またはモジュール。
     * @param block ソース順に検査する文列。
     */
    private checkScope(scope: Fn | Module, block: BlockStatement): void {
        const state: Flow = new Map();
        for (const variable of this.body.variables.get(scope)?.values() ?? []) {
            const parameter = scope instanceof Fn && scope.args.some(argument => argument === variable.declaration);
            const constructing = this.signature?.kind === "constructor" && variable.name === "self";
            state.set(variable, parameter ? this.available(variable.type, constructing)
                : { availability: "uninitialized", option: "unknown", initializedFields: new Set() });
        }
        this.enterScope(scope, state);
        const result = this.checkBlock(block, state);
        if (result !== undefined) {
            this.checkConstructor(block, result);
            this.normalCleanup.set(scope, this.cleanup(scope, result, true));
        }
    }

    /**
     * @brief 元の全ての到達経路で使用可能な値だけを使用可能に保つ。
     * @param states 合流する到達経路の状態一覧。
     * @return 分岐から独立して更新できる所有・初期化状態。
     */
    protected mergeStates(states: readonly FormalFlowState[]): Flow {
        const result: Flow = new Map();
        const roots = new Set(states.flatMap(state => [...state.keys()]));
        for (const root of roots) {
            const values = states.map(state => state.get(root) ?? { availability: "uninitialized" as const,
                option: "unknown" as const, initializedFields: new Set<string>() });
            const first = values[0];
            result.set(root, { availability: values.every(value => value.availability === first.availability)
                ? first.availability : "maybeUnavailable", option: values.every(value => value.option === first.option) ? first.option : "unknown",
                initializedFields: new Set([...first.initializedFields].filter(field => values.every(value => value.initializedFields.has(field)))),
                optionFields: new Map([...first.optionFields ?? []].filter(([path, fact]) => values.every(value => value.optionFields?.get(path) === fact))) });
        }
        return result;
    }

    /**
     * @brief 順次処理し、return/break/continue後の到達不能な文を所有操作へ変換しない。
     * @param block ソース順に検査する文列。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @return 後続へ進める正常経路の状態。全経路でreturnやループ脱出となる場合はundefined。
     */
    protected checkBlock(block: BlockStatement, state: Flow): Flow | undefined {
        let current: Flow | undefined = state;
        for (const statement of block.statements) {
            if (current === undefined) {
                break;
            }
            this.before.set(statement, this.copyFlow(current));
            current = this.statement(statement, current);
            if (current !== undefined) {
                this.releaseTemporaries(statement, current);
                this.after.set(statement, this.copyFlow(current));
            }
        }
        return current;
    }

    /**
     * @brief 所有する値だけを逆順に破棄する。未初期化・移動済みは条件付きで除外する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @param normal trueなら正常終了、falseなら失敗時の解放として扱う。
     * @return 構築の逆順の条件付きdrop一覧。正常終了では移転先・構築中のselfを除く。
     */
    protected cleanup(node: AbstractSyntaxNode, state: FormalFlowState, normal = false): readonly FormalMemoryOperation[] {
        const result: FormalMemoryOperation[] = [];
        for (const [root] of [...state].reverse()) {
            if (!needsDrop(root.type)) {
                continue;
            }
            if (normal && ((this.signature?.kind === "constructor" && "name" in root && root.name === "self")
                || [...this.returnRoots.values()].includes(root as FormalTemporary))) {
                continue;
            }
            result.push({ node, kind: "drop", input: { root, path: [], type: root.type }, ifAvailable: true });
        }
        return result;
    }

    /**
     * @brief 完全な式を評価し終えたら、変数へ移していない所有一時値を解放する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    protected releaseTemporaries(node: AbstractSyntaxNode, state: Flow): void {
        const operations = this.normalCleanup.get(node) ?? [];
        const added: FormalMemoryOperation[] = [];
        for (const [root, value] of [...state].reverse()) {
            if ("expression" in root && ![...this.returnRoots.values()].includes(root)
                && !this.keepTemporary(root, state)
                && needsDrop(root.type) && value.availability !== "moved" && value.availability !== "uninitialized") {
                added.push({ node, kind: "drop", input: { root, path: [], type: root.type }, ifAvailable: true });
                state.set(root, { availability: "moved", option: "unknown", initializedFields: new Set() });
            }
        }
        if (this.emitEnabled && added.length !== 0) {
            this.normalCleanup.set(node, [...operations, ...added]);
        }
    }

    /**
     * @brief 操作の直前の所有者を記録する。操作失敗時の解放はこの状態を基準にする。
     * @param operation 元位置と入出力を持つ所有操作。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    protected emit(operation: FormalMemoryOperation, state: FormalFlowState): void {
        if (this.emitEnabled) {
            const operations = this.operations.get(operation.node) ?? [];
            operations.push(operation);
            this.operations.set(operation.node, operations);
            this.errorCleanup.set(operation.node, this.cleanup(operation.node, state));
        }
    }

    /**
     * @brief フィールドを使う前に、そのフィールドが構築済みかも検査する。
     * @param place 所有元へ正規化した対象の格納先。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @param writing trueなら格納先としてのアクセス、falseなら値の読取りとして検査する。
     */
    protected read(place: FormalPlace, node: AbstractSyntaxNode, state: FormalFlowState, writing = false): void {
        const value = state.get(place.root);
        if (value?.availability !== "available") {
            this.fail(node, "未初期化・移動済み、または一部経路で使用不可の値です");
            return;
        }
        let type = place.root.type;
        if (type.kind === "borrow" || type.kind === "mutBorrow") {
            type = type.target;
        }
        for (const [index, part] of place.path.entries()) {
            if (type.kind === "option" && part.kind === "field" && part.name === "value") {
                if (this.optionFact({ ...place, path: place.path.slice(0, index), type }, state) !== "some") {
                    this.fail(node, "Optionの内容を使う前にSomeであることを検査してください");
                }
                type = type.target;
            }
            else if (type.kind === "class" && part.kind === "field") {
                type = this.body.declarations.classes.get(type.declaration.name)?.fields.get(part.name)?.type ?? { kind: "error" };
            }
            else if ((type.kind === "list" || type.kind === "store") && part.kind === "item") {
                type = type.target;
            }
        }
        if (this.signature?.kind === "constructor" && "name" in place.root && place.root.name === "self") {
            const first = place.path[0];
            if (first?.kind === "field" && (!writing || place.path.length !== 1) && !value.initializedFields.has(first.name)) {
                this.fail(node, `未初期化のフィールドです: ${first.name}`);
            }
            if (first === undefined && !writing) {
                this.checkConstructor(node, state);
            }
        }
    }

    /**
     * @brief 添字を含まない固定フィールド経路だけを識別する。フィールド名にドットは含まれない。
     * @param place 所有元へ正規化した対象の格納先。
     * @return 固定フィールドをドットで結んだ経路。根は空文字列、添字を含む場合はundefined。
     */
    private fieldKey(place: FormalPlace): string | undefined {
        return place.path.every(part => part.kind === "field")
            ? place.path.map(part => part.kind === "field" ? part.name : "").join(".") : undefined;
    }

    /**
     * @brief 根または固定フィールドのOptionの検査結果を読む。
     * @param place 所有元へ正規化した対象の格納先。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @return 対象のOptionについて判明しているsome・none・unknownの状態。
     */
    private optionFact(place: FormalPlace, state: FormalFlowState): "some" | "none" | "unknown" {
        const key = this.fieldKey(place);
        const value = state.get(place.root);
        return key === "" ? value?.option ?? "unknown" : key === undefined ? "unknown" : value?.optionFields?.get(key) ?? "unknown";
    }

    /**
     * @brief 更新した場所以下の検査結果を無効化し、判明している新しいOptionの状態を設定する。
     * @param place 所有元へ正規化した対象の格納先。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @param fact 更新後のOptionの状態。省略時はunknownとして既存の検査結果を無効化する。
     */
    private updateFacts(place: FormalPlace, state: Flow, fact: "some" | "none" | "unknown" = "unknown"): void {
        const value = state.get(place.root);
        if (value === undefined) {
            return;
        }
        const key = this.fieldKey(place);
        const fields = new Map([...value.optionFields ?? []].filter(([path]) => key !== undefined && key !== ""
            && path !== key && !path.startsWith(`${key}.`)));
        if (key !== undefined && key !== "" && fact !== "unknown") {
            fields.set(key, fact);
        }
        state.set(place.root, { ...value, option: key === "" ? fact : value.option, optionFields: fields });
    }

    /**
     * @brief フィールドのアドレス評価では本体全体を外へ渡したことにしない。
     * @param term 解析・評価する元の式。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @param writing trueなら格納先としてのアクセス、falseなら値の読取りとして検査する。
     * @return 対象式の格納先。値を生成する式など、場所がなければundefined。
     */
    protected address(term: Term, state: Flow, writing = false): FormalPlace | undefined {
        const place = this.body.places.get(term);
        if (term instanceof App && (term.fncName === "." || term.fncName === indexOpr)) {
            const base = term.args[0];
            if (this.body.places.has(base) && base instanceof App) {
                this.address(base, state);
            }
            else if (!this.body.places.has(base)) {
                this.evaluate(base, state);
            }
            if (term.fncName === indexOpr) {
                this.beforeIndex(term, state);
                this.evaluate(term.args[1], state);
                this.afterIndex(term, state);
            }
        }
        if (place !== undefined) {
            this.read(place, term, state, writing);
        }
        return place;
    }

    /**
     * @brief 評価した式を所有する一時スロット。
     * @param term 解析・評価する元の式。
     * @return その式に割り当てた一時スロットを根とする格納先。
     */
    protected temporary(term: Term): FormalPlace {
        const root = this.body.temporaries.get(term)!;
        return { root, path: [], type: root.type };
    }

    /**
     * @brief 元の親を穴あきにする一般的な部分移動を禁止する。
     * @param source 移動元の所有スロット。
     * @param output コピー・移動・格納の結果を受け取る根のスロット。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    private checkMove(source: FormalPlace, output: FormalPlace, node: AbstractSyntaxNode, state: Flow): void {
        this.read(source, node, state);
        if (source.path.length !== 0 || getFormalValueMode(source.type) === "borrowed") {
            this.fail(node, "フィールド・要素・借用から直接moveできません。replace/pop/takeを使ってください");
            return;
        }
        if (source.root === output.root && output.path.length !== 0) {
            this.fail(node, "自分の部分木へ所有権を移すことはできません");
            return;
        }
        this.emit({ node, kind: "move", input: source, output }, state);
        state.set(output.root, { ...state.get(source.root)!, initializedFields: new Set(state.get(source.root)!.initializedFields) });
        state.set(source.root, { availability: "moved", option: "unknown", initializedFields: new Set() });
    }

    /**
     * @brief 既存の所有値は明示的なmove/cloneなしに新しい所有先へ入れない。
     * @param term 解析・評価する元の式。
     * @param output コピー・移動・格納の結果を受け取る根のスロット。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    private consume(term: Term, output: FormalPlace, state: Flow): void {
        this.evaluate(term, state);
        const source = this.body.places.get(term);
        const type = this.body.types.get(term)!;
        if (source !== undefined && getFormalValueMode(type) === "owned") {
            this.fail(term, "所有値の受渡しにはmoveまたはcloneを明示してください");
            return;
        }
        const input = source ?? this.temporary(term);
        if (input.root === output.root && input.path.length === 0 && output.path.length === 0) {
            return;
        }
        if (getFormalValueMode(type) === "borrowed") {
            this.fail(term, "借用・解決結果は所有値として保存・返却できません。借用引数か専用withで使用してください");
            return;
        }
        if (getFormalValueMode(output.type) === "owned") {
            this.checkMove(input, output, term, state);
        }
        else {
            this.emit({ node: term, kind: "copy", input, output }, state);
            state.set(output.root, { ...this.available(output.type), option: this.optionFact(input, state) });
        }
    }

    /**
     * @brief 根への格納。ループの初回が未初期化でも、後続反復の古い所有値を条件付きで破棄する。
     * @param input 格納する値を持つ一時スロット。
     * @param output コピー・移動・格納の結果を受け取る根のスロット。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    private storeRoot(input: FormalPlace, output: FormalPlace, node: AbstractSyntaxNode, state: Flow): void {
        if (state.get(input.root)?.availability !== "available") {
            // consumeで拒否した内部借用等を、未生成の一時値から格納しない。
            return;
        }
        if (needsDrop(output.type)) {
            this.emit({ node, kind: "drop", input: output, ifAvailable: true }, state);
            this.checkMove(input, output, node, state);
        }
        else {
            this.emit({ node, kind: "copy", input, output }, state);
            state.set(output.root, { ...state.get(input.root)!, initializedFields: new Set(state.get(input.root)!.initializedFields) });
        }
    }

    /**
     * @brief 式をソース順に評価し、根を共有しない形で所有効果を記録する。
     * @param term 解析・評価する元の式。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    protected evaluate(term: Term, state: Flow): void {
        this.before.set(term, this.copyFlow(state));
        const output = this.temporary(term);
        if (term instanceof RefVar) {
            const place = this.body.places.get(term);
            if (place !== undefined) {
                this.read(place, term, state);
            }
        }
        else if (term instanceof App && (term.fncName === "." || term.fncName === indexOpr)) {
            this.address(term, state);
        }
        else if (term instanceof App && (term.fncName === "and" || term.fncName === "or")) {
            this.evaluate(term.args[0], state);
            const skipped = this.copyFlow(state);
            const evaluated = this.copyFlow(state);
            this.refine(term.args[0], term.fncName === "and", evaluated);
            this.evaluate(term.args[1], evaluated);
            const merged = this.mergeStates([skipped, evaluated]);
            this.overwriteFlow(state, merged);
        }
        else if (term instanceof App && this.body.calls.has(term)) {
            this.call(term, state);
        }
        else if (term instanceof App && !this.body.integerLiterals.has(term)) {
            for (const argument of term.args) {
                this.evaluate(argument, state);
            }
        }
        if (this.emitEnabled && !this.errorCleanup.has(term)) {
            this.errorCleanup.set(term, this.cleanup(term, state));
        }
        if (!this.body.places.has(term) && (!(term instanceof App) || !this.body.calls.has(term) || !state.has(output.root))) {
            state.set(output.root, this.available(output.type));
            if (needsDrop(output.type)) {
                this.emit({ node: term, kind: "allocate", type: output.type, output }, state);
            }
        }
        if (term instanceof RefVar && term.name === "None" && output.type.kind === "option") {
            state.set(output.root, { ...this.available(output.type), option: "none" });
        }
        this.after.set(term, this.copyFlow(state));
    }

    /**
     * @brief 組込みと関数の入力を評価し、所有値の移転・Optionの無効化を扱う。
     * @param app 解析・評価する演算または呼出しの構文木。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    protected call(app: App, state: Flow): void {
        const call = this.body.calls.get(app)!;
        const output = this.temporary(app);
        const member = app.fncName === "()" && app.args[0] instanceof App && app.args[0].fncName === "." ? app.args[0] : undefined;
        const receiver = member?.args[0];
        const args = member === undefined ? app.args : app.args.slice(1);
        if (receiver !== undefined) {
            if (this.body.places.has(receiver)) {
                this.address(receiver, state);
            }
            else {
                this.evaluate(receiver, state);
            }
        }
        if (call.kind === "builtin") {
            const operation = call.operation;
            if (operation === "borrow" || operation === "borrow-mut") {
                // 所有権を移さず、対象を評価する。開始・終了と競合の検査は1-Cが同じ位置で行う。
                const place = this.address(args[0], state);
                if (place === undefined) {
                    this.evaluate(args[0], state);
                }
                state.set(output.root, this.available(output.type));
                return;
            }
            if (operation === "move" || operation === "clone" || operation === "drop") {
                const source = this.address(args[0], state) ?? this.temporary(args[0]);
                if (!this.body.places.has(args[0])) {
                    this.evaluate(args[0], state);
                }
                if (operation === "move") {
                    this.checkMove(source, output, app, state);
                }
                else if (operation === "clone") {
                    this.read(source, app, state);
                    if (!canCloneFormalType(source.type, this.body.declarations)) {
                        this.fail(app, "この型はcloneできません");
                    }
                    this.emit({ node: app, kind: "clone", input: source, output }, state);
                    state.set(output.root, { ...this.available(output.type), option: this.optionFact(source, state) });
                }
                else {
                    if (source.path.length !== 0 || getFormalValueMode(source.type) === "borrowed") {
                        this.fail(app, "所有する根だけをdropできます");
                    }
                    this.emit({ node: app, kind: "drop", input: source, ifAvailable: false }, state);
                    state.set(source.root, { availability: "moved", option: "unknown", initializedFields: new Set() });
                }
                return;
            }
            if (operation === "replace") {
                const target = this.address(args[0], state);
                this.consume(args[1], this.temporary(args[1]), state);
                if (target !== undefined) {
                    this.read(target, app, state);
                    const previousFact = this.optionFact(target, state);
                    this.emit({ node: app, kind: "replace", target, replacement: this.temporary(args[1]), previous: output }, state);
                    this.updateFacts(target, state, this.optionFact(this.temporary(args[1]), state));
                    state.set(this.temporary(args[1]).root, { availability: "moved", option: "unknown", initializedFields: new Set() });
                    state.set(output.root, { ...this.available(output.type), option: previousFact });
                }
                return;
            }
            for (const [index, argument] of args.entries()) {
                if ((operation === "read-integer" || operation === "write-integer") && (index === 2 || index === 3)) {
                    continue;
                }
                if (operation === "list-append" || operation === "new-option") {
                    this.consume(argument, this.temporary(argument), state);
                }
                else {
                    this.evaluate(argument, state);
                }
            }
            if (this.emitEnabled) {
                this.errorCleanup.set(app, this.cleanup(app, state));
            }
            if (receiver !== undefined) {
                const place = this.body.places.get(receiver) ?? this.temporary(receiver);
                if (place !== undefined) {
                    this.read(place, app, state);
                    if (["option-take", "option-take-some"].includes(operation)) {
                        if (operation === "option-take-some" && this.optionFact(place, state) !== "some") {
                            this.fail(app, "take_someの前にSomeであることを検査してください");
                        }
                        this.emit({ node: app, kind: "take", input: place, output }, state);
                        this.updateFacts(place, state, "none");
                    }
                    else if (["list-append", "list-pop"].includes(operation)) {
                        this.updateFacts(place, state);
                    }
                }
            }
            state.set(output.root, this.available(output.type));
            if (operation === "new-option") {
                state.set(output.root, { ...this.available(output.type), option: args.length === 0 ? "none" : "some" });
            }
            if (operation === "list-append" || operation === "new-option") {
                for (const argument of args) {
                    state.set(this.temporary(argument).root, { availability: "moved", option: "unknown", initializedFields: new Set() });
                }
            }
            return;
        }
        const parameters = call.kind === "function" ? call.signature.parameters.slice(member === undefined ? 0 : 1)
            : call.signature.methods.get("__init__")?.parameters.slice(1) ?? [];
        const transferred: FormalTemporary[] = [];
        for (const [index, argument] of args.entries()) {
            const expression = argument instanceof KeywordArgument ? argument.value : argument;
            const parameter = argument instanceof KeywordArgument ? parameters.find(item => item.declaration.name === argument.name) : parameters[index];
            if (parameter !== undefined && getFormalValueMode(parameter.type) === "owned") {
                this.consume(expression, this.temporary(expression), state);
                transferred.push(this.body.temporaries.get(expression)!);
            }
            else {
                this.evaluate(expression, state);
            }
        }
        if (receiver !== undefined) {
            this.read(this.body.places.get(receiver) ?? this.temporary(receiver), app, state);
        }
        if (this.emitEnabled) {
            this.errorCleanup.set(app, this.cleanup(app, state));
        }
        if (call.kind === "constructor") {
            this.emit({ node: app, kind: "allocate", type: output.type, output }, state);
        }
        for (const root of transferred) {
            state.set(root, { availability: "moved", option: "unknown", initializedFields: new Set() });
        }
        // 所有Optionの事実は無効にする。解決結果はストア借用中に固定され、呼出しへ保存もできない。
        for (const [root, value] of state) {
            if (root.type.kind !== "resolution") {
                state.set(root, { ...value, option: "unknown", optionFields: undefined });
            }
        }
        state.set(output.root, this.available(output.type));
    }

    /**
     * @brief Option・内部解決結果のis_some()/is None/notを条件の経路に反映する。
     * @param condition 経路の条件となる式。
     * @param truth 条件が真の経路ならtrue、偽の経路ならfalse。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    private refine(condition: Term, truth: boolean, state: Flow): void {
        if (!(condition instanceof App)) {
            return;
        }
        if (condition.fncName === "not") {
            this.refine(condition.args[0], !truth, state);
            return;
        }
        if ((condition.fncName === "and" && truth) || (condition.fncName === "or" && !truth)) {
            this.refine(condition.args[0], truth, state);
            this.refine(condition.args[1], truth, state);
            return;
        }
        let target: Term | undefined;
        let some = truth;
        const call = this.body.calls.get(condition);
        if (call?.kind === "builtin" && ["option-is-some", "store-is-some"].includes(call.operation) && condition.args[0] instanceof App) {
            target = condition.args[0].args[0];
        }
        if (condition.fncName === "<compare>" && condition.args.length === 2) {
            const [left, right] = condition.args;
            target = left instanceof RefVar && left.name === "None" ? right : right instanceof RefVar && right.name === "None" ? left : undefined;
            some = condition.comparisonOperators[0] === "is not" ? truth : !truth;
        }
        const place = target === undefined ? undefined : this.body.places.get(target);
        if (place !== undefined && (place.type.kind === "option" || place.type.kind === "resolution") && state.has(place.root)) {
            this.updateFacts(place, state, some ? "some" : "none");
        }
    }

    /**
     * @brief 全ての正常終了経路で構築中のselfのフィールドを確認する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param state 対象経路の所有・初期化・Optionの状態。
     */
    private checkConstructor(node: AbstractSyntaxNode, state: FormalFlowState): void {
        if (this.signature?.kind !== "constructor") {
            return;
        }
        const self = this.body.variables.get(this.signature.declaration)?.get("self");
        const fields = this.body.declarations.classes.get(this.signature.owner!.name)?.fields;
        if (self === undefined) {
            return;
        }
        const initialized = state.get(self)?.initializedFields;
        for (const name of fields?.keys() ?? []) {
            if (!initialized?.has(name)) {
                this.fail(node, `__init__の正常終了前にフィールドを初期化してください: ${name}`);
            }
        }
    }

    /**
     * @brief 分岐・反復・脱出を処理する。
     * @param statement 検査する代入・制御文などの構文木。
     * @param state 対象経路の所有・初期化・Optionの状態。
     * @return 後続へ進める正常経路の状態。全経路でreturnやループ脱出となる場合はundefined。
     */
    protected statement(statement: Statement, state: Flow): Flow | undefined {
        if (statement instanceof TypedDeclarationStatement) {
            if (statement.value !== undefined) {
                const variable = [...state.keys()].find(root => "declaration" in root && root.declaration === statement)!;
                const input = this.temporary(statement.value);
                this.consume(statement.value, input, state);
                this.storeRoot(input, { root: variable, path: [], type: variable.type }, statement, state);
            }
        }
        else if (statement instanceof CallStatement) {
            const app = statement.app;
            if (app instanceof App && app.isAssignmentApp()) {
                const target = this.body.places.get(app.args[0])!;
                const value = app.args[1];
                if (app.fncName !== "=") {
                    this.address(app.args[0], state);
                }
                const temporary = this.temporary(value);
                this.consume(value, temporary, state);
                if (this.emitEnabled) {
                    // 複合代入の数値演算・格納にも失敗経路を用意し、RHSの一時所有値を保持する。
                    this.errorCleanup.set(app, this.cleanup(app, state));
                }
                this.beforeStore(app, state);
                if (app.fncName === "=" && target.path.length !== 0) {
                    this.address(app.args[0], state, true);
                }
                if (app.fncName !== "=") {
                    // 数値の演算と格納は元のASTが表す。操作表にはRHS中の移動等だけを残す。
                    if (target.path.length === 0) {
                        state.set(target.root, this.available(target.type));
                    }
                    else {
                        this.read(target, app, state, true);
                    }
                    return state;
                }
                if (target.path.length === 0) {
                    this.storeRoot(temporary, target, app, state);
                }
                else {
                    this.read(target, app, state, true);
                    const old = state.get(target.root)!;
                    const first = target.path[0];
                    const initializing = this.signature?.kind === "constructor" && "name" in target.root && target.root.name === "self"
                        && first?.kind === "field" && target.path.length === 1 && !old.initializedFields.has(first.name);
                    if (initializing) {
                        this.emit({ node: app, kind: "initialize", target, input: temporary }, state);
                        state.set(target.root, { ...old, initializedFields: new Set([...old.initializedFields, first.name]) });
                    }
                    else {
                        let root = this.discardedRoots.get(app);
                        if (root === undefined) {
                            root = { id: this.nextTemporaryId++,
                                expression: app, type: target.type };
                            this.discardedRoots.set(app, root);
                        }
                        const previous = { root, path: [], type: target.type };
                        this.emit({ node: app, kind: "replace", target, replacement: temporary, previous }, state);
                        state.set(root, this.available(target.type));
                    }
                    this.updateFacts(target, state, this.optionFact(temporary, state));
                    state.set(temporary.root, { availability: "moved", option: "unknown", initializedFields: new Set() });
                }
            }
            else {
                this.evaluate(app, state);
            }
        }
        else if (statement instanceof ReturnStatement) {
            if (statement.value !== undefined) {
                let root = this.returnRoots.get(statement);
                if (root === undefined) {
                    root = { id: this.nextTemporaryId++, expression: statement.value,
                        type: this.body.types.get(statement.value)! };
                    this.returnRoots.set(statement, root);
                }
                this.consume(statement.value, { root, path: [], type: root.type }, state);
            }
            this.checkConstructor(statement, state);
            this.normalCleanup.set(statement, this.cleanup(statement, state, true));
            return undefined;
        }
        else if (statement instanceof IfStatement) {
            this.evaluate(statement.condition, state);
            this.releaseTemporaries(statement.condition, state);
            const thenState = this.copyFlow(state);
            const elseState = this.copyFlow(state);
            this.refine(statement.condition, true, thenState);
            this.refine(statement.condition, false, elseState);
            const thenResult = this.checkBlock(statement.ifBlock, thenState);
            const elseResult = statement.elseIf !== undefined ? this.statement(statement.elseIf, elseState)
                : statement.elseBlock !== undefined ? this.checkBlock(statement.elseBlock, elseState) : elseState;
            const continuing = [thenResult, elseResult].filter((value): value is Flow => value !== undefined);
            return continuing.length === 0 ? undefined : this.mergeStates(continuing);
        }
        else if (statement instanceof WhileStatement) {
            const entry = this.copyFlow(state);
            let header = this.copyFlow(state);
            const emitting = this.emitEnabled;
            const exits: Flow[] = [];
            while (true) {
                const iteration = this.copyFlow(header);
                this.evaluate(statement.condition, iteration);
                this.releaseTemporaries(statement.condition, iteration);
                const stopped = this.copyFlow(iteration);
                this.refine(statement.condition, false, stopped);
                exits.push(stopped);
                this.refine(statement.condition, true, iteration);
                const loop = { breaks: [] as Flow[], continues: [] as Flow[] };
                this.loops.push(loop);
                const end = this.checkBlock(statement.block, iteration);
                this.loops.pop();
                exits.push(...loop.breaks);
                const next = this.mergeStates([entry, ...loop.continues, ...(end === undefined ? [] : [end])]);
                if (this.flowsEqual(next, header)) {
                    break;
                }
                header = next;
                this.emitEnabled = false;
            }
            this.emitEnabled = emitting;
            return this.mergeStates(exits);
        }
        else if (statement.keyword === "break" || statement.keyword === "continue") {
            this.jump(statement, state);
            const loop = this.loops[this.loops.length - 1];
            if (loop !== undefined) {
                (statement.keyword === "break" ? loop.breaks : loop.continues).push(this.copyFlow(state));
            }
            return undefined;
        }
        return state;
    }
}

/**
 * @brief 本体の型を保持したまま、所有権・初期化検査と所有操作表を加える。
 * @param body 前段の型・名前・格納先の解析結果。診断も引き継ぐ。
 * @return 所有権・初期化の診断、経路の状態とメモリ操作表を持つ解析結果。
 */
export function analyzeFormalOwnership(body: FormalBodyAnalysis): FormalOwnershipAnalysis {
    return new FormalOwnershipChecker(body).analyze();
}

/**
 * @brief formalのソースから1-A/1-Bを同期で解析する。実行・生成・借用の証明は行わない。
 * @param source formalとして解析するPythonソース文字列。
 * @return 所有権・初期化の診断、経路の状態とメモリ操作表を持つ解析結果。
 */
export function analyzeFormalStage1B(source: string): FormalOwnershipAnalysis {
    return analyzeFormalOwnership(analyzeFormalBodies(analyzeFormalDeclarations(source)));
}
