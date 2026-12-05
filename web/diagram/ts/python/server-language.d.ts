/**
 * アプリサーバー向けPythonの第1段階1-Aで必要な宣言をまとめる。
 * syntax.ts・parser.ts・semantic.tsへ統合する予定の型とAPIを記述し、実行用モジュールは提供しない。
 * 既存クラスの宣言は変更するメンバーを中心に示し、関係しない既存メンバーは省略する。
 */
import { AbstractSyntaxNode, BlockStatement, ClassDefinition, RefVar, Statement, Term } from "./syntax.js";
import type { Token } from "./lex.js";
import type { PythonDiagnostic } from "./semantic.js";

/**
 * 構文と制約を選ぶ言語プロファイル。実行環境のesp32・browser・cpuとは別の指定。
 * standardは既存教材の意味を維持し、serverはappserver_memory_model.mdに従う制限を適用する。
 */
export type PythonLanguageProfile = "standard" | "server";

/** 構文解析へ渡す指定。省略時は既存のstandardとして扱う。 */
export interface PythonParseOptions {
    /** serverの指定だけで機器APIやサーバーの実行機能を有効にしない。 */
    profile?: PythonLanguageProfile;
}

/**
 * 型名と型引数を保持する構文木。syntax.tsへ追加する。
 * Borrow[Order]、list[OrderItem]、Option[WeakRef[Customer]]等を表す。
 * 名前の解決と型引数の個数・使用位置の検査は意味解析で行い、実行時の式にはしない。
 */
export declare class TypeExpression extends AbstractSyntaxNode {
    /** int64・Borrow・ユーザークラス名等の未解決の型名。Noneも名前として保持する。 */
    name: string;
    /** 型名の後の角括弧内に書かれた型引数。引数なしの単純名では空配列。 */
    typeArguments: TypeExpression[];

    /**
     * 元位置charPosはParserが設定する。子の型引数も通常のASTとして親参照を持つ。
     * @param name 元ソースに書かれた型名。
     * @param typeArguments 宣言順の型引数。
     */
    constructor(name: string, typeArguments?: TypeExpression[]);

    /** 型引数を元の順に返し、setParent()等の既存の木の走査へ含める。 */
    get children(): AbstractSyntaxNode[];

    /** 単純名またはName[T1, T2]の表記へ戻す。値の式としては出力しない。 */
    toString(): string;
}

/**
 * name: Typeまたはname: Type = valueを表す型付き宣言。syntax.tsへ追加する。
 * 局所変数・モジュール直下の宣言・クラス直下のフィールド宣言を同じノードで表す。
 * 許可する配置と初期値の制約は意味解析で判断する。自己属性への代入は既存の代入ASTを使う。
 */
export declare class TypedDeclarationStatement extends Statement {
    /** 宣言する変数またはフィールドの名前。ドット付き属性や添字は含めない。 */
    name: string;
    /** 宣言に必ず書かれる型注釈。 */
    annotation: TypeExpression;
    /** 初期値の式。省略は初期化済みを意味せず、フロー検査は1-B以降で行う。 */
    value: Term | undefined;

    /** 名前・型・任意の初期値を保持する。値を評価したり領域を確保したりしない。 */
    constructor(name: string, annotation: TypeExpression, value?: Term);

    /** 型注釈、初期値があればその式、の順に子ノードを返す。 */
    get children(): AbstractSyntaxNode[];

    /** 型引数を含む宣言をPythonソースへ戻す。 */
    toString(): string;
}

/**
 * syntax.tsのVariableで予定する型注釈の変更。
 * annotationのRefVarをTypeExpressionへ置き換える。両方を別々のフィールドで保持しない。
 * standardで従来許可する単純な注釈もTypeExpressionで表し、許可型の範囲は維持する。
 */
export declare class Variable extends AbstractSyntaxNode {
    /** 仮引数やforの束縛先の名前。 */
    name: string;
    /** 任意の型注釈。serverの関数引数で省略を許す範囲は署名解析で判断する。 */
    annotation: TypeExpression | undefined;

    /** 既存のnew Variable(name)も受け付ける。 */
    constructor(name: string);

