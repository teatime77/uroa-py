/**
 * @file tensor-source.ts
 * @brief Python構文木から固定形状の添字付き数式を作る。Pythonコード自体は実行しない。
 */
import { parsePython } from "../parser";
import {
    App, CallStatement, ClassDefinition, ConstNum, Fn, ForStatement, KeywordArgument,
    RefVar, ReturnStatement, Statement, Term, indexOpr
} from "../syntax";
import { IndexVariable, TensorVariable } from "./tensor-ir";
import type { LayerDefinition, TensorEquation, TensorExpression, TensorFunction, TensorScalarFunction } from "./tensor-ir";

/**
 * @brief 元のUTF-16位置を付けて、対応範囲外の数式を診断する。
 * @param node 診断に使う元位置を持つ構文木または数式。
 * @param message 表示するエラーの説明。
 */
function fail(node: { charPos: number }, message: string): never {
    throw new SyntaxError(`${message} (charPos=${node.charPos})`);
}

/**
 * @brief 名前またはselfの直接のフィールド名を返す。一般の属性探索はしない。
 * @param term 名前または属性参照を調べる式。
 * @return 単純名またはself.name。対応する参照でなければundefined。
 */
function referenceName(term: Term): string | undefined {
    if (term instanceof RefVar) {
        return term.name;
    }
    if (term instanceof App && term.fncName === "." && term.args[0] instanceof RefVar
        && term.args[0].name === "self" && term.args[1] instanceof RefVar) {
        return `self.${term.args[1].name}`;
    }
    return undefined;
}

/**
 * @brief 形状・rangeに使う整数式を評価する。変数や配列の実行時の値は参照しない。
 * @param term 形状や範囲に使う整数式の構文木。
 * @param constants 参照可能な整数定数の名前と値。
 * @return コンパイル時に求めた、安全に表せる整数値。
 */
function integerValue(term: Term, constants: ReadonlyMap<string, number>): number {
    const name = referenceName(term);
    let value: number;
    if (term instanceof ConstNum) {
        value = term.value;
    }
    else if (name !== undefined && constants.has(name)) {
        value = constants.get(name)!;
    }
    else if (term instanceof App && ["+", "-", "*", "/", "//", "%"].includes(term.fncName)) {
        const left = integerValue(term.args[0], constants);
        if (term.args.length === 1 && ["+", "-"].includes(term.fncName)) {
            value = term.fncName === "-" ? -left : left;
        }
        else if (term.args.length === 2) {
            const right = integerValue(term.args[1], constants);
            switch (term.fncName) {
                case "+":
                    value = left + right;
                    break;
                case "-":
                    value = left - right;
                    break;
                case "*":
                    value = left * right;
                    break;
                case "/":
                    value = left / right;
                    break;
                case "//":
                    value = Math.floor(left / right);
                    break;
                default:
                    value = left - Math.floor(left / right) * right;
                    break;
            }
        }
        else {
            return fail(term, "形状の算術式が不正です");
        }
    }
    else {
        return fail(term, "固定の整数式が必要です");
    }
    if (!Number.isSafeInteger(value)) {
        return fail(term, "形状の計算結果は安全に表せる整数にしてください");
    }
    return value;
}

/**
 * @brief 各軸と総要素数がi32の正の範囲にあることを、配列宣言時に確認する。
 * @param shape 固定配列の各軸長。空配列はスカラー。
 * @param node 形状エラーを報告する元位置。
 */
function checkShape(shape: readonly number[], node: { charPos: number }): void {
    let size = 1;
    for (const extent of shape) {
        size *= extent;
        if (!Number.isInteger(extent) || extent <= 0 || extent > 0x7fffffff || size > 0x7fffffff) {
            fail(node, "各軸長と総要素数は1以上2^31-1以下にしてください");
        }
    }
}

/**
 * @brief 数式用の関数は同期・デコレーターなしとする。
 * @param fn asyncとデコレーターの使用を検査する関数。
 */
