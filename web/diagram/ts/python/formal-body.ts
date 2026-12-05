/** formalの1-Bの名前・式・文の型を解析し、所有権検査へ渡す格納先と一時値を作る。 */
import {
    AbstractSyntaxNode, App, BlockStatement, CallStatement, ConstNum, Fn, IfStatement, KeywordArgument,
    FormalBorrowWithStatement, FormalStoreResolveStatement, Module, RefVar, ReturnStatement, Statement, Str, Term, TypedDeclarationStatement, WhileStatement, indexOpr
} from "./syntax.js";
import type { PythonDiagnostic } from "./semantic.js";
import type { FormalDeclarationAnalysis, FormalFunctionSignature, FormalType } from "./formal-semantic.js";
import { getFormalValueMode, parseFormalIntegerLiteral, sameFormalType, validateFormalOwnedTypes } from "./formal-types.js";
import type {
    FormalBodyAnalysis, FormalBuiltinOperation, FormalIntegerType, FormalPlace, FormalResolvedCall,
    FormalTemporary, FormalVariable
} from "./formal-types.js";

/** 診断回復用の型。 */
const errorType: FormalType = { kind: "error" };
/** 条件・比較で使う型。 */
const boolType: FormalType = { kind: "scalar", name: "bool" };
/** 長さと注釈のない整数の型。 */
const intType: FormalIntegerType = { kind: "scalar", name: "int" };
/** 値なしreturnの型。 */
const noneType: FormalType = { kind: "none" };
/** 型名とは別に、値として隠蔽できない組込み操作名。 */
const builtinNames = new Set([
    "move", "clone", "replace", "drop", "some", "len", "byte_length", "copy_bytes", "read_integer", "write_integer",
    "bool", "int", "int64", "uint8", "uint32", "uint64", "float", "float64", "str", "bytes", "list", "Option",
    "Borrow", "MutBorrow", "WeakRef", "ObjectID", "Store", "weak_ref", "True", "False", "None", "borrow", "borrow_mut"
]);

/**
 * @brief 借用先の型を読む。借用寿命・競合の証明は1-Cの責任。
 * @param type 検査・分類する型。
 * @return Borrow/MutBorrowなら参照先の型。それ以外は元の型。
 */
function targetType(type: FormalType): FormalType {
    return type.kind === "borrow" || type.kind === "mutBorrow" ? type.target : type;
}

/**
 * @brief boolを数値へ混ぜない。
 * @param type 検査・分類する型。
 * @return bool以外の数値スカラー型であればtrue。
 */
function numeric(type: FormalType): boolean {
    return type.kind === "scalar" && type.name !== "bool";
}

/**
 * @brief 関数末尾への到達可能性を保守的に調べる。ループが終了しないことは証明しない。
 * @param block ソース順に検査する文列。
 * @return 関数末尾へ到達する可能性があればtrue。全経路がreturnする場合はfalse。
 */
function fallsThrough(block: BlockStatement): boolean {
    for (const statement of block.statements) {
        if (statement instanceof ReturnStatement) {
            return false;
        }
        if ((statement instanceof FormalBorrowWithStatement || statement instanceof FormalStoreResolveStatement) && !fallsThrough(statement.block)) {
            return false;
        }
        if (statement instanceof IfStatement && !fallsThrough(statement.ifBlock)) {
            const alternative = statement.elseIf === undefined ? statement.elseBlock : new BlockStatement([statement.elseIf]);
            if (alternative !== undefined && !fallsThrough(alternative)) {
                return false;
            }
        }
    }
    return true;
}

/**
 * 1-Aの署名から本体を検査する。list()/Option()は型付き代入等の文脈から要素型を得る。
 * some(x)、move/clone/replace/drop、コンテナのメソッドは静的な組込み操作で、別名化はしない。
 * 1-Cから呼ぶ場合だけ借用式とwithを型解決する。寿命と競合はborrow.tsで検査する。
 * 1-Dから呼ぶ場合はStoreと解決結果も型解決する。例外構文とコード生成はまだ扱わない。
 */
export class FormalBodyAnalyzer {
    /** スコープごとの変数。 */
    private readonly variables = new Map<Fn | Module, Map<string, FormalVariable>>();
    /** 変数を指す名前。 */
    private readonly references = new Map<RefVar, FormalVariable>();
    /** 式の型。 */
    private readonly types = new Map<Term, FormalType>();
    /** 丸めない整数定数。 */
    private readonly integerLiterals = new Map<Term, bigint>();
    /** ソースの一つの式に対応する一時スロット。 */
    private readonly temporaries = new Map<Term, FormalTemporary>();
    /** 格納先の解決表。 */
    private readonly places = new Map<Term, FormalPlace>();
    /** 呼出し先。 */
    private readonly calls = new Map<App, FormalResolvedCall>();
    /** 前段を含む診断。 */
    private readonly diagnostics: PythonDiagnostic[];
    /** 戻り値の検査で使う署名。 */
    private readonly signatures = new Map<Fn, FormalFunctionSignature>();

