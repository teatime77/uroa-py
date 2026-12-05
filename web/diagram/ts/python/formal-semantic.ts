/**
 * formalプロファイルの型注釈・変数宣言・クラスと関数の署名を解析する。
 * parser.ts/syntax.tsの木を読み、通常VMの意味解析・機器API・コード生成とは独立した結果を返す。
 */
import {
    AbstractSyntaxNode, App, BlockStatement, ClassDefinition, Fn, ForStatement, GlobalStatement,
    Module, RefVar, Statement, TypeExpression, TypedDeclarationStatement, Variable
} from "./syntax.js";
import { parsePython } from "./parser.js";
import type { PythonDiagnostic } from "./semantic.js";

/**
 * formalで注釈として識別する型。VMのスロット型・機器APIのclassIdとは共有しない。
 * scalarのint/floatは既存のint32/float32相当。1-Aでは演算や領域確保を実装しない。
 * errorは診断回復用で、実行時の例外やユーザーが注釈に書ける型ではない。
 */
export type FormalType =
    | {
        /** 幅と符号の決まったスカラー型。 */
        kind: "scalar";
        /** boolは整数と区別し、64bit型も注釈上で区別する。 */
        name: "bool" | "int" | "int64" | "uint8" | "uint32" | "uint64" | "float" | "float64";
    }
    | { /** 所有するバッファ、値なし型、診断回復用の型。 */ kind: "str" | "bytes" | "none" | "error" }
    | {
        /** ユーザークラスの所有型。 */
        kind: "class";
        /** 型名を解決したクラス宣言。フィールドとメソッドは別表へ保持する。 */
        declaration: ClassDefinition;
    }
    | {
        /**
         * 一つの要素型または参照先型を持つ組込み型。Storeはスロット列と要素を単一所有する。
         */
        kind: "list" | "option" | "borrow" | "mutBorrow" | "weakRef" | "objectId" | "store";
        /** 解決済みの要素型または参照先型。 */
        target: FormalType;
    }
    | {
        /**
         * 解決withでだけ作る内部値。型注釈・所有コンテナ・返却には公開しない。
         */
        kind: "resolution";
        /**
         * 存在確認後に借用できる型。
         */
        target: FormalType;
    };

/** 借用を置ける位置と、所有するコンテナ内部の格納を区別する。 */
export type FormalTypeUse = "parameter" | "return" | "local" | "field" | "global";

/** 注釈から確定した、宣言順の仮引数。 */
export interface FormalParameterSignature {
    /** 名前と注釈の元位置を持つ仮引数。 */
    declaration: Variable;
    /** 解決済みの型。不正な場合はerror。 */
    type: FormalType;
}

/** 呼出し側の型推論に依存せず、宣言から決めた関数署名。 */
export interface FormalFunctionSignature {
    /** 元の関数またはメソッド。 */
    declaration: Fn;
    /** 通常関数・メソッド・構築中の__init__の区別。 */
    kind: "function" | "method" | "constructor";
    /** メソッドの所有クラス。通常関数ではundefined。 */
    owner: ClassDefinition | undefined;
    /** selfを含む仮引数。構築中のselfは所有クラスから型を決められる。 */
    parameters: readonly FormalParameterSignature[];
    /** 明示した戻り値型。__init__だけは注釈省略時もNone。借用の返却は禁止。 */
    returnType: FormalType;
}

/** 固定フィールドの宣言と型。初期化の全経路検査は後続の1-Bが担当する。 */
export interface FormalFieldSignature {
    /** クラス直下の型付きフィールド宣言。 */
    declaration: TypedDeclarationStatement;
    /** 借用を含まないフィールド型。 */
    type: FormalType;
}

/** クラスの固定フィールドとメソッドの署名。 */
export interface FormalClassSignature {
    /** 元のクラス宣言。 */
    declaration: ClassDefinition;
    /** 宣言順を保つフィールド名から署名への表。 */
    fields: ReadonlyMap<string, FormalFieldSignature>;
    /** メソッド名から署名への表。__init__も含める。 */
    methods: ReadonlyMap<string, FormalFunctionSignature>;
}