function checkFunction(fn: Fn): void {
    if (fn.asynchronous || fn.decorators.length !== 0) {
        fail(fn, "数式用の関数はasync・デコレーターに対応していません");
    }
}

/**
 * @brief 単純代入を取り出す。部分更新・複合代入は数式の定義として受け付けない。
 * @param statement 単純代入として取り出す文。
 * @return 代入先と右辺を引数に持つ代入のApp。
 */
function assignment(statement: Statement): App {
    if (!(statement instanceof CallStatement) || !(statement.app instanceof App)
        || statement.app.fncName !== "=" || statement.app.args.length !== 2) {
        return fail(statement, "単純代入またはfor/rangeで数式を定義してください");
    }
    return statement.app;
}

/**
 * @brief Pythonソースから指定クラスとモジュール直下の純粋スカラー関数を選ぶ。
 * @details 既存Parserだけを使い、通常VMの意味解析やCPython実行は行わない。クラス名は一意に指定する。
 * @param source 層クラスとスカラー関数を記述したPythonソース。
 * @param className 解析する層クラス名。
 * @param constructorArguments selfを除くコンストラクターの整数引数。
 * @param inputNames 読取り専用入力として指定する配列フィールド名。
 * @param outputNames 順伝播の出力として指定する配列フィールド名。
 * @return 1件分の形状・パラメーター・順伝播の式を持つ層定義。
 */
export function parseLayerSource(source: string, className: string,
    constructorArguments: ReadonlyMap<string, number>, inputNames: readonly string[],
    outputNames: readonly string[]): LayerDefinition {
    const module = parsePython(source);
    const definitions = module.block.statements.filter(statement =>
        statement instanceof ClassDefinition && statement.name === className);
    if (definitions.length !== 1) {
        return fail(module, `層クラスを一意に指定してください: ${className}`);
    }
    return parseLayerDefinition(definitions[0] as ClassDefinition, constructorArguments,
        inputNames, outputNames, module.fns);
}

/**
 * @brief __init__の整数属性とnp.zeros(shape, dtype=np.float32)を読み、forwardを独立した式へ変換する。
 * @details constructorArgumentsはself以外の全引数。shapeValuesにはself属性の名前（self.なし）と整数値を返す。
 * inputNames/outputNamesには配列フィールド名を指定する。forwardで読む未代入の配列のうち、
 * 指定した入力以外を共有パラメーターとする。各配列は全要素を1回だけ定義し、入力は書き換えない。
 * 継承・一般の副作用・実行時形状・メソッド形式の活性化関数は対象外。
 * @param definition 既存Parserが作った層クラスの構文木。
 * @param constructorArguments selfを除く__init__の全整数引数。
 * @param inputNames 読取り専用入力の配列フィールド名。
 * @param outputNames 出力の配列フィールド名。
 * @param scalarFunctions 呼出し位置へ展開するモジュール直下の純粋スカラー関数。
 * @return 元の構文木を変更せずに解析した1件分の層定義。
 */
