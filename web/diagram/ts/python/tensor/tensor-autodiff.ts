/**
 * @file tensor-autodiff.ts
 * @brief 添字付き数式のバッチ化、損失の接続、逆モード自動微分。式の簡約やコード実行はしない。
 */
import { IndexVariable, TensorVariable } from "./tensor-ir";
import type {
    BatchedTensorFunction, DifferentiatedFunction, TensorEquation, TensorExpression, TensorFunction,
    TensorOutputGradient, TensorScalarFunction
} from "./tensor-ir";
import type { TensorContributionDerivation, TensorDerivationRecorder, TensorDerivationStep } from "./tensor-derivation";
import { formatTensorEquation, formatTensorExpression, formatTensorExpressionMathML } from "./tensor-latex";

/**
 * @brief 生成式の定数。位置は由来の式から引き継ぐ。
 * @param value 式に埋め込む数値。
 * @param charPos 由来となる式のUTF-16位置。
 * @return 指定した値と元位置を持つ定数式。
 */
function constant(value: number, charPos: number): TensorExpression {
    return { kind: "constant", value, charPos };
}

/**
 * @brief 二項式をそのまま構築する。0・1の除去を含め、簡約は後工程へ残す。
 * @param operator 四則演算の演算子。
 * @param left 左辺の式。
 * @param right 右辺の式。
 * @return 簡約を行わずに構築した二項式。
 */
function binary(operator: "+" | "-" | "*" | "/", left: TensorExpression, right: TensorExpression): TensorExpression {
    return { kind: "binary", operator, left, right, charPos: left.charPos };
}

/**
 * @brief 指定した添字で配列を読む。
 * @param tensor 読み取る配列変数。
 * @param indices 配列の軸順に指定する添字。
 * @return 指定した配列要素を読む式。
 */
function load(tensor: TensorVariable, indices: readonly IndexVariable[]): TensorExpression {
    return { kind: "load", tensor, indices, charPos: tensor.charPos };
}

/**
 * @brief 式のloadとその自由添字を置換する。総和の束縛は内側に保つ。
 * @param expression 置換する元の式。
 * @param replaceLoad 添字を置換した各loadを変換する処理。
 * @param indices 自由添字の置換対応。省略時は添字を変更しない。
 * @return 総和の束縛を保って置換した式。
 */
function substitute(expression: TensorExpression,
    replaceLoad: (value: Extract<TensorExpression, { kind: "load" }>) => TensorExpression,
    indices: ReadonlyMap<IndexVariable, IndexVariable> = new Map()): TensorExpression {
    switch (expression.kind) {
        case "constant":
            return expression;
        case "load":
            return replaceLoad({ ...expression, indices: expression.indices.map(index => indices.get(index) ?? index) });
        case "negate":
            return { ...expression, value: substitute(expression.value, replaceLoad, indices) };
        case "binary":
            return {
                ...expression, left: substitute(expression.left, replaceLoad, indices),
                right: substitute(expression.right, replaceLoad, indices)
            };
        case "call":
            return { ...expression, argument: substitute(expression.argument, replaceLoad, indices) };
        case "select":
            return {
                ...expression, condition: substitute(expression.condition, replaceLoad, indices),
                positive: substitute(expression.positive, replaceLoad, indices),
                otherwise: substitute(expression.otherwise, replaceLoad, indices)
            };
        case "sum": {
            const inner = new Map(indices);
            inner.delete(expression.index);
            return { ...expression, value: substitute(expression.value, replaceLoad, inner) };
        }
    }
}

/**
 * @brief 公開IRの単一定義・依存順・添字の束縛を確認する。対角参照と添字演算は対象外。
 * @param fn 配列形状・依存順・添字の束縛を検査する数式関数。
 */