/**
 * 1-Aの宣言解析結果。diagnosticsが空でも本体の型検査・所有権検査は未実施。
 * parser.tsはformalの構文木を作り、本処理が型注釈と署名だけを解決する。
 * semantic.tsの通常VM解析とbytecode.tsの生成器はformalの木を拒否する。
 * 1-B以降の検査が揃うまで実行可能とはせず、PythonAnalysisとも互換にしない。
 */
export interface FormalDeclarationAnalysis {
    /** Formal用の制限プロファイル。 */
    profile: "formal";
    /** 型注釈・宣言解析だけが済んだ段階。 */
    phase: "declarations";
    /** 変更せずに保持する、元ソース・元位置・親参照付きの木。 */
    module: Module;
    /** クラス名から署名への対応。 */
    classes: ReadonlyMap<string, FormalClassSignature>;
    /** 通常関数名から署名への対応。メソッドはclasses側に保持する。 */
    functions: ReadonlyMap<string, FormalFunctionSignature>;
    /** 型付き変数・フィールドの宣言に書かれた型。 */
    declarations: ReadonlyMap<TypedDeclarationStatement, FormalType>;
    /** 型引数も含む、型注釈ノードから型への対応。 */
    types: ReadonlyMap<TypeExpression, FormalType>;
    /** 未知の型・型引数・重複・注釈欠落・禁止位置・未対応構文等の診断。 */
    diagnostics: readonly PythonDiagnostic[];
}

/** 型引数を持たない組込みの型名。実行時APIの登録表ではない。 */
const simpleTypes = new Map<string, FormalType>([
    ["bool", { kind: "scalar", name: "bool" }],
    ["int", { kind: "scalar", name: "int" }],
    ["int64", { kind: "scalar", name: "int64" }],
    ["uint8", { kind: "scalar", name: "uint8" }],
    ["uint32", { kind: "scalar", name: "uint32" }],
    ["uint64", { kind: "scalar", name: "uint64" }],
    ["float", { kind: "scalar", name: "float" }],
    ["float64", { kind: "scalar", name: "float64" }],
    ["str", { kind: "str" }],
    ["bytes", { kind: "bytes" }],
    ["None", { kind: "none" }]
]);

/** 型引数を一つ持つ組込み型。WeakRefとObjectIDは別の型として保持する。 */
const genericTypes = new Map<string, "list" | "option" | "borrow" | "mutBorrow" | "weakRef" | "objectId" | "store">([
    ["list", "list"], ["Option", "option"], ["Borrow", "borrow"],
    ["MutBorrow", "mutBorrow"], ["WeakRef", "weakRef"], ["ObjectID", "objectId"], ["Store", "store"]
]);

/** formalでは提供しない動的なコード読込み・実行の名前。 */
const dynamicNames = new Set(["eval", "exec", "__import__"]);

/**
 * formalの宣言を収集し、型注釈と明示した署名を解決する。
 * クラス名を先に集めて前方参照を許し、構文木と他の解析状態は変更しない。
 * 所有権のフロー検査・ストア・effects・Rust生成は後続段階の責任。
 */
export class FormalDeclarationResolver {
    /** 型名から元のクラスへの対応。署名解決より先に収集する。 */
    private readonly classDeclarations = new Map<string, ClassDefinition>();
    /** 解決済みのクラス署名。 */
    private readonly classes = new Map<string, FormalClassSignature>();
    /** 解決済みの通常関数署名。 */
    private readonly functions = new Map<string, FormalFunctionSignature>();
    /** モジュール直下の宣言名の重複検査。 */
    private readonly moduleNames = new Map<string, AbstractSyntaxNode>();
    /** 型付き宣言に書かれた型。 */
    private readonly declarations = new Map<TypedDeclarationStatement, FormalType>();
    /** 型引数を含む注釈ノードの解決結果。 */
    private readonly types = new Map<TypeExpression, FormalType>();
    /** 元位置付きの意味診断。 */
    private readonly diagnostics: PythonDiagnostic[] = [];

    /**
     * @brief formalとして解析された木だけを受け取る。
     * @param module parsePython(text, { profile: "formal" })の結果。
     * @throws {Error} standardの木が渡された場合。
     *
     */
    constructor(private readonly module: Module) {
        if (module.profile !== "formal") {
            throw new Error("Formal用の宣言解析にはformalプロファイルの構文木が必要です");
        }
    }