export function parseLayerDefinition(definition: ClassDefinition,
    constructorArguments: ReadonlyMap<string, number>, inputNames: readonly string[],
    outputNames: readonly string[], scalarFunctions: readonly Fn[] = []): LayerDefinition {
    if (definition.remote || definition.block.statements.some(statement => !(statement instanceof Fn))) {
        return fail(definition, "数式の層クラスにはメソッドだけを定義してください");
    }
    const methods = definition.block.statements as Fn[];
    /**
     * @brief 層の__init__またはforwardを一意に取り出し、数式用の関数の制約を確認する。
     * @param name 層クラスから取り出すメソッド名。
     * @return 名前が一意で同期・デコレーターなしのメソッド。
     */
    const findMethod = (name: string): Fn => {
        const found = methods.filter(fn => fn.name === name);
        if (found.length !== 1) {
            return fail(definition, `${name}を1個定義してください`);
        }
        checkFunction(found[0]);
        return found[0];
    };
    const init = findMethod("__init__");
    const forward = findMethod("forward");
    if (init.args[0]?.name !== "self" || forward.args.length !== 1 || forward.args[0].name !== "self") {
        return fail(definition, "__init__とforwardの第1引数はself、forwardの引数はselfだけにしてください");
    }
    const argumentNames = init.args.slice(1).map(arg => arg.name);
    if (argumentNames.length !== constructorArguments.size
        || argumentNames.some(name => !constructorArguments.has(name))) {
        return fail(init, "__init__の整数引数を過不足なく指定してください");
    }
    const constants = new Map(constructorArguments);
    for (const [name, value] of constants) {
        if (!Number.isSafeInteger(value)) {
            return fail(init, `コンストラクター引数は整数にしてください: ${name}`);
        }
    }
    const shapeValues = new Map<string, number>();
    const tensors = new Map<string, TensorVariable>();
    for (const statement of init.block.statements) {
        const app = assignment(statement);
        const name = referenceName(app.args[0]);
        if (!name?.startsWith("self.") || constants.has(name) || tensors.has(name)) {
            return fail(app, "selfの各フィールドを1回ずつ初期化してください");
        }
        const value = app.args[1];
        if (value instanceof App && value.fncName === "()" && value.args[0] instanceof App
            && value.args[0].fncName === "." && value.args[0].args[0] instanceof RefVar
            && value.args[0].args[0].name === "np" && value.args[0].args[1] instanceof RefVar
            && value.args[0].args[1].name === "zeros") {
            const dtype = value.args[2];
            if (value.args.length !== 3 || !(dtype instanceof KeywordArgument) || dtype.name !== "dtype"
                || !(dtype.value instanceof App) || dtype.value.fncName !== "."
                || !(dtype.value.args[0] instanceof RefVar) || dtype.value.args[0].name !== "np"
                || !(dtype.value.args[1] instanceof RefVar) || dtype.value.args[1].name !== "float32") {
                return fail(value, "配列はnp.zeros(shape, dtype=np.float32)で宣言してください");
            }
            const shapeTerm = value.args[1];
            const dimensions = shapeTerm instanceof App && shapeTerm.fncName === "," ? shapeTerm.args : [shapeTerm];
            const shape = dimensions.map(term => integerValue(term, constants));
            checkShape(shape, value);
            tensors.set(name, new TensorVariable(name.slice(5), shape, app.charPos));
        }
        else {
            const result = integerValue(value, constants);
            constants.set(name, result);
            shapeValues.set(name.slice(5), result);
        }
    }
    const written = new Set<TensorVariable>();
    /**
     * @brief forの本体を含む代入文をたどり、書き込む配列を収集する。
     * @param statements 代入先の配列を調べるforwardの文列。
     */
    const findWrites = (statements: readonly Statement[]): void => {
        for (const statement of statements) {
            if (statement instanceof ForStatement) {
                findWrites(statement.block.statements);
            }
            else {
                const target = assignment(statement).args[0];
                const base = target instanceof App && target.fncName === indexOpr ? target.args[0] : target;
                const tensor = tensors.get(referenceName(base) ?? "");
                if (!tensor) {
                    fail(target, "宣言した配列の要素へ代入してください");
                }
                written.add(tensor);
            }
        }
    };
    findWrites(forward.block.statements);
    /**
     * @brief 指定したフィールド名を、宣言済みの配列へ対応付ける。
     * @param names 入力または出力として指定する配列フィールド名。
     * @return 指定した名前の順に並べた配列変数。
     */
    const select = (names: readonly string[]): TensorVariable[] => {
        if (new Set(names).size !== names.length) {
            return fail(definition, "入出力名を重複させないでください");
        }
        return names.map(name => tensors.get(`self.${name}`) ?? fail(definition, `配列がありません: ${name}`));
    };
    const inputs = select(inputNames);
    const outputs = select(outputNames);
    if (outputs.length === 0 || inputs.some(input => written.has(input)) || outputs.some(output => !written.has(output))) {
        return fail(forward, "入力は読取り専用、出力はforwardで定義する配列にしてください");
    }
    const readOnly = [...tensors.values()].filter(tensor => !written.has(tensor));
    const forwardConstants = new Map([...shapeValues].map(([name, value]) => [`self.${name}`, value]));
    const parsed = parseTensorFunction(forward, readOnly, [...written], forwardConstants, scalarFunctions);
    const used = new Set<TensorVariable>();
    for (const equation of parsed.equations) {
        visitLoads(equation.value, tensor => used.add(tensor));
    }
    const parameters = readOnly.filter(tensor => used.has(tensor) && !inputs.includes(tensor));
    return {
        name: definition.name, charPos: definition.charPos, shapeValues, inputs, outputs, parameters,
        forward: { ...parsed, name: `${definition.name}.forward`, inputs: [...inputs, ...parameters], outputs }
    };
}

