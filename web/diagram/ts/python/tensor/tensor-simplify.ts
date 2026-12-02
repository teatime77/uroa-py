/**
 * @file tensor-simplify.ts
 * @brief 共通の数式IRを保ったまま、定数・積・同類項・総和を簡約する。
 */
import type { DifferentiatedFunction, IndexVariable, TensorExpression, TensorFunction, TensorVariable } from "./tensor-ir";
import type { TensorDerivationRecorder } from "./tensor-derivation";
import { formatTensorEquation } from "./tensor-latex";

/**
 * @brief 変数の同一性と式の構造を比較する。総和の束縛名の違いだけは同一視する。
 * @param left 比較する左側の式。
 * @param right 比較する右側の式。
 * @return 同じ変数・自由添字・演算順を持つ場合はtrue。
 */
export function sameTensorExpression(left: TensorExpression, right: TensorExpression): boolean {
    return sameExpression(left, right, new Map());
}

/**
 * @brief 総和の束縛添字の対応を保って構造を比較する。
 * @param left 比較する左側の式。
 * @param right 比較する右側の式。
 * @param bound 左右の総和で対応する束縛添字。
 * @return 代数変形を行わずに一致する場合はtrue。
 */
function sameExpression(left: TensorExpression, right: TensorExpression,
    bound: ReadonlyMap<IndexVariable, IndexVariable>): boolean {
    if (left.kind !== right.kind) {
        return false;
    }
    switch (left.kind) {
        case "constant":
            return right.kind === "constant" && Object.is(left.value, right.value);
        case "load":
            return right.kind === "load" && left.tensor === right.tensor && left.indices.length === right.indices.length
                && left.indices.every((index, axis) => bound.has(index) ? bound.get(index) === right.indices[axis]
                    : index === right.indices[axis] && ![...bound.values()].includes(right.indices[axis]));
        case "negate":
            return right.kind === "negate" && sameExpression(left.value, right.value, bound);
        case "binary":
            return right.kind === "binary" && left.operator === right.operator
                && sameExpression(left.left, right.left, bound) && sameExpression(left.right, right.right, bound);
        case "call":
            return right.kind === "call" && left.name === right.name && sameExpression(left.argument, right.argument, bound);
        case "select":
            return right.kind === "select" && sameExpression(left.condition, right.condition, bound)
                && sameExpression(left.positive, right.positive, bound) && sameExpression(left.otherwise, right.otherwise, bound);
        case "sum": {
            if (right.kind !== "sum" || left.index.extent !== right.index.extent) {
                return false;
            }
            const inner = new Map(bound);
            inner.set(left.index, right.index);
            return sameExpression(left.value, right.value, inner);
        }
    }
}

/**
 * @brief 指定した値と元位置を持つ定数を作る。
 * @param value 定数値。
 * @param charPos 由来となる元位置。
 * @return 負の0を0にそろえた定数式。
 */
function constant(value: number, charPos: number): TensorExpression {
    return { kind: "constant", value: value === 0 ? 0 : value, charPos };
}

/**
 * @brief 指定した添字が式の自由添字として現れるかを調べる。
 * @param value 調べる式。
 * @param index 総和から外せるかを確認する添字。
 * @return 自由添字として使われている場合はtrue。
 */
export function usesIndex(value: TensorExpression, index: IndexVariable): boolean {
    switch (value.kind) {
        case "constant":
            return false;
        case "load":
            return value.indices.includes(index);
        case "negate":
            return usesIndex(value.value, index);
        case "sum":
            return value.index !== index && usesIndex(value.value, index);
        case "binary":
            return usesIndex(value.left, index) || usesIndex(value.right, index);
        case "call":
            return usesIndex(value.argument, index);
        case "select":
            return usesIndex(value.condition, index) || usesIndex(value.positive, index) || usesIndex(value.otherwise, index);
    }
}