function validateFunction(fn: TensorFunction): void {
    const available = new Set(fn.inputs);
    if (available.size !== fn.inputs.length || new Set(fn.outputs).size !== fn.outputs.length) {
        throw new SyntaxError(`数式関数の入出力が重複しています: ${fn.name}`);
    }
    /**
     * @brief 配列の各軸長と総要素数がi32の正の範囲にあることを確認する。
     * @param tensor 各軸長と総要素数を検査する配列。
     */
    const checkShape = (tensor: TensorVariable): void => {
        let count = 1;
        for (const extent of tensor.shape) {
            count *= extent;
            if (!Number.isInteger(extent) || extent < 1 || count > 0x7fffffff) {
                throw new SyntaxError(`配列形状がi32の範囲外です: ${tensor.name}`);
            }
        }
    };
    for (const input of fn.inputs) {
        checkShape(input);
    }
    /**
     * @brief 式が定義済みの配列と有効な添字だけを参照していることを確認する。
     * @param value 依存関係と添字を検査する式。
     * @param scope その位置で参照できる自由添字と総和の束縛添字。
     */
    const checkExpression = (value: TensorExpression, scope: ReadonlySet<IndexVariable>): void => {
        switch (value.kind) {
            case "load":
                if (!available.has(value.tensor) || value.indices.length !== value.tensor.shape.length
                    || new Set(value.indices).size !== value.indices.length
                    || value.indices.some((index, axis) => !scope.has(index) || index.extent !== value.tensor.shape[axis])) {
                    throw new SyntaxError(`未定義の配列または不正な添字です: ${value.tensor.name} (charPos=${value.charPos})`);
                }
                break;
            case "sum": {
                if (scope.has(value.index) || !Number.isInteger(value.index.extent) || value.index.extent <= 0
                    || value.index.extent > 0x7fffffff) {
                    throw new SyntaxError(`総和の束縛添字が不正です (charPos=${value.charPos})`);
                }
                checkExpression(value.value, new Set([...scope, value.index]));
                break;
            }
            case "binary":
                checkExpression(value.left, scope);
                checkExpression(value.right, scope);
                break;
            case "negate":
                checkExpression(value.value, scope);
                break;
            case "call":
                checkExpression(value.argument, scope);
                break;
            case "select":
                checkExpression(value.condition, scope);
                checkExpression(value.positive, scope);
                checkExpression(value.otherwise, scope);
                break;
            case "constant":
                if (!Number.isFinite(value.value)) {
                    throw new SyntaxError(`数式の定数は有限値にしてください (charPos=${value.charPos})`);
                }
                break;
        }
    };
    for (const equation of fn.equations) {
        checkShape(equation.output);
        if (available.has(equation.output) || equation.indices.length !== equation.output.shape.length
            || new Set(equation.indices).size !== equation.indices.length
            || equation.indices.some((index, axis) => index.extent !== equation.output.shape[axis])) {
            throw new SyntaxError(`出力の定義または添字が不正です: ${equation.output.name}`);
        }
        checkExpression(equation.value, new Set(equation.indices));
        available.add(equation.output);
    }
    if (fn.outputs.some(output => !available.has(output))) {
        throw new SyntaxError(`定義されていない関数出力があります: ${fn.name}`);
    }
}

/**
 * @brief 同じ変数インスタンスを接続する。第2関数で第1関数の出力を再定義することはできない。
 * @param first 先に評価する数式関数。
 * @param second 先の関数が定義した変数を入力として使う数式関数。
 * @return 依存順に結合し、secondの出力を返す数式関数。
 */
export function composeTensorFunctions(first: TensorFunction, second: TensorFunction): TensorFunction {
    validateFunction(first);
    validateFunction(second);
    const defined = new Set(first.equations.map(equation => equation.output));
    const result: TensorFunction = {
        name: `${first.name}+${second.name}`,
        inputs: [...new Set([...first.inputs, ...second.inputs.filter(input => !defined.has(input))])],
        equations: [...first.equations, ...second.equations], outputs: second.outputs
    };
    validateFunction(result);
    return result;
}