    /**
     * @brief 元の木と前段の診断を保持する。
     * @param declarations 1-Aの宣言・署名・型注釈と、その解析の診断。
     * @param borrowEnabled trueなら1-C用の借用式と借用withを型解決する。競合・寿命の検査は後段で行う。
     * @param storeEnabled trueなら1-DのStoreと解決withを型解決する。
     */
    constructor(private readonly declarations: FormalDeclarationAnalysis, private readonly borrowEnabled = false,
        private readonly storeEnabled = false) {
        this.diagnostics = [...declarations.diagnostics, ...validateFormalOwnedTypes(declarations)];
    }

    /**
     * @brief 型・名前・一時値を確定する。エラーのある入力は所有操作へ変換しない。
     * @return 式の型・名前・格納先・一時値・呼出し先と診断を保持する本体解析結果。
     */
    analyze(): FormalBodyAnalysis {
        const module = this.declarations.module;
        this.variables.set(module, new Map());
        for (const signature of this.declarations.functions.values()) {
            if (builtinNames.has(signature.declaration.name)) {
                this.fail(signature.declaration, "組込み操作の名前は再定義できません");
            }
            this.signatures.set(signature.declaration, signature);
        }
        for (const owner of this.declarations.classes.values()) {
            if (builtinNames.has(owner.declaration.name)) {
                this.fail(owner.declaration, "組込み操作の名前は再定義できません");
            }
            for (const signature of owner.methods.values()) {
                this.signatures.set(signature.declaration, signature);
            }
        }
        if (this.diagnostics.length === 0) {
            this.block(module.block, module);
            for (const signature of this.signatures.values()) {
                this.analyzeFunction(signature);
            }
        }
        this.diagnostics.sort((a, b) => a.charPos - b.charPos);
        return { profile: "formal", phase: "types", declarations: this.declarations,
            variables: this.variables, references: this.references, types: this.types,
            integerLiterals: this.integerLiterals, temporaries: this.temporaries, places: this.places,
            calls: this.calls, diagnostics: this.diagnostics };
    }

    /**
     * @brief 元位置付きの診断を追加する。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param message 元位置とともに記録する診断メッセージ。
     * @return 診断回復用のerror型。
     */
    private fail(node: AbstractSyntaxNode, message: string): FormalType {
        this.diagnostics.push({ node, charPos: node.charPos, message });
        return errorType;
    }

    /**
     * @brief 型の違いは明示変換を要求する。
     * @param actual 実際に得られた型。
     * @param expected 代入先・仮引数などが要求する型。
     * @param node 診断・操作の元位置を示す構文ノード。
     */
    private compatible(actual: FormalType, expected: FormalType, node: AbstractSyntaxNode): void {
        if (actual.kind !== "error" && expected.kind !== "error" && !sameFormalType(actual, expected)) {
            this.fail(node, "型が一致しません。数値の幅・符号の変更には明示変換を使ってください");
        }
    }

    /**
     * @brief 各式の一時値は一度だけ登録する。変数を読む場合でも、その変数と一時値の所有先を区別する。
     * @param term 解析・評価する元の式。
     * @param type この式の型と一時スロットへ登録する型。
     * @return 登録した式の型。
     */
    private remember(term: Term, type: FormalType): FormalType {
        this.types.set(term, type);
        if (!this.temporaries.has(term)) {
            this.temporaries.set(term, { id: this.temporaries.size, type, expression: term });
        }
        return type;
    }

    /**
     * @brief 引数と局所変数は別スコープ。可変大域値を関数から暗黙に利用しない。
     * @param signature 引数・戻り値・所有クラスを解決した関数署名。
     */
    private analyzeFunction(signature: FormalFunctionSignature): void {
        const fn = signature.declaration;
        const variables = new Map<string, FormalVariable>();
        for (const parameter of signature.parameters) {
            if (builtinNames.has(parameter.declaration.name)) {
                this.fail(parameter.declaration, "組込み操作の名前は引数に使えません");
            }
            variables.set(parameter.declaration.name, { name: parameter.declaration.name,
                declaration: parameter.declaration, type: parameter.type, scope: fn });
        }
        this.variables.set(fn, variables);
        this.block(fn.block, fn);
        if (signature.returnType.kind !== "none" && fallsThrough(fn.block)) {
            this.fail(fn, "値を返す関数の全ての正常終了経路にreturnが必要です");
        }
    }