    /**
     * @brief 宣言名、型注釈、署名と未対応構文を調べる。関数本体の式の型は確定しない。
     * @return 診断を含む宣言解析結果。診断なしでもコード生成はできない。
     *
     */
    resolve(): FormalDeclarationAnalysis {
        this.collectDeclarations();
        for (const [name, declaration] of this.classDeclarations) {
            this.classes.set(name, this.resolveClassSignature(declaration));
        }
        for (const statement of this.module.block.statements) {
            if (statement instanceof Fn && this.moduleNames.get(statement.name) === statement) {
                this.functions.set(statement.name, this.resolveFunctionSignature(statement));
            }
        }
        this.checkSupportedSyntax(this.module);
        this.diagnostics.sort((left, right) => left.charPos - right.charPos);
        return { profile: "formal", phase: "declarations", module: this.module,
            classes: this.classes, functions: this.functions, declarations: this.declarations,
            types: this.types, diagnostics: this.diagnostics };
    }

    /**
     * @brief 同じノード・説明の重複を除いて診断を追加し、依存先へerror型を返す。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param message 元位置とともに記録する診断メッセージ。
     * @return 依存する型解決を続けるためのerror型。
     */
    private fail(node: AbstractSyntaxNode, message: string): FormalType {
        if (!this.diagnostics.some(diagnostic => diagnostic.node === node && diagnostic.message === message)) {
            this.diagnostics.push({ charPos: node.charPos, message, node });
        }
        return { kind: "error" };
    }

    /**
     * @brief 型名の隠蔽と同じスコープの重複宣言を診断する。再代入の検査とは分ける。
     * @param name 宣言する名前。
     * @param node 診断・操作の元位置を示す構文ノード。
     * @param names 同じスコープで既に宣言された名前と元ノードの表。
     * @return 組込み名の隠蔽・他の宣言との重複がなく、登録できればtrue。
     */
    private declareName(name: string, node: AbstractSyntaxNode, names: Map<string, AbstractSyntaxNode>): boolean {
        if (simpleTypes.has(name) || genericTypes.has(name) || dynamicNames.has(name)) {
            this.fail(node, `組込みの型・禁止機能の名前は宣言に使えません: ${name}`);
            return false;
        }
        if (names.has(name) && names.get(name) !== node) {
            this.fail(node, `宣言名が重複しています: ${name}`);
            return false;
        }
        names.set(name, node);
        return true;
    }

    /**
     * @brief モジュール直下のクラス・関数・型付き変数名を集め、型名の前方参照に備える。
     */
    private collectDeclarations(): void {
        for (const statement of this.module.block.statements) {
            if (statement instanceof ClassDefinition || statement instanceof Fn || statement instanceof TypedDeclarationStatement) {
                if (this.declareName(statement.name, statement, this.moduleNames) && statement instanceof ClassDefinition) {
                    this.classDeclarations.set(statement.name, statement);
                }
            }
        }
    }

    /**
     * @brief 型名・型引数・借用の使用位置を解決する。値の式やVMの領域には変換しない。
     * 所有コンテナや長寿命参照の型引数へ借用を埋め込むことも禁止する。
     * @param annotation 元位置付きの注釈ノード。
     * @param use 借用が許される引数・局所変数か、保持・返却先かの区別。
     *
     * @return 解決した型。不正な注釈ではerror型。
     */
    private resolveType(annotation: TypeExpression, use: FormalTypeUse): FormalType {
        const cached = this.types.get(annotation);
        if (cached !== undefined) {
            return cached;
        }
        const argumentsTypes = annotation.typeArguments.map(argument => this.resolveType(argument, "field"));
        const simple = simpleTypes.get(annotation.name);
        const generic = genericTypes.get(annotation.name);
        const owner = this.classDeclarations.get(annotation.name);
        let type: FormalType;
        if (generic !== undefined) {
            if (argumentsTypes.length !== 1) {
                type = this.fail(annotation, `${annotation.name}の型引数は一つ必要です`);
            }
            else if ((generic === "borrow" || generic === "mutBorrow") && use !== "parameter" && use !== "local") {
                type = this.fail(annotation, "Borrow・MutBorrowは引数または局所変数だけに使えます。格納・返却はできません");
            }
            else {
                type = { kind: generic, target: argumentsTypes[0] };
            }
        }
        else if ((simple !== undefined || owner !== undefined) && argumentsTypes.length !== 0) {
            type = this.fail(annotation, `${annotation.name}は型引数を受け取りません`);
        }
        else if (simple !== undefined) {
            type = simple;
        }
        else if (owner !== undefined) {
            type = { kind: "class", declaration: owner };
        }
        else {
            type = this.fail(annotation, `未対応または未定義の型です: ${annotation.name}`);
        }
        this.types.set(annotation, type);
        return type;
    }