/**
 * @brief 1件分のすべての非共有配列に先頭バッチ軸を付ける。元の変数・式は変更しない。
 * @param fn 1件分の数式関数。
 * @param batchSize 固定の正の整数のバッチ件数。
 * @param sharedInputs バッチ軸を追加せず共有する関数入力。
 * @return 元の変数との対応と、バッチ化した数式関数。
 */
export function batchTensorFunction(fn: TensorFunction, batchSize: number,
    sharedInputs: readonly TensorVariable[]): BatchedTensorFunction {
    validateFunction(fn);
    if (!Number.isInteger(batchSize) || batchSize < 1 || batchSize > 0x7fffffff
        || new Set(sharedInputs).size !== sharedInputs.length || sharedInputs.some(input => !fn.inputs.includes(input))) {
        throw new SyntaxError("バッチ件数はi32の正の整数、共有配列は重複のない関数入力にしてください");
    }
    const variables = [...new Set([...fn.inputs, ...fn.equations.map(equation => equation.output), ...fn.outputs])];
    const bindings = variables.map(original => ({
        original,
        batched: sharedInputs.includes(original) ? original
            : new TensorVariable(original.name, [batchSize, ...original.shape], original.charPos)
    }));
    const mapping = new Map(bindings.map(binding => [binding.original, binding.batched]));
    const index = new IndexVariable("n", batchSize);
    const forward: TensorFunction = {
        name: `${fn.name}Batch`, inputs: fn.inputs.map(input => mapping.get(input)!),
        outputs: fn.outputs.map(output => mapping.get(output)!),
        equations: fn.equations.map(equation => ({
            ...equation, output: mapping.get(equation.output)!, indices: [index, ...equation.indices],
            value: substitute(equation.value, value => ({
                ...value, tensor: mapping.get(value.tensor)!,
                indices: sharedInputs.includes(value.tensor) ? value.indices : [index, ...value.indices]
            }))
        }))
    };
    validateFunction(forward);
    return { batchSize, bindings, forward };
}

/**
 * @brief 全特徴軸について1/2*sum((prediction-target)*(prediction-target))を構築する。
 * @param prediction 1件分の予測値。
 * @param target 予測値と同じ形状の教師値。
 * @return 特徴軸の二乗誤差の総和を2で割ったスカラー損失の関数。
 */
export function createSquaredErrorLoss(prediction: TensorVariable, target: TensorVariable): TensorFunction {
    if (prediction === target || !sameShape(prediction, target)) {
        throw new SyntaxError("予測と教師値は同じ形状の異なる変数にしてください");
    }
    const indices = prediction.shape.map((extent, axis) => new IndexVariable(`i${axis}`, extent));
    const difference = binary("-", load(prediction, indices), load(target, indices));
    let value = binary("*", difference, difference);
    for (const index of [...indices].reverse()) {
        value = { kind: "sum", index, value, charPos: prediction.charPos };
    }
    value = binary("/", value, constant(2, prediction.charPos));
    const output = new TensorVariable("sampleLoss", [], prediction.charPos);
    const result: TensorFunction = {
        name: "squaredErrorLoss", inputs: [prediction, target], outputs: [output],
        equations: [{ output, indices: [], value, charPos: prediction.charPos }]
    };
    validateFunction(result);
    return result;
}

/**
 * @brief 損失の配列を既存バッチへ対応付け、1件分の損失のバッチ平均を最後に追加する。
 * @param sampleLoss バッチ化前の層の変数を参照する、1件分のスカラー損失。
 * @param batch 損失を接続するバッチ化済みの層。
 * @return 1件分の損失をバッチ方向に平均する関数。
 */