/**
 * @brief 数式の構造を保ち、記号的な実数の代数則で簡約する。
 * @details 係数を分けるのは処理中だけで、結果は通常のconstant・binary・negateへ戻す。
 * 積の因子は並べ替えるが重複除去しない。x*xは2個の因子を保持する。
 * 0*xやx-xも簡約するため、特異点や非有限値を含む式の挙動とfloat32のビット一致は保証しない。
 * 除数0の定数計算や、非有限になる定数畳込みは行わない。中間値の一般的な式展開はしない。
 */
export class TensorSimplifier {
    /**
     * @brief 同名でも異なる変数・自由添字を区別する、簡約器内だけの番号。
     */
    private readonly identities = new Map<TensorVariable | IndexVariable, number>();

    /**
     * @brief 適用可能な規則で式が変化しなくなるまで簡約する。
     * @param expression 簡約する式。
     * @return 元の式を変更せずに作る、共通表現の簡約済みの式。
     */
    simplifyExpression(expression: TensorExpression): TensorExpression {
        let previous = expression;
        while (true) {
            const next = this.rewrite(previous);
            if (sameTensorExpression(previous, next)) {
                return next;
            }
            previous = next;
        }
    }

    /**
     * @brief 各代入式を簡約し、定数になった先行代入だけを後続のloadへ伝播する。
     * @param fn 簡約する数式関数。
     * @return 変数・出力・保存値の対応と代入順を保つ関数。
     */
    simplifyFunction(fn: TensorFunction): TensorFunction {
        const constants = new Map<TensorVariable, number>();
        const equations = fn.equations.map(equation => {
            const value = this.simplifyExpression(this.replaceConstants(equation.value, constants));
            if (value.kind === "constant") {
                constants.set(equation.output, value.value);
            }
            return { ...equation, value };
        });
        return { ...fn, equations };
    }

    /**
     * @brief 順伝播と逆伝播を簡約し、任意の記録先に各勾配の最終簡約を追加する。
     * @param fn 簡約する微分結果。
     * @param derivation 微分器と共通の導出記録先。省略時は記録しない。
     * @return 勾配と保存値の対応を維持した簡約結果。
     */
    simplifyDerivative(fn: DifferentiatedFunction, derivation?: TensorDerivationRecorder): DifferentiatedFunction {
        const forward = this.simplifyFunction(fn.forward);
        const backward = this.simplifyFunction(fn.backward);
        for (const equation of backward.equations) {
            const formatted = formatTensorEquation(equation);
            derivation?.recordSimplification(equation.output, {
                stage: "simplify-total", explanation: "定数伝播と代数規則で、寄与の合計を簡約する。",
                ...formatted, charPos: equation.charPos
            });
        }
        return { ...fn, forward, backward };
    }

    /**
     * @brief 式の子から順に1回の簡約を行う。
     * @param value 簡約する式。
     * @return その段階の簡約結果。
     */
    private rewrite(value: TensorExpression): TensorExpression {
        switch (value.kind) {
            case "constant":
                return constant(value.value, value.charPos);
            case "load":
                return value;
            case "call":
                return { ...value, argument: this.rewrite(value.argument) };
            case "negate":
                return this.makeProduct({ ...value, value: this.rewrite(value.value) });
            case "sum": {
                const body = this.rewrite(value.value);
                if (!usesIndex(body, value.index)) {
                    return this.makeProduct({
                        kind: "binary", operator: "*", left: constant(value.index.extent, value.charPos), right: body, charPos: value.charPos
                    });
                }
                return { ...value, value: body };
            }
            case "select": {
                const condition = this.rewrite(value.condition);
                if (condition.kind === "constant") {
                    return this.rewrite(condition.value > 0 ? value.positive : value.otherwise);
                }
                const positive = this.rewrite(value.positive);
                const otherwise = this.rewrite(value.otherwise);
                return sameTensorExpression(positive, otherwise) ? positive : { ...value, condition, positive, otherwise };
            }
            case "binary": {
                const left = this.rewrite(value.left);
                const right = this.rewrite(value.right);
                if (value.operator === "+" || value.operator === "-") {
                    const term: TensorExpression = value.operator === "+" ? right : { kind: "negate", value: right, charPos: right.charPos };
                    return this.collectLikeTerms([left, term]);
                }
                if (value.operator === "*") {
                    return this.makeProduct({ ...value, left, right });
                }
                if (right.kind === "constant" && right.value !== 0) {
                    if (left.kind === "constant" && Number.isFinite(left.value / right.value)) {
                        return constant(left.value / right.value, value.charPos);
                    }
                    return this.makeProduct({ ...value, left, right });
                }
                if (left.kind === "constant" && left.value === 0) {
                    if (right.kind !== "constant") {
                        return left;
                    }
                }
                return { ...value, left, right };
            }
        }
    }