    /**
     * @brief 元の文列の順序を保つ。
     * @param block ソース順に検査する文列。
     * @param scope 変数を解決する関数またはモジュール。
     */
    private block(block: BlockStatement, scope: Fn | Module): void {
        for (const statement of block.statements) {
            this.statement(statement, scope);
        }
    }

    /**
     * @brief 型付き宣言・代入・制御文の型を検査する。
     * @param statement 検査する代入・制御文などの構文木。
     * @param scope 変数を解決する関数またはモジュール。
     */
    private statement(statement: Statement, scope: Fn | Module): void {
        if (statement instanceof FormalStoreResolveStatement) {
            if (!this.storeEnabled) {
                this.fail(statement, "ストアの解決withは1-Dの解析入口を使用してください");
                return;
            }
            const store = targetType(this.expression(statement.store, scope));
            const target = store.kind === "store" ? store.target : this.fail(statement.store, "解決元にはStore[T]が必要です");
            this.compatible(this.expression(statement.handle, scope), { kind: "weakRef", target }, statement.handle);
            const variables = this.variables.get(scope)!;
            if (variables.has(statement.binding.name) || builtinNames.has(statement.binding.name)) {
                this.fail(statement.binding, "解決結果の別名は既存名・組込み名と重ねられません");
            }
            const type: FormalType = { kind: "resolution", target };
            const variable = { name: statement.binding.name, type, declaration: statement.binding, scope };
            variables.set(variable.name, variable);
            this.references.set(statement.binding, variable);
            this.remember(statement.binding, type);
            this.places.set(statement.binding, { root: variable, path: [], type });
            this.block(statement.block, scope);
        }
        else if (statement instanceof FormalBorrowWithStatement) {
            if (!this.borrowEnabled) {
                this.fail(statement, "借用withは1-Cの解析入口を使用してください");
                return;
            }
            const input = this.expression(statement.source, scope);
            const type: FormalType = { kind: statement.kind === "shared" ? "borrow" : "mutBorrow", target: targetType(input) };
            const variables = this.variables.get(scope)!;
            if (variables.has(statement.binding.name) || builtinNames.has(statement.binding.name)) {
                this.fail(statement.binding, "借用の別名は既存名・組込み名と重ねられません");
            }
            const variable = { name: statement.binding.name, type, declaration: statement.binding, scope };
            variables.set(variable.name, variable);
            this.references.set(statement.binding, variable);
            this.remember(statement.binding, type);
            this.places.set(statement.binding, { root: variable, path: [], type: type.target });
            this.block(statement.block, scope);
        }
        else if (statement instanceof TypedDeclarationStatement) {
            if (builtinNames.has(statement.name)) {
                this.fail(statement, "組込み操作の名前は変数に使えません");
            }
            const type = this.declarations.declarations.get(statement) ?? errorType;
            if (getFormalValueMode(type) === "borrowed") {
                this.fail(statement, "局所借用は型付き変数への保存ではなくwithで束縛してください");
            }
            const variables = this.variables.get(scope)!;
            if (variables.has(statement.name)) {
                this.fail(statement, "変数の型は最初の宣言・代入で一度だけ決めてください");
            }
            variables.set(statement.name, { name: statement.name, declaration: statement, type, scope });
            if (statement.value !== undefined) {
                this.compatible(this.expression(statement.value, scope, type), type, statement.value);
            }
        }
        else if (statement instanceof CallStatement) {
            const app = statement.app;
            if (app instanceof App && app.isAssignmentApp()) {
                const left = app.args[0];
                const variable = left instanceof RefVar ? this.variables.get(scope)!.get(left.name) : undefined;
                const fieldType = left instanceof App ? this.expression(left, scope) : undefined;
                const expected = variable?.type ?? fieldType;
                const actual = this.expression(app.args[1], scope, expected);
                if (left instanceof RefVar && variable === undefined) {
                    if (builtinNames.has(left.name)) {
                        this.fail(left, "組込み操作の名前は変数に使えません");
                    }
                    if (actual.kind === "none") {
                        this.fail(left, "Noneだけでは変数の型を決められません。Optionの注釈を付けてください");
                    }
                    this.variables.get(scope)!.set(left.name, { name: left.name, declaration: left, type: actual, scope });
                }
                const type = this.expression(left, scope);
                this.compatible(actual, type, app.args[1]);
                const place = this.places.get(left);
                if (place === undefined) {
                    this.fail(left, "代入先には変数・フィールド・要素を指定してください");
                }
                if (place?.root.type.kind === "borrow") {
                    this.fail(left, "読取り専用のBorrow経由では更新できません");
                }
                if (app.fncName !== "=" && (!numeric(type) || !numeric(actual))) {
                    this.fail(app, "複合代入は同じ型の数値に使用してください");
                }
                if (app.fncName === "/=" && type.kind === "scalar" && !type.name.startsWith("float")) {
                    this.fail(app, "整数への/=では結果の型が変わります。明示的な変換を使ってください");
                }
                if (["<<=", ">>=", "&=", "|=", "^="].includes(app.fncName) && type.kind === "scalar" && type.name.startsWith("float")) {
                    this.fail(app, "ビット演算の複合代入には整数が必要です");
                }
                this.remember(app, noneType);
            }
            else {
                this.expression(app, scope);
            }
        }
        else if (statement instanceof ReturnStatement) {
            const signature = scope instanceof Fn ? this.signatures.get(scope) : undefined;
            const expected = signature?.returnType ?? noneType;
            const actual = statement.value === undefined ? noneType : this.expression(statement.value, scope, expected);
            this.compatible(actual, expected, statement);
        }
        else if (statement instanceof IfStatement) {
            this.compatible(this.expression(statement.condition, scope), boolType, statement.condition);
            this.block(statement.ifBlock, scope);
            if (statement.elseIf !== undefined) {
                this.statement(statement.elseIf, scope);
            }
            if (statement.elseBlock !== undefined) {
                this.block(statement.elseBlock, scope);
            }
        }
        else if (statement instanceof WhileStatement) {
            this.compatible(this.expression(statement.condition, scope), boolType, statement.condition);
            this.block(statement.block, scope);
        }
    }