export function batchMeanLoss(sampleLoss: TensorFunction, batch: BatchedTensorFunction): TensorFunction {
    if (sampleLoss.outputs.length !== 1 || sampleLoss.outputs[0].shape.length !== 0) {
        throw new SyntaxError("1件分の損失はスカラー出力1個にしてください");
    }
    const batched = batchTensorFunction(sampleLoss, batch.batchSize, []);
    const layerVariables = new Map(batch.bindings.map(binding => [binding.original, binding.batched]));
    const mapping = new Map(batched.bindings.map(binding => [binding.batched,
        layerVariables.get(binding.original) ?? binding.batched]));
    for (const input of sampleLoss.inputs) {
        const existing = layerVariables.get(input);
        if (existing && (existing.shape.length !== input.shape.length + 1 || existing.shape[0] !== batch.batchSize
            || input.shape.some((extent, axis) => existing.shape[axis + 1] !== extent))) {
            throw new SyntaxError("共有パラメーターを直接読む損失のバッチ化は未対応です");
        }
    }
    const equations = batched.forward.equations.map(equation => ({
        ...equation, output: mapping.get(equation.output)!,
        value: substitute(equation.value, value => ({ ...value, tensor: mapping.get(value.tensor)! }))
    }));
    const sample = mapping.get(batched.forward.outputs[0])!;
    const index = new IndexVariable("n", batch.batchSize);
    const output = new TensorVariable("loss", [], sample.charPos);
    const sum: TensorExpression = { kind: "sum", index, value: load(sample, [index]), charPos: sample.charPos };
    const result: TensorFunction = {
        name: "batchMeanLoss", inputs: batched.forward.inputs.map(input => mapping.get(input)!), outputs: [output],
        equations: [...equations, {
            output, indices: [], value: binary("/", sum, constant(batch.batchSize, sample.charPos)), charPos: sample.charPos
        }]
    };
    validateFunction(result);
    return result;
}

/**
 * @brief 軸長を順に比較する。変数名やインスタンスの一致は要求しない。
 * @param left 比較する左側の配列。
 * @param right 比較する右側の配列。
 * @return 軸数と各軸長が順に一致する場合はtrue。
 */
function sameShape(left: TensorVariable, right: TensorVariable): boolean {
    return left.shape.length === right.shape.length && left.shape.every((extent, axis) => extent === right.shape[axis]);
}

/**
 * @brief 単項関数の局所導関数。外側の連鎖律は逆モードの走査で掛ける。ReLUは0で微分値0。
 * @param name 局所導関数を生成する組込み単項関数名。
 * @param argument 順伝播で渡した引数の式。
 * @return 引数に関する局所導関数の式。外側の連鎖律は含めない。
 */
export function differentiateScalarFunction(name: TensorScalarFunction, argument: TensorExpression): TensorExpression {
    const charPos = argument.charPos;
    const value: TensorExpression = { kind: "call", name, argument, charPos };
    switch (name) {
        case "exp":
            return value;
        case "sigmoid":
            return binary("*", value, binary("-", constant(1, charPos), value));
        case "tanh":
            return binary("-", constant(1, charPos), binary("*", value, value));
        case "relu":
            return { kind: "select", condition: argument, positive: constant(1, charPos), otherwise: constant(0, charPos), charPos };
    }
}

/**
 * @brief 逆伝播を数式から作る。出力ごとの勾配配列を1回ずつ定義し、scatterやatomic加算を使わない。
 */