    /** 型注釈があれば子に含め、元位置と親参照を保つ。 */
    get children(): AbstractSyntaxNode[];

    /** nameまたはname: Typeを返す。 */
    toString(): string;
}

/**
 * syntax.tsのFnで予定する署名の変更。引数・戻り値を型注釈ASTへ揃える。
 * 非同期指定とデコレーターの保存方法は既存のものを使い、serverでの許可は別に検査する。
 */
export declare class Fn extends Statement {
    /** 関数またはメソッドの名前。 */
    name: string;
    /** selfを含む、元ソースの宣言順の仮引数。 */
    args: Variable[];
    /** 元ソースの本体。1-Aの署名解析は本体の実行やコード生成を行わない。 */
    block: BlockStatement;
    /** 既存のasync指定を保持する。serverの一般的なasync実行は対象外。 */
    asynchronous: boolean;
    /** 既存の単純名のデコレーター。実行しない。 */
    decorators: RefVar[];
    /** 戻り値の型注釈。既存のRefVarから置き換え、使用位置の制約は意味解析で検査する。 */
    returnAnnotation: TypeExpression | undefined;

    /** 既存の構築方法を保ち、注釈等はParserが設定する。 */
    constructor(name: string, args: Variable[], block: BlockStatement);

    /** デコレーター・引数・戻り値注釈・本体を元の順に返す。 */
    get children(): AbstractSyntaxNode[];

    /** 型引数を含む関数署名と本体をソースへ戻す。 */
    toString(): string;
}

/** syntax.tsのDomain。Fnの変更後も、文列と直下の関数一覧という既存の役割を維持する。 */
export declare class Domain extends AbstractSyntaxNode {
    /** 関数・クラス・型付き宣言等を元の順に保持する文列。 */
    block: BlockStatement;

    /** 文列を保持する。 */
    constructor(block: BlockStatement);

    /** この文列の直下の関数宣言だけを返す。クラス内のメソッドは含めない。 */
    get fns(): Fn[];

    /** 文列を子として返す。 */
    get children(): AbstractSyntaxNode[];

    /** 文列をソースへ戻し、既存と同じ字下げ・改行の規則を用いる。 */
    toString(): string;
}

/** syntax.tsのModuleに、構文を読み取った言語プロファイルを保持する。 */
export declare class Module extends Domain {
    /** charPosが指す元のPythonソース。parsePythonが設定する。 */
    source: string | undefined;
    /** この木に適用した言語プロファイル。standardの木をserverと見なして処理しない。 */
    readonly profile: PythonLanguageProfile;

    /** profile省略時はstandardとし、既存のnew Module(block)を維持する。 */
    constructor(block: BlockStatement, profile?: PythonLanguageProfile);
}

/**
 * parser.tsのParserに予定する変更。式の解析・トークン操作等の既存メンバーは省略する。
 * serverだけで型引数と型付き宣言を許し、standardの受理範囲を無断で広げない。
 */
export declare class Parser {
    /** lexicalAnalysisで得た、元位置付きのトークン列。 */
    tokens: Token[];
    /** 次に読むトークンの位置。 */
    tokenPos: number;
    /** この構文解析に適用する言語プロファイル。 */
    private readonly profile: PythonLanguageProfile;

    /** 既存の引数を保ち、追加するoptionsを省略した場合はstandardで解析する。 */
    constructor(tokens: Token[], tokenPos?: number, options?: PythonParseOptions);

    /** 文列を解析し、型注釈を含む全ノードのparentを設定したModuleを返す。 */
    parseSource(): Module;

    /** 既存の文に加え、serverでは型付き宣言を読む。構文不正は元位置付きSyntaxError。 */
    parseStatement(): Statement;

    /** 既存の複合文の本体を読み、型付きの局所宣言も文列へ保持する。 */
    parseBlock(): BlockStatement;

    /** 引数・戻り値をTypeExpressionで読み取る。注釈の必須性は意味解析で検査する。 */
    readFn(): Fn;

    /** 単純名または入れ子の型引数を読む。型注釈を添字のAppへ変換しない。 */
    private readAnnotation(): TypeExpression;

    /** 型付き宣言を読み、初期値なしと初期値ありを区別する。 */
    private readTypedDeclaration(): TypedDeclarationStatement;