    /**
     * @brief リテラルには代入先・仮引数等の数値幅を伝える。
     * @param term 解析・評価する元の式。
     * @param scope 変数を解決する関数またはモジュール。
     * @param expected 代入先や仮引数などから求めた期待する型。省略時は文脈を指定しない。
     * @return 型解決した式の型。型が不正な場合はerror型。
     */
    private expression(term: Term, scope: Fn | Module, expected?: FormalType): FormalType {
        let type: FormalType = errorType;
        if (term instanceof ConstNum || (term instanceof App && term.fncName === "-" && term.args[0] instanceof ConstNum && term.args.length === 1)) {
            const literal = term instanceof ConstNum ? term : term.args[0] as ConstNum;
            if (/^[0-9]+$/.test(literal.text) && !(expected?.kind === "scalar" && expected.name.startsWith("float"))) {
                const integerType = expected?.kind === "scalar" && ["int", "int64", "uint8", "uint32", "uint64"].includes(expected.name)
                    ? expected as FormalIntegerType : intType;
                try {
                    this.integerLiterals.set(term, parseFormalIntegerLiteral(literal.text, integerType, term instanceof App));
                    type = integerType;
                }
                catch (error) {
                    type = this.fail(term, error instanceof Error ? error.message : String(error));
                }
            }
            else {
                type = expected?.kind === "scalar" && expected.name === "float64" ? expected : { kind: "scalar", name: "float" };
                const value = Number(literal.text) * (term instanceof App ? -1 : 1);
                if (!Number.isFinite(value) || (type.name === "float" && !Number.isFinite(Math.fround(value)))) {
                    type = this.fail(term, "浮動小数点リテラルが有限値の範囲を超えています");
                }
            }
        }
        else if (term instanceof Str) {
            type = { kind: "str" };
        }
        else if (term instanceof RefVar) {
            if (term.name === "True" || term.name === "False") {
                type = boolType;
            }
            else if (term.name === "None") {
                type = expected?.kind === "option" ? expected : noneType;
            }
            else {
                const variable = this.variables.get(scope)?.get(term.name);
                if (variable === undefined) {
                    type = this.fail(term, `変数が未定義です: ${term.name}`);
                }
                else {
                    this.references.set(term, variable);
                    type = variable.type;
                    this.places.set(term, { root: variable, path: [], type });
                }
            }
        }
        else if (term instanceof App) {
            if (term.fncName === "." || term.fncName === indexOpr) {
                type = this.access(term, scope);
            }
            else if (["+", "-", "*", "/", "//", "%", "**", "<<", ">>", "&", "|", "^", "~", "not", "and", "or", "<compare>"].includes(term.fncName)) {
                const inferred = term.args.find(argument => argument instanceof RefVar && this.variables.get(scope)?.has(argument.name));
                const known = inferred instanceof RefVar ? this.variables.get(scope)?.get(inferred.name)?.type : undefined;
                const context = (known === undefined ? undefined : targetType(known))
                    ?? (expected !== undefined && numeric(expected) ? expected : undefined);
                const identity = term.fncName === "<compare>" && term.comparisonOperators.some(operator => operator === "is" || operator === "is not");
                const argumentsTypes = term.args.map(argument => targetType(this.expression(argument, scope,
                    identity && argument instanceof RefVar && argument.name === "None" ? undefined : context)));
                const first = argumentsTypes[0] ?? errorType;
                for (const argument of argumentsTypes.slice(1)) {
                    if (!identity) {
                        this.compatible(argument, first, term);
                    }
                }
                if (["not", "and", "or"].includes(term.fncName)) {
                    this.compatible(first, boolType, term);
                    type = boolType;
                }
                else if (term.fncName === "<compare>") {
                    if (term.comparisonOperators.some(operator => ["in", "not in", "is", "is not"].includes(operator))) {
                        // Option・内部解決結果とNoneの存在確認だけを特別扱いする。
                        if (!term.comparisonOperators.every(operator => operator === "is" || operator === "is not")
                            || !term.args.some(argument => argument instanceof RefVar && argument.name === "None")
                            || !argumentsTypes.some(type => type.kind === "option" || type.kind === "resolution") || term.args.length !== 2) {
                            this.fail(term, "is/is notはOptionまたは解決結果とNoneの存在確認に使用できます");
                        }
                    }
                    else if (!numeric(first) && first.kind !== "str" && !(first.kind === "scalar" && first.name === "bool")) {
                        this.fail(term, "この型は通常の比較を提供しません。Optionはis Noneで検査してください");
                    }
                    type = boolType;
                }
                else if (first.kind === "str" && term.fncName === "+") {
                    type = first;
                    this.calls.set(term, { kind: "builtin", operation: "concat-string" });
                }
                else if (numeric(first)) {
                    type = term.fncName === "/" ? { kind: "scalar", name: first.kind === "scalar" && first.name === "float64" ? "float64" : "float" } : first;
                    if (["<<", ">>", "&", "|", "^", "~"].includes(term.fncName) && first.kind === "scalar" && first.name.startsWith("float")) {
                        this.fail(term, "ビット演算には整数が必要です");
                    }
                }
                else {
                    type = this.fail(term, "この型に演算を適用できません");
                }
            }
            else {
                type = this.call(term, scope, expected);
            }
        }
        return this.remember(term, type);
    }