    /**
     * @brief 積・負号・定数の除数から、一時的な係数と通常IRの本体を取り出す。
     * @param expression 係数を取り出す式。
     * @return 有限の係数と本体。係数が非有限になる場合は元の式を本体として保持する。
     */
    private splitCoefficient(expression: TensorExpression): { coefficient: number; body: TensorExpression } {
        let coefficient = 1;
        const factors: TensorExpression[] = [];
        /**
         * @brief 定数の乗算と除算だけを係数へ集め、他の因子はすべて残す。
         * @param value 走査する因子。
         */
        const collect = (value: TensorExpression): void => {
            if (value.kind === "constant") {
                coefficient *= value.value;
            }
            else if (value.kind === "negate") {
                coefficient *= -1;
                collect(value.value);
            }
            else if (value.kind === "binary" && value.operator === "*") {
                collect(value.left);
                collect(value.right);
            }
            else if (value.kind === "binary" && value.operator === "/" && value.right.kind === "constant" && value.right.value !== 0) {
                coefficient /= value.right.value;
                collect(value.left);
            }
            else {
                factors.push(value);
            }
        };
        collect(expression);
        if (!Number.isFinite(coefficient)) {
            return { coefficient: 1, body: expression };
        }
        // 異なる項でも同じ積の本体になるよう並べ替え、同じ因子は個数を維持する。
        const keyed = factors.map(factor => ({ factor, key: this.expressionKey(factor, new Map()) }));
        keyed.sort((left, right) => left.key < right.key ? -1 : left.key > right.key ? 1 : 0);
        const body = keyed.map(item => item.factor).reduce<TensorExpression | undefined>((product, factor) =>
            product === undefined ? factor : { kind: "binary", operator: "*", left: product, right: factor, charPos: expression.charPos }, undefined)
            ?? constant(1, expression.charPos);
        return { coefficient, body };
    }

    /**
     * @brief 係数と本体を通常の数式IRへ戻す。
     * @param coefficient 本体へ掛ける係数。
     * @param body 定数を除く項の本体。
     * @return 定数・負号・乗算のいずれかで表す式。
     */
    private makeTerm(coefficient: number, body: TensorExpression): TensorExpression {
        if (coefficient === 0) {
            return constant(0, body.charPos);
        }
        if (body.kind === "constant" && body.value === 1) {
            return constant(coefficient, body.charPos);
        }
        if (coefficient === 1) {
            return body;
        }
        if (coefficient === -1) {
            return { kind: "negate", value: body, charPos: body.charPos };
        }
        return { kind: "binary", operator: "*", left: constant(coefficient, body.charPos), right: body, charPos: body.charPos };
    }

    /**
     * @brief 乗算の係数をまとめ、因子を失わずに共通表現へ戻す。
     * @param value 積として整理する式。
     * @return 係数と因子を整理した式。
     */
    private makeProduct(value: TensorExpression): TensorExpression {
        const split = this.splitCoefficient(value);
        return this.makeTerm(split.coefficient, split.body);
    }