    /** 型付きフィールド宣言とメソッドを保持する。フィールド配置はまだ決めない。 */
    private readClass(): ClassDefinition;

    /** 既存の単純文との切り分けを行い、nameの後のコロンから型付き宣言を読む。 */
    private readSimpleStatement(): Statement;
}

/**
 * parser.tsの同期入口の予定宣言。options省略時の利用方法・SyntaxErrorは維持する。
 * serverで得た木はサーバー用の意味解析へ渡す。既存のVM生成器へ直接渡して実行しない。
 * @param text Pythonソース。
 * @param options 言語プロファイル。
 * @returns 元ソースとプロファイルを保持する構文木。
 */
export declare function parsePython(text: string, options?: PythonParseOptions): Module;

/**
 * semantic.tsへ統合するサーバー用の型表現。VMのスロット型や機器APIのclassIdを兼用しない。
 * 1-Aでは型を識別し、実行・メモリ操作・所有権のフロー検査は1-B以降へ残す。
 */
export type ServerType =
    | {
        /** 幅・符号を固定したスカラー型。int・floatは既存のint32・float32相当とする案。 */
        kind: "scalar";
        /** 元ソースで選ぶスカラー型。boolはserverでは整数と区別する。 */
        name: "bool" | "int" | "int64" | "uint8" | "uint32" | "uint64" | "float" | "float64";
    }
    | {
        /** 所有するバッファ、値なし型、または診断回復用の型。errorは実行時の例外型ではない。 */
        kind: "str" | "bytes" | "none" | "error";
    }
    | {
        /** ユーザークラスの所有型。 */
        kind: "class";
        /** クラス名を解決した元の宣言。フィールド・メソッドはクラス署名表へ保持する。 */
        declaration: ClassDefinition;
    }
    | {
        /** 要素・対象の型を一つ持つ組込み型。WeakRefとObjectIDを区別する。 */
        kind: "list" | "option" | "borrow" | "mutBorrow" | "weakRef" | "objectId";
        /** 解決済みの要素型または参照先の型。 */
        target: ServerType;
    };

/** Borrow／MutBorrow等を置ける位置を検査するための型注釈の使用箇所。 */
export type ServerTypeUse = "parameter" | "return" | "local" | "field" | "global";

/** 関数の宣言順の仮引数と、その注釈から解決した型。 */
export interface ServerParameterSignature {
    /** 元の仮引数。名前と注釈の位置をここから取得する。 */
    declaration: Variable;
    /** 解決済みの型。不正な注釈ではerrorと診断を残す。 */
    type: ServerType;
}

/** 呼出し元からの推論に依存しない、明示した関数署名。 */
export interface ServerFunctionSignature {
    /** 関数またはメソッドの元宣言。 */
    declaration: Fn;
    /** 通常関数か、クラスのメソッドか、構築中の__init__かを区別する。 */
    kind: "function" | "method" | "constructor";
    /** メソッド・コンストラクターを所有するクラス。通常関数では未指定。 */
    owner: ClassDefinition | undefined;
    /** selfを含む宣言順の引数。構築中のselfだけは所有クラスから型を決める。 */
    parameters: readonly ServerParameterSignature[];
    /** 解決済みの戻り値型。__init__はNone。Borrow／MutBorrowの返却は許可しない。 */
    returnType: ServerType;
}

/** 型を明示した固定フィールド。構築の全経路での初期化検査は1-B以降の責任。 */
export interface ServerFieldSignature {
    /** クラス直下の型付き宣言。 */
    declaration: TypedDeclarationStatement;
    /** フィールドの型。Borrow／MutBorrowを含む格納は禁止する。 */
    type: ServerType;
}

/** クラス名・固定フィールド・メソッドを解決した署名。 */
export interface ServerClassSignature {
    /** 元のクラス宣言。通常の継承やユーザー定義ジェネリクスは扱わない。 */
    declaration: ClassDefinition;
    /** 宣言順を保つ、フィールド名から署名への表。 */
    fields: ReadonlyMap<string, ServerFieldSignature>;
    /** メソッド名から署名への表。__init__も含める。 */
    methods: ReadonlyMap<string, ServerFunctionSignature>;
}