    /**
     * @brief 明示した引数と戻り値を解決し、同じ関数内の型付き局所宣言も集める。
     * __init__の先頭selfは構築中の所有クラス型、通常メソッドのselfは同じクラスの借用型とする。
     * __init__の戻り値だけは省略時None。その他の引数・戻り値の省略は診断する。
     * @param fn 署名を解決する関数またはメソッド。
     * @param owner メソッドを所有するクラス。通常の関数では省略する。
     * @return 引数・戻り値・所有クラスを解決した署名。
     */
    private resolveFunctionSignature(fn: Fn, owner?: ClassDefinition): FormalFunctionSignature {
        const constructor = owner !== undefined && fn.name === "__init__";
        const names = new Map<string, AbstractSyntaxNode>();
        const parameters = fn.args.map((parameter, index): FormalParameterSignature => {
            this.declareName(parameter.name, parameter, names);
            const self = owner !== undefined && index === 0;
            let type: FormalType;
            if (parameter.annotation !== undefined) {
                type = this.resolveType(parameter.annotation, "parameter");
            }
            else if (owner !== undefined && self && constructor) {
                type = { kind: "class", declaration: owner };
            }
            else {
                type = this.fail(parameter, `引数の型注釈が必要です: ${parameter.name}`);
            }
            if (self) {
                if (parameter.name !== "self") {
                    this.fail(parameter, "メソッドの先頭引数はselfにしてください");
                }
                const target = type.kind === "borrow" || type.kind === "mutBorrow" ? type.target : type;
                if (type.kind !== "error" && (target.kind !== "class" || target.declaration !== owner
                    || (constructor ? type.kind !== "class" : type.kind !== "borrow" && type.kind !== "mutBorrow"))) {
                    this.fail(parameter, constructor ? "構築中のselfは所有クラスの型にしてください"
                        : "selfには所有クラスのBorrowまたはMutBorrowを指定してください");
                }
            }
            return { declaration: parameter, type };
        });
        if (owner !== undefined && fn.args.length === 0) {
            this.fail(fn, "メソッドには先頭引数selfが必要です");
        }
        let returnType: FormalType;
        if (fn.returnAnnotation !== undefined) {
            returnType = this.resolveType(fn.returnAnnotation, "return");
        }
        else if (constructor) {
            returnType = { kind: "none" };
        }
        else {
            returnType = this.fail(fn, `戻り値の型注釈が必要です: ${fn.name}`);
        }
        if (constructor && returnType.kind !== "none" && returnType.kind !== "error") {
            this.fail(fn.returnAnnotation ?? fn, "__init__の戻り値はNoneにしてください");
        }
        const nodes: AbstractSyntaxNode[] = [];
        fn.block.getAll(nodes);
        for (const node of nodes) {
            if (node instanceof TypedDeclarationStatement && node.ancestors().find(ancestor => ancestor instanceof Fn) === fn) {
                this.declareName(node.name, node, names);
                this.declarations.set(node, this.resolveType(node.annotation, "local"));
            }
        }
        return { declaration: fn, kind: owner === undefined ? "function" : constructor ? "constructor" : "method",
            owner, parameters, returnType };
    }

    /**
     * @brief 固定フィールドとメソッドだけを収集し、同名のフィールド・メソッドも重複として診断する。
     * @param declaration 固定フィールドとメソッドを持つクラス宣言。
     * @return 宣言順の固定フィールドとメソッド署名を持つクラスの解析結果。
     */
    private resolveClassSignature(declaration: ClassDefinition): FormalClassSignature {
        const fields = new Map<string, FormalFieldSignature>();
        const methods = new Map<string, FormalFunctionSignature>();
        const names = new Map<string, AbstractSyntaxNode>();
        for (const statement of declaration.block.statements) {
            if (statement instanceof TypedDeclarationStatement) {
                const type = this.resolveType(statement.annotation, "field");
                this.declarations.set(statement, type);
                if (this.declareName(statement.name, statement, names)) {
                    fields.set(statement.name, { declaration: statement, type });
                }
                if (statement.value !== undefined) {
                    this.fail(statement, "フィールドの初期値はクラス直下ではなく__init__で代入してください");
                }
            }
            else if (statement instanceof Fn) {
                const signature = this.resolveFunctionSignature(statement, declaration);
                if (this.declareName(statement.name, statement, names)) {
                    methods.set(statement.name, signature);
                }
            }
            else if (statement.keyword !== "pass") {
                this.fail(statement, "クラス直下には型付きフィールド宣言とメソッドを置いてください");
            }
        }
        return { declaration, fields, methods };
    }