/**
 * @brief 各loadを出現順に走査する。演算の左右に同じ式があっても両方をたどる。
 * @param expression loadを走査する数式。
 * @param visit 各loadの配列変数を出現ごとに受け取る処理。
 */
function visitLoads(expression: TensorExpression, visit: (tensor: TensorVariable) => void): void {
    switch (expression.kind) {
        case "load":
            visit(expression.tensor);
            break;
        case "negate":
        case "sum":
            visitLoads(expression.value, visit);
            break;
        case "binary":
            visitLoads(expression.left, visit);
            visitLoads(expression.right, visit);
            break;
        case "call":
            visitLoads(expression.argument, visit);
            break;
        case "select":
            visitLoads(expression.condition, visit);
            visitLoads(expression.positive, visit);
            visitLoads(expression.otherwise, visit);
            break;
    }
}

/**
 * @brief 数式解析中の名前解決。整数定数・配列・自由添字・純粋スカラー関数だけを持つ。
 */
interface ExpressionScope {
    readonly constants: ReadonlyMap<string, number>;
    readonly tensors: ReadonlyMap<string, TensorVariable>;
    readonly indices: ReadonlyMap<string, IndexVariable>;
    readonly functions: ReadonlyMap<string, Fn>;
}

/**
 * @brief range(N)から0始まりの添字を作る。開始値・ステップ指定は受け付けない。
 * @param name 作成する添字変数名。
 * @param term range(N)の構文木。
 * @param scope 範囲の整数値を解決する解析スコープ。
 * @return 0以上N未満を走る添字変数。
 */
function rangeIndex(name: string, term: Term, scope: ExpressionScope): IndexVariable {
    if (!(term instanceof App) || term.fncName !== "range" || term.args.length !== 1) {
        return fail(term, "数式のループはrange(固定の正の整数)で指定してください");
    }
    const extent = integerValue(term.args[0], scope.constants);
    checkShape([extent], term);
    return new IndexVariable(name, extent);
}

/**
 * @brief 全軸の直接の添字だけを読み、各軸長と添字の範囲が一致することを確認する。
 * @param term 配列または配列要素の参照式。
 * @param scope 配列名と添字を解決する解析スコープ。
 * @return 全軸の相異なる直接の添字を持つload式。
 */
function tensorLoad(term: Term, scope: ExpressionScope): Extract<TensorExpression, { kind: "load" }> {
    const indexed = term instanceof App && term.fncName === indexOpr;
    const base = indexed ? term.args[0] : term;
    const name = referenceName(base);
    const tensor = name === undefined ? undefined : scope.tensors.get(name);
    if (!tensor) {
        return fail(term, "宣言された数式の配列を参照してください");
    }
    const terms = indexed ? term.args.slice(1) : [];
    const indices = terms.map((index, axis) => {
        const variable = index instanceof RefVar ? scope.indices.get(index.name) : undefined;
        if (!variable || variable.extent !== tensor.shape[axis]) {
            return fail(index, "添字は配列の軸長と一致するfor/rangeの変数にしてください");
        }
        return variable;
    });
    if (indices.length !== tensor.shape.length || new Set(indices).size !== indices.length) {
        return fail(term, "配列の全軸に相異なる添字を指定してください（対角参照は未対応）");
    }
    return { kind: "load", tensor, indices, charPos: term.charPos };
}