export class ReverseModeDifferentiator {
    /**
     * @brief 各関数出力に与えた外部勾配から、要求された入力に関するベクトル・ヤコビアン積を作る。
     * @param fn 逆伝播を生成する順伝播の数式関数。
     * @param outputGradients 各出力に1個ずつ指定する、同じ形状の独立した外部勾配。
     * @param wrt 勾配を返す関数入力。重複させず、指定順に結果を返す。
     * @param derivation 使用箇所ごとの連鎖律・局所微分・添字変換を記録する先。
     * @return 保存値を含む順伝播、簡約前の逆伝播、出力勾配と入力勾配の対応。
     */
    differentiate(fn: TensorFunction, outputGradients: readonly TensorOutputGradient[],
        wrt: readonly TensorVariable[], derivation?: TensorDerivationRecorder): DifferentiatedFunction {
        const seeds = new Map<TensorVariable, TensorVariable>();
        const forwardVariables = new Set([...fn.inputs, ...fn.equations.map(equation => equation.output)]);
        for (const binding of outputGradients) {
            if (!fn.outputs.includes(binding.output) || seeds.has(binding.output)
                || [...seeds.values()].includes(binding.gradient) || forwardVariables.has(binding.gradient)
                || !sameShape(binding.output, binding.gradient)) {
                throw new SyntaxError("出力と同じ形状の、独立した外部勾配を1個ずつ指定してください");
            }
            seeds.set(binding.output, binding.gradient);
        }
        if (seeds.size !== fn.outputs.length) {
            throw new SyntaxError("すべての関数出力に外部勾配を指定してください");
        }
        return reverse(fn, outputGradients, wrt, false, derivation);
    }

    /**
     * @brief スカラー損失の種を1として逆伝播を作る。平均などの係数も元の式から微分する。
     * @param fn スカラー出力1個を持つ損失の数式関数。
     * @param wrt 勾配を返す関数入力。重複させず、指定順に結果を返す。
     * @param derivation 使用箇所ごとの連鎖律・局所微分・添字変換を記録する先。
     * @return 出力勾配を定数1とした簡約前の逆伝播と必要な保存値。
     */
    gradient(fn: TensorFunction, wrt: readonly TensorVariable[],
        derivation?: TensorDerivationRecorder): DifferentiatedFunction {
        if (fn.outputs.length !== 1 || fn.outputs[0].shape.length !== 0) {
            throw new SyntaxError("gradientにはスカラー出力1個の関数を渡してください");
        }
        return reverse(fn, [], wrt, true, derivation);
    }
}

/**
 * @brief 依存順を逆にたどり、各loadの入力位置へ連鎖律の寄与を送る。
 * @details loadの添字を勾配の出力添字に固定し、残る出力軸・総和軸を総和にすることでgather式を作る。
 * 共有重みではバッチ軸が総和として残り、[B,...weight.shape]の一時勾配配列は作らない。
 * 記録先がある場合は、各入力位置へ戻した実際の式をその時点で記録する。
 * 中間値の一般的な式展開や架空の簡約段階は記録しない。合計の簡約は別工程で追加する。
 * @param fn 微分する順伝播の数式関数。
 * @param outputGradients 外部から与える出力勾配。scalarがtrueの場合は空配列。
 * @param wrt 勾配を返す関数入力。
 * @param scalar スカラー損失の種を定数1にする場合はtrue。
 * @param derivation 連鎖律・局所微分・添字変換・寄与の合計を記録する先。
 * @return 入力勾配を生成する逆伝播と、必要な順伝播の保存値。
 */