    /**
     * @brief 解析できた構文でもformalで未対応のものを診断し、黙って読み飛ばさない。
     * ここでの本体走査は構文の許可と型付き宣言の収集だけで、式の型や名前の束縛は検査しない。
     * @param node 診断・操作の元位置を示す構文ノード。
     */
    private checkSupportedSyntax(node: AbstractSyntaxNode): void {
        if (node instanceof TypeExpression) {
            return;
        }
        if (node instanceof ClassDefinition && node.remote) {
            this.fail(node, "formalではRemote指定・クラス継承は未対応です");
        }
        if (node instanceof Fn) {
            const container = node.parent?.parent;
            if (container !== this.module && !(container instanceof ClassDefinition)) {
                this.fail(node, "formalでは入れ子の関数定義は未対応です");
            }
            if (node.asynchronous || node.decorators.length !== 0) {
                this.fail(node, "formalではasync・デコレーターは未対応です");
            }
            if (container instanceof ClassDefinition && node.name.startsWith("__") && node.name !== "__init__") {
                this.fail(node, "formalでは__init__以外の特殊メソッドは未対応です");
            }
        }
        if (node instanceof TypedDeclarationStatement && !this.declarations.has(node)) {
            const local = node.ancestors().some(ancestor => ancestor instanceof Fn);
            if (!local) {
                this.declareName(node.name, node, this.moduleNames);
            }
            this.declarations.set(node, this.resolveType(node.annotation, local ? "local" : "global"));
        }
        if (node instanceof ForStatement) {
            this.fail(node, "formalのfor実行は1-Eで対応します。現在は未対応です");
        }
        if (node instanceof GlobalStatement) {
            this.fail(node, "formalではglobalによる共有可変状態の参照は許可しません");
        }
        if (node instanceof Statement && node.keyword === "import") {
            this.fail(node, "formalの静的importは1-Fで対応します。現在は未対応です");
        }
        if (node instanceof RefVar && dynamicNames.has(node.name)) {
            this.fail(node, `formalでは動的なコード実行・読込みを許可しません: ${node.name}`);
        }
        const memberCall = node instanceof App && node.fncName === "()" && node.args[0] instanceof App && node.args[0].fncName === ".";
        if (node instanceof App && (["[]", ",", "<generator>"].includes(node.fncName) || node.fncName === "()" && !memberCall)) {
            this.fail(node, "formalではリスト・タプル・内包表記の構文と動的な関数呼出しは未対応です");
        }
        for (const child of node.children) {
            this.checkSupportedSyntax(child);
        }
    }
}

/**
 * @brief formalの構文木から署名・型付き宣言だけを同期で解決する。
 * DOM、機器API、外部モジュール読込み、バイトコード生成には接続しない。
 * @param module formalプロファイルの構文木。
 * @return 1-Aの宣言解析結果。意味エラーはdiagnosticsに蓄積する。
 *
 */
export function resolveFormalDeclarations(module: Module): FormalDeclarationAnalysis {
    return new FormalDeclarationResolver(module).resolve();
}

/**
 * @brief formalとして構文解析し、1-Aの型・宣言・署名を解析する、ブラウザーとNode.js共通の入口。
 * @param text 自作Pythonのソース。
 * @return 宣言解析結果。module.toString()で型注釈を含むソースを再生成できる。
 * @throws {SyntaxError} 構文不正の場合。意味エラーはdiagnosticsに返す。
 *
 */
export function analyzeFormalDeclarations(text: string): FormalDeclarationAnalysis {
    return resolveFormalDeclarations(parsePython(text, { profile: "formal" }));
}