/**
 * @brief 四則演算・負号・総和・単項関数を共通IRへ変換する。簡約は行わない。
 * @param term 数式へ変換するPythonの式の構文木。
 * @param scope 定数・配列・添字・純粋スカラー関数を解決するスコープ。
 * @return 簡約前の共通表現による数式。
 */
function expression(term: Term, scope: ExpressionScope): TensorExpression {
    const charPos = term.charPos;
    if (term instanceof ConstNum) {
        if (!Number.isFinite(term.value)) {
            return fail(term, "有限の数値を指定してください");
        }
        return { kind: "constant", value: term.value, charPos };
    }
    const name = referenceName(term);
    if (name !== undefined && scope.constants.has(name)) {
        return { kind: "constant", value: scope.constants.get(name)!, charPos };
    }
    if (name !== undefined || term instanceof App && term.fncName === indexOpr) {
        return tensorLoad(term, scope);
    }
    if (term instanceof App) {
        const args = term.args;
        if (scope.tensors.has(term.fncName) || scope.constants.has(term.fncName)) {
            return fail(term, "配列や整数定数を関数として呼び出すことはできません");
        }
        if (["+", "-"].includes(term.fncName) && args.length === 1) {
            const value = expression(args[0], scope);
            return term.fncName === "+" ? value : { kind: "negate", value, charPos };
        }
        if (["+", "-", "*", "/"].includes(term.fncName) && args.length === 2) {
            return {
                kind: "binary", operator: term.fncName as "+" | "-" | "*" | "/",
                left: expression(args[0], scope), right: expression(args[1], scope), charPos
            };
        }
        if (term.fncName === "sum" && args.length === 1 && args[0] instanceof App
            && args[0].fncName === "<generator>" && args[0].args[1] instanceof RefVar) {
            const body = args[0].args[0];
            const target = args[0].args[1] as RefVar;
            const range = args[0].args[2];
            const index = rangeIndex(target.name, range, scope);
            const indices = new Map(scope.indices);
            indices.set(index.name, index);
            return { kind: "sum", index, value: expression(body, { ...scope, indices }), charPos };
        }
        const custom = scope.functions.get(term.fncName);
        if (custom) {
            return inlineScalarFunction(parseScalarFunction(custom), args.map(arg => expression(arg, scope)));
        }
        if (["exp", "sigmoid", "tanh", "relu"].includes(term.fncName) && args.length === 1) {
            return { kind: "call", name: term.fncName as TensorScalarFunction, argument: expression(args[0], scope), charPos };
        }
    }
    return fail(term, "数式は四則演算・sumの生成式・exp/sigmoid/tanh/reluで定義してください");
}

/**
 * @brief for/rangeの全要素代入を依存順に読む。入力や同一配列への再代入は拒否する。
 * @details inputs/outputsで中間値を含むすべての配列を宣言する。参照は名前またはself.name。
 * constantsのキーは構文上の参照名（整数属性はself.Xなど）。四則演算・負号、単一forのsum、
 * exp/sigmoid/tanh/reluと、単一returnの純粋スカラー関数を扱う。一般のif・while・添字計算は対象外。
 * 各代入は外側の全forの添字を1回ずつ使い、同じforの中間値は同じ添字の計算済み要素を読む。
 * 元の構文木・配列変数は変更せず、未対応構文や依存関係の不一致は元位置付きSyntaxErrorとする。
 * @param fn 全要素代入を記述した関数の構文木。
 * @param inputs 読取り専用の入力配列。
 * @param outputs この関数で定義する、中間値を含む出力配列。
 * @param constants 整数定数の構文上の参照名と値。
 * @param scalarFunctions 呼出し位置へ展開する純粋スカラー関数。
 * @return 元の構文木を変更せずに作る、依存順の添字付き数式関数。
 */