function reverse(fn: TensorFunction, outputGradients: readonly TensorOutputGradient[],
    wrt: readonly TensorVariable[], scalar: boolean, derivation?: TensorDerivationRecorder): DifferentiatedFunction {
    validateFunction(fn);
    if (new Set(wrt).size !== wrt.length || wrt.some(input => !fn.inputs.includes(input))) {
        throw new SyntaxError("微分対象は重複のない関数入力にしてください");
    }
    const variables = [...fn.inputs, ...fn.equations.map(equation => equation.output)];
    const names = new Set([...variables, ...outputGradients.map(binding => binding.gradient)].map(tensor => tensor.name));
    const axes = new Map(variables.map(tensor => [tensor,
        tensor.shape.map((extent, axis) => new IndexVariable(`g${axis}`, extent))]));
    const gradients = new Map<TensorVariable, TensorVariable>();
    for (const tensor of variables) {
        const base = `${tensor.name}Gradient`;
        let name = base;
        let suffix = 1;
        while (names.has(name)) {
            name = `${base}${suffix++}`;
        }
        names.add(name);
        gradients.set(tensor, new TensorVariable(name, tensor.shape, tensor.charPos));
    }
    const contributions = new Map<TensorVariable, TensorExpression[]>();
    const contributionDerivations = new Map<TensorVariable, TensorContributionDerivation[]>();
    for (const output of fn.outputs) {
        const seed = scalar ? constant(1, output.charPos)
            : load(outputGradients.find(binding => binding.output === output)!.gradient, axes.get(output)!);
        contributions.set(output, [seed]);
    }
    const equations: TensorEquation[] = [];
    /**
     * @brief 1変数分の寄与を合計し、勾配を全要素上書きする式を追加する。
     * @param tensor 集まった寄与から勾配の代入式を作る元の変数。
     */
    const emit = (tensor: TensorVariable): void => {
        const terms = contributions.get(tensor) ?? [];
        const value = terms.length === 0 ? constant(0, tensor.charPos)
            : terms.slice(1).reduce((sum, term) => binary("+", sum, term), terms[0]);
        const equation = { output: gradients.get(tensor)!, indices: axes.get(tensor)!, value, charPos: tensor.charPos };
        equations.push(equation);
        if (derivation) {
            derivation.recordGradient({
                target: tensor, gradient: equation.output, indices: equation.indices,
                contributions: contributionDerivations.get(tensor) ?? [],
                resultSteps: [{
                    stage: fn.outputs.includes(tensor) ? "chain-rule" : "combine-contributions",
                    explanation: fn.outputs.includes(tensor) ? "出力勾配を種として、集まった寄与と合計する。"
                        : terms.length ? "すべての使用箇所からの寄与を合計する。" : "使用箇所からの寄与がないため、勾配を0とする。",
                    ...formatTensorEquation(equation), charPos: equation.charPos
                }]
            });
        }
    };
    for (const equation of [...fn.equations].reverse()) {
        if (!contributions.has(equation.output)) {
            continue;
        }
        emit(equation.output);
        /**
         * @brief 式の各入力位置へ連鎖律を適用し、配列ごとの勾配の寄与を集める。
         * @param value 入力側へ寄与を戻す式。
         * @param upstream 現在の式の値に対する上流の勾配。
         * @param bound その位置を囲む総和の束縛添字。
         * @param steps この入力位置まで戻した、実際の式の変換履歴。
         */
        const propagate = (value: TensorExpression, upstream: TensorExpression, bound: readonly IndexVariable[],
            steps: readonly TensorDerivationStep[]): void => {
            /**
             * @brief 入力位置へ戻した実際の式を記録し、連鎖律の走査を続ける。
             * @param child 次にたどる入力の式。
             * @param nextUpstream その入力位置へ戻す勾配の式。
             * @param nextBound 総和の束縛添字。
             * @param explanation 適用した局所微分の説明。
             */
            const descend = (child: TensorExpression, nextUpstream: TensorExpression,
                nextBound: readonly IndexVariable[], explanation: string): void => {
                const nextSteps: readonly TensorDerivationStep[] = derivation ? [...steps, {
                    stage: "differentiate", explanation, latex: formatTensorExpression(nextUpstream),
                    mathml: formatTensorExpressionMathML(nextUpstream), charPos: child.charPos
                }] : [];
                propagate(child, nextUpstream, nextBound, nextSteps);
            };
            switch (value.kind) {
                case "constant":
                    return;
                case "load": {
                    const replacements = new Map(value.indices.map((index, axis) => [index, axes.get(value.tensor)![axis]]));
                    let term = substitute(upstream, item => item, replacements);
                    for (const index of [...equation.indices, ...bound].reverse()) {
                        if (!replacements.has(index)) {
                            term = { kind: "sum", index, value: term, charPos: value.charPos };
                        }
                    }
                    const terms = contributions.get(value.tensor) ?? [];
                    terms.push(term);
                    contributions.set(value.tensor, terms);
                    if (derivation) {
                        const records = contributionDerivations.get(value.tensor) ?? [];
                        records.push({
                            sourceEquation: equation, referenceCharPos: value.charPos,
                            steps: [...steps, {
                                stage: "reindex", explanation: "添字を勾配の出力軸へ対応付け、残る軸を総和にする。",
                                latex: formatTensorExpression(term), mathml: formatTensorExpressionMathML(term), charPos: value.charPos
                            }]
                        });
                        contributionDerivations.set(value.tensor, records);
                    }
                    return;
                }
                case "negate":
                    descend(value.value, { kind: "negate", value: upstream, charPos: value.charPos }, bound, "負号の導関数−1を掛ける。");
                    return;
                case "sum":
                    descend(value.value, upstream, [...bound, value.index], "総和の本体へ勾配を戻し、束縛添字を保持する。");
                    return;
                case "call":
                    descend(value.argument, binary("*", upstream, differentiateScalarFunction(value.name, value.argument)), bound,
                        `${value.name}の局所導関数を連鎖律で掛ける。`);
                    return;
                case "select":
                    descend(value.positive, { ...value, positive: upstream, otherwise: constant(0, value.charPos) }, bound, "正の条件で選ぶ枝へ勾配を戻す。");
                    descend(value.otherwise, { ...value, positive: constant(0, value.charPos), otherwise: upstream }, bound, "それ以外の条件で選ぶ枝へ勾配を戻す。");
                    return;
                case "binary":
                    switch (value.operator) {
                        case "+":
                            descend(value.left, upstream, bound, "加算の左入力へ勾配をそのまま戻す。");
                            descend(value.right, upstream, bound, "加算の右入力へ勾配をそのまま戻す。");
                            return;
                        case "-":
                            descend(value.left, upstream, bound, "減算の左入力へ勾配をそのまま戻す。");
                            descend(value.right, { kind: "negate", value: upstream, charPos: value.charPos }, bound, "減算の右入力へ−1を掛けて戻す。");
                            return;
                        case "*":
                            descend(value.left, binary("*", upstream, value.right), bound, "乗算の左入力の寄与として、右入力を掛ける。");
                            descend(value.right, binary("*", upstream, value.left), bound, "乗算の右入力の寄与として、左入力を掛ける。");
                            return;
                        case "/": {
                            descend(value.left, binary("/", upstream, value.right), bound, "除算の分子への寄与として、分母で割る。");
                            const numerator = binary("*", upstream, value.left);
                            const quotient = binary("/", numerator, binary("*", value.right, value.right));
                            descend(value.right, { kind: "negate", value: quotient, charPos: value.charPos }, bound, "除算の分母の局所導関数−分子/分母²を掛ける。");
                            return;
                        }
                    }
            }
        };
        const seed = load(gradients.get(equation.output)!, equation.indices);
        propagate(equation.value, seed, [], derivation ? [{
            stage: "chain-rule", explanation: "この代入先の勾配を出発点とし、使用箇所ごとに連鎖律を適用する。",
            latex: formatTensorExpression(seed), mathml: formatTensorExpressionMathML(seed), charPos: equation.charPos
        }] : []);
    }
    for (const input of wrt) {
        emit(input);
    }
    const defined = new Set(equations.map(equation => equation.output));
    const read = new Set<TensorVariable>();
    for (const equation of equations) {
        substitute(equation.value, value => {
            if (!defined.has(value.tensor)) {
                read.add(value.tensor);
            }
            return value;
        });
    }
    const savedValues = fn.equations.map(equation => equation.output).filter(output => read.has(output));
    const backward: TensorFunction = {
        name: `${fn.name}Backward`, inputs: [...read], equations, outputs: wrt.map(input => gradients.get(input)!)
    };
    validateFunction(backward);
    return {
        forward: { ...fn, outputs: [...new Set([...fn.outputs, ...savedValues])] }, backward,
        outputGradients: [...outputGradients], savedValues,
        gradients: wrt.map(input => ({ input, gradient: gradients.get(input)! }))
    };
}