    /**
     * @brief フィールド・要素のアクセス先を元の根へ結び付け、所有値の暗黙コピーを後段で検出できるようにする。
     * @param app 解析・評価する演算または呼出しの構文木。
     * @param scope 対象や添字の変数を解決する関数またはモジュール。
     * @return フィールドまたは要素の型。不正なアクセスではerror型。
     */
    private access(app: App, scope: Fn | Module): FormalType {
        const base = app.args[0];
        const baseType = targetType(this.expression(base, scope));
        let type: FormalType = errorType;
        const parent = this.places.get(base) ?? { root: this.temporaries.get(base)!, path: [], type: baseType };
        if (app.fncName === "." && app.args[1] instanceof RefVar) {
            const name = app.args[1].name;
            if (baseType.kind === "class") {
                type = this.declarations.classes.get(baseType.declaration.name)?.fields.get(name)?.type
                    ?? this.fail(app, `フィールドが未定義です: ${name}`);
            }
            else if ((baseType.kind === "option" || baseType.kind === "resolution") && name === "value") {
                type = baseType.target;
            }
            else {
                type = this.fail(app, `この型にフィールドはありません: ${name}`);
            }
            this.places.set(app, { root: parent.root, path: [...parent.path, { kind: "field", name }], type });
        }
        else if (app.fncName === indexOpr) {
            if (app.args.length !== 2 || (baseType.kind !== "list" && baseType.kind !== "bytes")) {
                return this.fail(app, "添字はlist/bytesの一つの整数添字に対応しています");
            }
            const indexType = this.expression(app.args[1], scope);
            if (indexType.kind !== "scalar" || !["int", "int64", "uint8", "uint32", "uint64"].includes(indexType.name)) {
                this.fail(app.args[1], "添字には整数が必要です");
            }
            type = baseType.kind === "list" ? baseType.target : { kind: "scalar", name: "uint8" };
            this.places.set(app, { root: parent.root, path: [...parent.path, { kind: "item", index: app.args[1] }], type });
        }
        return type;
    }