/**
 * 1-Aの宣言解析結果。PythonAnalysisとは別の結果型とし、既存生成器へ誤って渡せないようにする。
 * diagnosticsが空でも所有権検査・本体の型検査・実行可否の確認は完了していない。
 */
export interface ServerDeclarationAnalysis {
    /** サーバー用制限プロファイルで解析した結果であることを示す。 */
    profile: "server";
    /** 1-Aの宣言解析までであり、コード生成可能な解析結果ではない。 */
    phase: "declarations";
    /** 元ソース・元位置・親参照を保つ構文木。意味解析は変更しない。 */
    module: Module;
    /** クラス名から、型を解決したクラス署名への表。 */
    classes: ReadonlyMap<string, ServerClassSignature>;
    /** 通常関数名から署名への表。メソッドは各クラスのmethodsに保持する。 */
    functions: ReadonlyMap<string, ServerFunctionSignature>;
    /** 型付き変数・フィールド宣言から、その宣言に書かれた型への対応。 */
    declarations: ReadonlyMap<TypedDeclarationStatement, ServerType>;
    /** 型注釈の各ノードから解決済みの型への対応。型引数のノードも含める。 */
    types: ReadonlyMap<TypeExpression, ServerType>;
    /** 未知の型、型引数、重複宣言、必須注釈、禁止配置、未対応構文等の診断。 */
    diagnostics: readonly PythonDiagnostic[];
}

/**
 * semantic.tsに追加する、server用の宣言収集と型注釈の解決。
 * 先にクラス名を収集してから署名を解決し、後に宣言されたクラス型も参照できるようにする。
 * 実行時APIの接続、所有権検査、メモリ中間表現、ストア実装、Rust生成は行わない。
 */
export declare class ServerDeclarationResolver {
    /** serverとして構文解析された、変更しない構文木。 */
    private readonly module: Module;

    /** 他の解析状態を共有せず、このModuleの宣言を収集する。 */
    constructor(module: Module);

    /** 型・署名・宣言位置を解決する。意味エラーは診断へ蓄積し、生成可能とは判定しない。 */
    resolve(): ServerDeclarationAnalysis;

    /** クラス名・関数名・フィールド名と、型付き変数の宣言を収集する。 */
    private collectDeclarations(): void;

    /** 型名・型引数を解決し、借用の格納禁止等の位置に依存する制約も検査する。 */
    private resolveType(annotation: TypeExpression, use: ServerTypeUse): ServerType;

    /** 明示した引数・戻り値を解決する。通常メソッドのselfは借用型を明示する。 */
    private resolveFunctionSignature(fn: Fn, owner?: ClassDefinition): ServerFunctionSignature;

    /** クラス直下の型付きフィールドとメソッドを集め、重複を診断する。 */
    private resolveClassSignature(declaration: ClassDefinition): ServerClassSignature;

    /** 読み取れた構文でもserverで未対応の機能は診断し、黙って読み飛ばさない。 */
    private checkSupportedSyntax(node: AbstractSyntaxNode): void;
}

/**
 * serverの構文木から1-Aの宣言情報だけを解決する、semantic.tsの予定入口。
 * Module.profileがserver以外なら入力の取り違えとして拒否する。
 * 意味エラーはdiagnosticsへ返す。DOM操作・device APIの取得・バイトコード生成は行わない。
 * @param module parsePython(text, { profile: "server" })の結果。
 * @returns 署名と型付き宣言の解析結果。1-B以降の安全性検査は未実施。
 */
export declare function resolveServerDeclarations(module: Module): ServerDeclarationAnalysis;

/**
 * Pythonソースをserverとして構文解析し、1-Aの宣言解析まで行う同期入口。
 * ブラウザーとNode.jsで同じ入口を利用する。任意の外部モジュールは読み込まない。
 * @param text 自作Pythonのソース。
 * @returns 宣言解析結果。構文木のtoString()で型注釈を含むソースを再生成できる。
 * @throws {SyntaxError} 構文不正の場合。意味エラーは戻り値のdiagnosticsへ蓄積する。
 */
export declare function analyzeServerDeclarations(text: string): ServerDeclarationAnalysis;