    /**
     * @brief 加減算と負号を平坦化し、同じ本体の係数を合計する。
     * @param terms 集約する加算項。
     * @return 同類項を集約した式。すべて消えた場合は0。
     */
    private collectLikeTerms(terms: readonly TensorExpression[]): TensorExpression {
        const groups: { coefficient: number; body: TensorExpression }[] = [];
        /**
         * @brief 加算の各入力位置を符号付きの項として集める。
         * @param term 集める式。
         * @param sign 外側の加減算による符号。
         */
        const collect = (term: TensorExpression, sign: number): void => {
            if (term.kind === "binary" && (term.operator === "+" || term.operator === "-")) {
                collect(term.left, sign);
                collect(term.right, term.operator === "+" ? sign : -sign);
            }
            else if (term.kind === "negate") {
                collect(term.value, -sign);
            }
            else {
                const split = this.splitCoefficient(term);
                const coefficient = sign * split.coefficient;
                const group = groups.find(item => sameTensorExpression(item.body, split.body)
                    && Number.isFinite(item.coefficient + coefficient));
                if (group) {
                    group.coefficient += coefficient;
                }
                else {
                    groups.push({ coefficient, body: split.body });
                }
            }
        };
        for (const term of terms) {
            collect(term, 1);
        }
        const remaining = groups.filter(group => group.coefficient !== 0);
        return remaining.reduce<TensorExpression | undefined>((left, group) => {
            if (left === undefined) {
                return this.makeTerm(group.coefficient, group.body);
            }
            return {
                kind: "binary", operator: group.coefficient < 0 ? "-" : "+", left,
                right: this.makeTerm(Math.abs(group.coefficient), group.body), charPos: left.charPos
            };
        }, undefined) ?? constant(0, terms[0]?.charPos ?? -1);
    }

    /**
     * @brief 因子の順序をそろえるため、変数の同一性を保つ比較キーを作る。
     * @param value キーを作る式。
     * @param bound 総和の束縛添字を表す局所番号。
     * @return 名前が同じ別変数を区別し、束縛名の違いは同一視するキー。
     */
    private expressionKey(value: TensorExpression, bound: ReadonlyMap<IndexVariable, number>): string {
        switch (value.kind) {
            case "constant":
                return `c:${value.value}`;
            case "load":
                return `l:${this.identity(value.tensor)}[${value.indices.map(index => bound.has(index) ? `b${bound.get(index)}` : `i${this.identity(index)}`).join(",")}]`;
            case "negate":
                return `n(${this.expressionKey(value.value, bound)})`;
            case "binary":
                return `${value.operator}(${this.expressionKey(value.left, bound)},${this.expressionKey(value.right, bound)})`;
            case "call":
                return `${value.name}(${this.expressionKey(value.argument, bound)})`;
            case "select":
                return `s(${this.expressionKey(value.condition, bound)},${this.expressionKey(value.positive, bound)},${this.expressionKey(value.otherwise, bound)})`;
            case "sum": {
                const inner = new Map(bound);
                inner.set(value.index, bound.size);
                return `sum${value.index.extent}(${this.expressionKey(value.value, inner)})`;
            }
        }
    }

    /**
     * @brief 簡約器内で変数または添字に一意の番号を割り当てる。
     * @param value 番号を求める変数または添字。
     * @return インスタンスに対応する固定の番号。
     */
    private identity(value: TensorVariable | IndexVariable): number {
        if (!this.identities.has(value)) {
            this.identities.set(value, this.identities.size);
        }
        return this.identities.get(value)!;
    }

    /**
     * @brief 定数になった先行代入の参照だけを定数式へ置換する。
     * @param value 置換する式。
     * @param constants 全要素が同じ定数になった配列と値の対応。
     * @return 非定数の中間値を展開せずに置換した式。
     */
    private replaceConstants(value: TensorExpression, constants: ReadonlyMap<TensorVariable, number>): TensorExpression {
        switch (value.kind) {
            case "constant":
                return value;
            case "load":
                return constants.has(value.tensor) ? constant(constants.get(value.tensor)!, value.charPos) : value;
            case "negate":
            case "sum":
                return { ...value, value: this.replaceConstants(value.value, constants) };
            case "binary":
                return { ...value, left: this.replaceConstants(value.left, constants), right: this.replaceConstants(value.right, constants) };
            case "call":
                return { ...value, argument: this.replaceConstants(value.argument, constants) };
            case "select":
                return {
                    ...value, condition: this.replaceConstants(value.condition, constants),
                    positive: this.replaceConstants(value.positive, constants), otherwise: this.replaceConstants(value.otherwise, constants)
                };
        }
    }
}