    /**
     * @brief 呼出し先を静的に決める。型注釈だけの名前を実行時の一般オブジェクトにはしない。
     * @param app 解析・評価する演算または呼出しの構文木。
     * @param scope 実引数の変数を解決する関数またはモジュール。
     * @param expected 代入先や仮引数などから求めた期待する型。省略時は文脈を指定しない。
     * @return 呼出し先の戻り値型または構築するクラス型。不正な呼出しではerror型。
     */
    private call(app: App, scope: Fn | Module, expected?: FormalType): FormalType {
        if (this.variables.get(scope)?.has(app.fncName)) {
            return this.fail(app, "変数の値を関数として呼び出すことはできません");
        }
        if (app.fncName === "()" && app.args[0] instanceof App && app.args[0].fncName === ".") {
            const member = app.args[0];
            const receiver = member.args[0];
            const receiverType = targetType(this.expression(receiver, scope));
            const name = member.args[1] instanceof RefVar ? member.args[1].name : "";
            if (name === "__init__") {
                return this.fail(app, "__init__はクラスの生成時だけ実行できます");
            }
            if (receiverType.kind === "class") {
                const signature = this.declarations.classes.get(receiverType.declaration.name)?.methods.get(name);
                if (signature !== undefined) {
                    const self = signature.parameters[0]?.type;
                    if (self?.kind === "mutBorrow" && this.types.get(receiver)?.kind === "borrow") {
                        this.fail(receiver, "Borrowから更新メソッドを呼び出せません");
                    }
                    this.calls.set(app, { kind: "function", signature });
                    this.arguments(app, app.args.slice(1), signature.parameters.slice(1), scope);
                    return signature.returnType;
                }
            }
            return this.resolveBuiltin(app, scope, expected, { receiver, type: receiverType, name });
        }
        const signature = this.declarations.functions.get(app.fncName);
        if (signature !== undefined) {
            this.calls.set(app, { kind: "function", signature });
            this.arguments(app, app.args, signature.parameters, scope);
            return signature.returnType;
        }
        const owner = this.declarations.classes.get(app.fncName);
        if (owner !== undefined) {
            this.calls.set(app, { kind: "constructor", signature: owner });
            this.arguments(app, app.args, owner.methods.get("__init__")?.parameters.slice(1) ?? [], scope);
            return { kind: "class", declaration: owner.declaration };
        }
        return this.resolveBuiltin(app, scope, expected);
    }

    /**
     * @brief キーワードでも式の評価順は元の順とし、宣言の仮引数へ対応付ける。
     * @param app 解析・評価する演算または呼出しの構文木。
     * @param args ソースに記載した順の実引数。
     * @param parameters 呼出し先の宣言順の仮引数名と型。
     * @param scope 実引数を型解決する関数またはモジュール。
     */
    private arguments(app: App, args: readonly Term[], parameters: readonly { declaration: { name: string }; type: FormalType }[], scope: Fn | Module): void {
        const used = new Set<number>();
        for (const [index, argument] of args.entries()) {
            const position = argument instanceof KeywordArgument ? parameters.findIndex(parameter => parameter.declaration.name === argument.name) : index;
            const parameter = parameters[position];
            const value = argument instanceof KeywordArgument ? argument.value : argument;
            if (parameter === undefined || used.has(position)) {
                this.fail(argument, "引数名・個数・重複を確認してください");
                this.expression(value, scope);
            }
            else {
                used.add(position);
                this.compatible(this.expression(value, scope, parameter.type), parameter.type, value);
            }
        }
        if (used.size !== parameters.length) {
            this.fail(app, "必要な引数が不足しています");
        }
    }