export function parseTensorFunction(fn: Fn, inputs: readonly TensorVariable[],
    outputs: readonly TensorVariable[], constants: ReadonlyMap<string, number>,
    scalarFunctions: readonly Fn[] = []): TensorFunction {
    checkFunction(fn);
    const tensors = new Map<string, TensorVariable>();
    const fieldsOnly = fn.args.length === 1 && fn.args[0].name === "self";
    for (const tensor of [...inputs, ...outputs]) {
        if (tensors.has(`self.${tensor.name}`)) {
            return fail(fn, `配列名が重複しています: ${tensor.name}`);
        }
        if (!fieldsOnly) {
            tensors.set(tensor.name, tensor);
        }
        tensors.set(`self.${tensor.name}`, tensor);
    }
    const functions = new Map<string, Fn>();
    for (const scalar of scalarFunctions) {
        if (functions.has(scalar.name)) {
            return fail(scalar, "スカラー関数名が重複しています");
        }
        functions.set(scalar.name, scalar);
    }
    const scope: ExpressionScope = { constants, tensors, indices: new Map(), functions };
    const equations: TensorEquation[] = [];
    const available = new Map(inputs.map(input => [input, [] as readonly IndexVariable[]]));
    /**
     * @brief for/rangeと単純代入をたどり、依存順の全要素代入式を作る。
     * @param statements 順に解析する関数またはforの本体。
     * @param current その位置で参照できる配列・定数・添字のスコープ。
     */
    const walk = (statements: readonly Statement[], current: ExpressionScope): void => {
        for (const statement of statements) {
            if (statement instanceof ForStatement) {
                if (current.indices.has(statement.initializer.name)) {
                    fail(statement, "入れ子のforでは異なる添字名を使ってください");
                }
                const index = rangeIndex(statement.initializer.name, statement.list, current);
                const indices = new Map(current.indices);
                indices.set(index.name, index);
                walk(statement.block.statements, { ...current, indices });
                continue;
            }
            const app = assignment(statement);
            const load = tensorLoad(app.args[0], current);
            if (!outputs.includes(load.tensor) || available.has(load.tensor)) {
                fail(app, "出力配列の全要素を1回だけ定義してください");
            }
            if (current.indices.size !== load.indices.length
                || [...current.indices.values()].some(index => !load.indices.includes(index))) {
                fail(app, "代入先は外側のforの各添字を1回ずつ使ってください");
            }
            const value = expression(app.args[1], current);
            // 未定義値と、同じforの未計算要素を読む式は受け付けない。
            /**
             * @brief 右辺の配列参照がその位置で計算済みの要素を読むことを確認する。
             * @param value 定義前や未計算の配列要素を読んでいないか調べる式。
             */
            const checkReads = (value: TensorExpression): void => {
                if (value.kind === "load") {
                    const defined = available.get(value.tensor);
                    if (defined === undefined) {
                        fail(value, `定義前の配列は参照できません: ${value.tensor.name}`);
                    }
                    for (const index of current.indices.values()) {
                        const axis = defined.indexOf(index);
                        if (axis !== -1 && value.indices[axis] !== index) {
                            fail(value, "同じfor内の中間値は計算済みの同じ添字で参照してください");
                        }
                    }
                }
                else {
                    for (const child of expressionChildren(value)) {
                        checkReads(child);
                    }
                }
            };
            checkReads(value);
            equations.push({ output: load.tensor, indices: load.indices, value, charPos: app.charPos });
            available.set(load.tensor, load.indices);
        }
    };
    walk(fn.block.statements, scope);
    if (outputs.some(output => !available.has(output))) {
        return fail(fn, "すべての出力配列を定義してください");
    }
    return { name: fn.name, inputs: [...inputs], equations, outputs: [...outputs] };
}