    /**
     * @brief 組込みは静的な名前と型で解決する。整数バイナリAPIは(data, offset, 型名, order[, value])。
     * orderは"little"/"big"リテラル、list/Optionの生成は型付きの文脈を要求する。
     * @param app 解析・評価する演算または呼出しの構文木。
     * @param scope 組込み操作の引数を型解決する関数またはモジュール。
     * @param expected 代入先や仮引数などから求めた期待する型。省略時は文脈を指定しない。
     * @param member メソッドの呼出し元・対象型・名前。通常の関数呼出しでは省略する。
     * @return 組込み操作の結果型。未対応・不正な呼出しではerror型。
     */
    private resolveBuiltin(app: App, scope: Fn | Module, expected?: FormalType,
        member?: { receiver: Term; type: FormalType; name: string }): FormalType {
        const args = member === undefined ? app.args : app.args.slice(1);
        const name = member?.name ?? app.fncName;
        /**
         * @brief 位置引数を指定した型の文脈で解決し、不足していれば診断する。
         * @param index 組込み操作の位置引数番号。
         * @param context 引数のリテラル等へ伝える型の文脈。省略時は推論する。
         * @return 型解決した位置引数の型。不足時は診断を追加してerror型。
         */
        const argument = (index: number, context?: FormalType): FormalType => args[index] === undefined
            ? this.fail(app, "組込み操作の引数が不足しています") : this.expression(args[index], scope, context);
        /**
         * @brief 組込み操作の位置引数の個数と、キーワード引数がないことを検査する。
         * @param n 必要な位置引数の個数。
         */
        const count = (n: number): void => {
            if (args.length !== n || args.some(value => value instanceof KeywordArgument)) {
                this.fail(app, `この組込み操作には位置引数が${n}個必要です`);
            }
        };
        let operation: FormalBuiltinOperation;
        let type: FormalType = errorType;
        if (member === undefined && name === "Store" && this.storeEnabled) {
            count(0);
            type = expected?.kind === "store" ? expected : this.fail(app, "Store()にはStore[T]の型注釈が必要です");
            operation = "new-store";
        }
        else if (member !== undefined && member.type.kind === "store" && this.storeEnabled
            && ["insert", "take", "remove"].includes(name)) {
            count(1);
            if (name === "insert") {
                this.compatible(argument(0, member.type.target), member.type.target, app);
            }
            else {
                this.compatible(argument(0), { kind: "weakRef", target: member.type.target }, app);
            }
            type = name === "insert" ? { kind: "weakRef", target: member.type.target }
                : name === "take" ? { kind: "option", target: member.type.target } : boolType;
            operation = name === "insert" ? "store-insert" : name === "take" ? "store-take" : "store-remove";
        }
        else if (member !== undefined && member.type.kind === "resolution" && name === "is_some" && this.storeEnabled) {
            count(0);
            type = boolType;
            operation = "store-is-some";
        }
        else if (member !== undefined && member.type.kind === "store" && ["resolve", "resolve_mut"].includes(name)) {
            return this.fail(app, "ストアの解決はwith store.resolve(handle) as candidate等の専用withで使用してください");
        }
        else if (member === undefined && name === "weak_ref" && this.storeEnabled) {
            count(1);
            type = { kind: "weakRef", target: targetType(argument(0)) };
            operation = "store-weak-ref";
        }
        else if (member === undefined && ["borrow", "borrow_mut"].includes(name) && this.borrowEnabled) {
            count(1);
            const input = argument(0);
            if (input.kind === "resolution") {
                this.fail(app, "解決結果そのものは借用できません。存在確認後のvalueを使ってください");
            }
            type = { kind: name === "borrow" ? "borrow" : "mutBorrow", target: targetType(input) };
            if (name === "borrow_mut" && input.kind === "borrow") {
                this.fail(app, "BorrowをMutBorrowへ昇格できません");
            }
            operation = name === "borrow" ? "borrow" : "borrow-mut";
        }
        else if (member === undefined && ["move", "clone", "drop"].includes(name)) {
            count(1);
            type = argument(0, expected);
            if (name === "clone" && this.borrowEnabled && (type.kind === "borrow" || type.kind === "mutBorrow")) {
                type = type.target;
                const place = this.places.get(args[0]);
                if (place !== undefined) {
                    this.places.set(args[0], { ...place, type });
                }
            }
            operation = name as "move" | "clone" | "drop";
            if (name === "drop") {
                type = noneType;
            }
        }
        else if (member === undefined && name === "replace") {
            count(2);
            type = argument(0);
            if (this.borrowEnabled && type.kind === "mutBorrow") {
                type = type.target;
                const place = this.places.get(args[0]);
                if (place !== undefined) {
                    this.places.set(args[0], { ...place, type });
                }
            }
            const target = this.places.get(args[0]);
            if (target === undefined || target.root.type.kind === "borrow" || getFormalValueMode(target.type) === "borrowed") {
                this.fail(app, "replaceの対象には更新可能な変数・フィールド・要素が必要です");
            }
            this.compatible(argument(1, type), type, app);
            operation = "replace";
        }
        else if (member === undefined && ["int", "int64", "uint8", "uint32", "uint64", "float", "float64", "bool"].includes(name)) {
            count(1);
            type = { kind: "scalar", name: name as "int" };
            const input = argument(0, type);
            if (name === "bool" ? input.kind !== "scalar" || input.name !== "bool" : !numeric(input)) {
                this.fail(app, "数値の明示変換にboolや所有値は使用できません");
            }
            operation = "convert-number";
        }
        else if (member === undefined && ["len", "byte_length"].includes(name)) {
            count(1);
            const input = targetType(argument(0));
            if (!["str", "bytes", ...(name === "len" ? ["list"] : [])].includes(input.kind)) {
                this.fail(app, "長さを取得できない型です");
            }
            type = intType;
            operation = name === "len" ? "len" : "byte-length";
        }
        else if (member === undefined && ["bytes", "list", "Option", "some", "str"].includes(name)) {
            if (name === "bytes") {
                count(1);
                this.compatible(argument(0, intType), intType, app);
                type = { kind: "bytes" };
                operation = "new-bytes";
            }
            else if (name === "str") {
                count(0);
                type = { kind: "str" };
                operation = "new-string";
            }
            else if (name === "some") {
                count(1);
                type = { kind: "option", target: argument(0, expected?.kind === "option" ? expected.target : undefined) };
                operation = "new-option";
            }
            else {
                count(0);
                if (expected?.kind !== (name === "list" ? "list" : "option")) {
                    this.fail(app, "空のlist/Optionには要素型を示す型注釈が必要です");
                }
                type = expected ?? errorType;
                operation = name === "list" ? "new-list" : "new-option";
            }
        }
        else if (member !== undefined && member.type.kind === "list" && ["append", "pop"].includes(name)) {
            count(name === "append" ? 1 : 0);
            if (name === "append") {
                this.compatible(argument(0, member.type.target), member.type.target, app);
            }
            type = name === "append" ? noneType : member.type.target;
            operation = name === "append" ? "list-append" : "list-pop";
        }
        else if (member !== undefined && member.type.kind === "option" && ["is_some", "take", "take_some"].includes(name)) {
            count(0);
            type = name === "is_some" ? boolType : name === "take" ? member.type : member.type.target;
            operation = name === "is_some" ? "option-is-some" : name === "take" ? "option-take" : "option-take-some";
        }
        else if (member !== undefined && ((member.type.kind === "str" && name === "encode") || (member.type.kind === "bytes" && name === "decode"))) {
            count(0);
            type = member.type.kind === "str" ? { kind: "bytes" } : { kind: "str" };
            operation = member.type.kind === "str" ? "encode-utf8" : "decode-utf8";
        }
        else if (member !== undefined && member.type.kind === "bytes" && name === "resize") {
            count(1);
            this.compatible(argument(0, intType), intType, app);
            type = noneType;
            operation = "resize-bytes";
        }
        else if (member === undefined && name === "copy_bytes") {
            count(5);
            this.compatible(targetType(argument(0)), { kind: "bytes" }, app);
            this.compatible(targetType(argument(2)), { kind: "bytes" }, app);
            for (const index of [1, 3, 4]) {
                this.compatible(argument(index, intType), intType, app);
            }
            type = noneType;
            operation = "copy-bytes";
        }
        else if (member === undefined && ["read_integer", "write_integer"].includes(name)) {
            const writing = name === "write_integer";
            count(writing ? 5 : 4);
            this.compatible(targetType(argument(0)), { kind: "bytes" }, app);
            this.compatible(argument(1, intType), intType, app);
            const typeName = args[2] instanceof RefVar ? args[2].name : "";
            const valid = ["int", "int64", "uint8", "uint32", "uint64"].includes(typeName);
            const integerType: FormalType = valid ? { kind: "scalar", name: typeName as "int" } : this.fail(app, "固定長整数の型名が必要です");
            if (!(args[3] instanceof Str) || !["little", "big"].includes(args[3].text)) {
                this.fail(app, "バイト順はlittleまたはbigの文字列リテラルにしてください");
            }
            // 型名とバイト順は静的な指定であり、実行時の値として評価しない。
            if (writing) {
                this.compatible(argument(4, integerType), integerType, app);
            }
            type = writing ? noneType : integerType;
            operation = writing ? "write-integer" : "read-integer";
        }
        else {
            for (const value of args) {
                this.expression(value instanceof KeywordArgument ? value.value : value, scope);
            }
            return this.fail(app, `1-Bで未対応または未定義の呼出しです: ${name}`);
        }
        this.calls.set(app, { kind: "builtin", operation });
        if (member !== undefined && ["list-append", "list-pop", "option-take", "option-take-some", "resize-bytes"].includes(operation)
            && this.types.get(member.receiver)?.kind === "borrow") {
            this.fail(member.receiver, "Borrow経由でコンテナを更新できません");
        }
        return type;
    }
}

/**
 * @brief 1-Aの結果から本体の型を解析する。
 * @param declarations 1-Aで解決した宣言・クラス・関数署名と診断。
 * @return 式の型・名前・格納先・一時値・呼出し先と診断を保持する本体解析結果。
 */
export function analyzeFormalBodies(declarations: FormalDeclarationAnalysis): FormalBodyAnalysis {
    return new FormalBodyAnalyzer(declarations).analyze();
}