/**
 * @brief 式の直接の子。束縛添字や変数メタデータは子に含めない。
 * @param value 直接の子を取り出す数式。
 * @return 変数や束縛添字のメタデータを除いた、直接の子の式。
 */
function expressionChildren(value: TensorExpression): readonly TensorExpression[] {
    switch (value.kind) {
        case "binary":
            return [value.left, value.right];
        case "negate":
        case "sum":
            return [value.value];
        case "call":
            return [value.argument];
        case "select":
            return [value.condition, value.positive, value.otherwise];
        default:
            return [];
    }
}

/**
 * @brief 引数と単一returnからなる純粋なスカラー関数を読む。関数間呼出し・再帰は対象外。
 * @param fn 引数と単一returnからなる純粋スカラー関数。
 * @return スカラー入力とスカラー出力1個を持つ数式関数。
 */
export function parseScalarFunction(fn: Fn): TensorFunction {
    checkFunction(fn);
    const statement = fn.block.statements[0];
    if (fn.block.statements.length !== 1 || !(statement instanceof ReturnStatement) || !statement.value) {
        return fail(fn, "スカラー関数は数式を返すreturn文1個で定義してください");
    }
    // 組込みと同名の関数でも、自分自身の呼出しを組込みとして扱わない。
    /**
     * @brief 純粋スカラー関数が自分自身を呼び出していないことを確認する。
     * @param term 自分自身の呼出しを検査する式。
     */
    const checkRecursion = (term: Term): void => {
        if (term instanceof App) {
            if (term.fncName === fn.name) {
                fail(term, "純粋スカラー関数の再帰呼出しは未対応です");
            }
            for (const argument of term.args) {
                checkRecursion(argument);
            }
        }
    };
    checkRecursion(statement.value);
    const inputs = fn.args.map(arg => new TensorVariable(arg.name, [], arg.charPos));
    const scope: ExpressionScope = {
        constants: new Map(), tensors: new Map(inputs.map(input => [input.name, input])),
        indices: new Map(), functions: new Map()
    };
    const output = new TensorVariable(`${fn.name}Result`, [], statement.charPos);
    return {
        name: fn.name, inputs, outputs: [output],
        equations: [{ output, indices: [], value: expression(statement.value, scope), charPos: statement.charPos }]
    };
}

/**
 * @brief 純粋スカラー関数の仮引数を式で置換する。元の関数・引数は変更しない。
 * @param fn 単一returnとして解析した純粋スカラー関数。
 * @param arguments_ 各仮引数へ代入する呼出し側の式。
 * @return 関数の結果へ実引数を代入した共通表現の式。
 */
export function inlineScalarFunction(fn: TensorFunction, arguments_: readonly TensorExpression[]): TensorExpression {
    if (fn.inputs.length !== arguments_.length || fn.inputs.some(input => input.shape.length !== 0)
        || fn.outputs.length !== 1 || fn.equations.length !== 1 || fn.outputs[0] !== fn.equations[0].output
        || fn.outputs[0].shape.length !== 0) {
        throw new SyntaxError(`単一returnのスカラー関数と引数が一致しません: ${fn.name}`);
    }
    const replacements = new Map(fn.inputs.map((input, index) => [input, arguments_[index]]));
    /**
     * @brief 純粋スカラー関数内の仮引数のloadを実引数の式へ置換する。
     * @param value 仮引数の参照を実引数へ置換する式。
     * @return 元の関数を変更せずに置換した式。
     */
    const substitute = (value: TensorExpression): TensorExpression => {
        switch (value.kind) {
            case "constant":
                return value;
            case "load":
                return replacements.get(value.tensor) ?? fail(value, "スカラー関数の外部参照はできません");
            case "negate":
                return { ...value, value: substitute(value.value) };
            case "binary":
                return { ...value, left: substitute(value.left), right: substitute(value.right) };
            case "call":
                return { ...value, argument: substitute(value.argument) };
            default:
                return fail(value, "スカラー関数内の総和・分岐は未対応です");
        }
    };
    return substitute(fn.equations[0].value);
}
