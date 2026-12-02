/**
 * @file tensor-latex.ts
 * @brief 共通の数式IRをLaTeXとブラウザー標準のMathMLへ整形する。
 */
import type { IndexVariable, TensorEquation, TensorExpression, TensorFunction } from "./tensor-ir";

/**
 * @brief LaTeXの識別子や見出しに含める文字列をエスケープする。
 * @param value 元の名前や見出し。
 * @return LaTeXの制御文字を保護した文字列。
 */
export function escapeTensorLatex(value: string): string {
    const replacements: Record<string, string> = {
        "\\": "\\textbackslash{}", "{": "\\{", "}": "\\}", "_": "\\_", "&": "\\&",
        "%": "\\%", "$": "\\$", "#": "\\#", "^": "\\textasciicircum{}", "~": "\\textasciitilde{}"
    };
    return value.replace(/[\\{}_&%$#^~]/g, character => replacements[character]);
}

/**
 * @brief HTMLとMathMLのテキスト・属性値をエスケープする。
 * @param value 表示する元の文字列。
 * @return HTMLの制御文字を保護した文字列。
 */
export function escapeTensorHtml(value: string): string {
    const replacements: Record<string, string> = { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" };
    return value.replace(/[&<>"']/g, character => replacements[character]);
}

/**
 * @brief 1本の等式内で添字の同一性を保ち、同名の別添字にはプライムを付ける。
 */
class MathFormatter {
    /**
     * @brief 添字インスタンスと表示名の対応。
     */
    private readonly indices = new Map<IndexVariable, string>();
    /**
     * @brief 既に使用している表示名。
     */
    private readonly names = new Set<string>();

    /**
     * @brief 添字の表示名を決める。
     * @param index 表示する添字。
     * @return 他の添字と重複しない表示名。
     */
    private indexName(index: IndexVariable): string {
        let name = this.indices.get(index);
        if (name === undefined) {
            name = index.name;
            while (this.names.has(name)) {
                name += "'";
            }
            this.names.add(name);
            this.indices.set(index, name);
        }
        return name;
    }

    /**
     * @brief 名前をLaTeXの識別子として表す。
     * @param name 元の変数名または添字の表示名。
     * @return 1文字なら数式の文字、それ以外は直立体の識別子。
     */
    private identifier(name: string): string {
        return /^[A-Za-z]'*$/.test(name) ? name : `\\mathrm{${escapeTensorLatex(name)}}`;
    }

    /**
     * @brief 括弧を判断するため式の優先順位を返す。
     * @param value 表示する式。
     * @return 数値が大きいほど強く結合する優先順位。
     */
    private precedence(value: TensorExpression): number {
        if (value.kind === "sum") {
            return 10;
        }
        if (value.kind === "binary" && value.operator !== "/") {
            return value.operator === "*" ? 20 : 10;
        }
        return value.kind === "negate" || value.kind === "constant" && value.value < 0 ? 30 : 40;
    }

    /**
     * @brief 括弧と演算の順序を保ってLaTeXへ変換する。
     * @param value 表示する式。
     * @param parent 親が要求する最小の結合順位。
     * @return 区切り記号を含まないLaTeX数式。
     */
    latex(value: TensorExpression, parent = 0): string {
        let result: string;
        switch (value.kind) {
            case "constant": {
                const parts = String(value.value).split("e");
                result = parts.length === 1 ? parts[0] : `${parts[0]}\\times 10^{${Number(parts[1])}}`;
                break;
            }
            case "load": {
                const indices = value.indices.map(index => this.identifier(this.indexName(index)));
                result = this.identifier(value.tensor.name) + (indices.length ? `_{${indices.join(",")}}` : "");
                break;
            }
            case "negate":
                result = `-${this.latex(value.value, 30)}`;
                break;
            case "binary":
                if (value.operator === "/") {
                    result = `\\frac{${this.latex(value.left)}}{${this.latex(value.right)}}`;
                }
                else {
                    const priority = this.precedence(value);
                    const operator = value.operator === "*" ? "\\cdot" : value.operator;
                    result = `${this.latex(value.left, priority)} ${operator} ${this.latex(value.right, priority + 1)}`;
                }
                break;
            case "sum": {
                const index = this.identifier(this.indexName(value.index));
                result = `\\sum_{${index}=0}^{${value.index.extent - 1}}\\left(${this.latex(value.value)}\\right)`;
                break;
            }
            case "call": {
                const names = { exp: "\\exp", sigmoid: "\\sigma", tanh: "\\tanh", relu: "\\operatorname{ReLU}" };
                result = `${names[value.name]}\\left(${this.latex(value.argument)}\\right)`;
                break;
            }
            case "select":
                result = `\\begin{cases}${this.latex(value.positive)} & ${this.latex(value.condition)}>0 \\\\ ${this.latex(value.otherwise)} & \\text{otherwise}\\end{cases}`;
                break;
        }
        return this.precedence(value) < parent ? `\\left(${result}\\right)` : result;
    }

    /**
     * @brief 同じ式をMathMLの要素へ変換する。
     * @param value 表示する式。
     * @param parent 親が要求する最小の結合順位。
     * @return math要素で囲む前のMathML断片。
     */
    mathml(value: TensorExpression, parent = 0): string {
        let result: string;
        switch (value.kind) {
            case "constant": {
                const parts = String(value.value).split("e");
                result = parts.length === 1 ? `<mn>${escapeTensorHtml(parts[0])}</mn>`
                    : `<mrow><mn>${escapeTensorHtml(parts[0])}</mn><mo>×</mo><msup><mn>10</mn><mn>${Number(parts[1])}</mn></msup></mrow>`;
                break;
            }
            case "load": {
                const name = `<mi>${escapeTensorHtml(value.tensor.name)}</mi>`;
                const indices = value.indices.map(index => `<mi>${escapeTensorHtml(this.indexName(index))}</mi>`).join("<mo>,</mo>");
                result = indices ? `<msub>${name}<mrow>${indices}</mrow></msub>` : name;
                break;
            }
            case "negate":
                result = `<mrow><mo>−</mo>${this.mathml(value.value, 30)}</mrow>`;
                break;
            case "binary":
                if (value.operator === "/") {
                    result = `<mfrac>${this.mathml(value.left)}${this.mathml(value.right)}</mfrac>`;
                }
                else {
                    const priority = this.precedence(value);
                    const operator = value.operator === "*" ? "·" : value.operator === "-" ? "−" : "+";
                    result = `<mrow>${this.mathml(value.left, priority)}<mo>${operator}</mo>${this.mathml(value.right, priority + 1)}</mrow>`;
                }
                break;
            case "sum": {
                const index = escapeTensorHtml(this.indexName(value.index));
                result = `<mrow><munderover><mo>∑</mo><mrow><mi>${index}</mi><mo>=</mo><mn>0</mn></mrow><mn>${value.index.extent - 1}</mn></munderover><mo>(</mo>${this.mathml(value.value)}<mo>)</mo></mrow>`;
                break;
            }
            case "call": {
                const names = { exp: "exp", sigmoid: "σ", tanh: "tanh", relu: "ReLU" };
                result = `<mrow><mi>${names[value.name]}</mi><mo>(</mo>${this.mathml(value.argument)}<mo>)</mo></mrow>`;
                break;
            }
            case "select":
                result = `<mrow><mo>{</mo><mtable><mtr><mtd>${this.mathml(value.positive)}</mtd><mtd><mrow>${this.mathml(value.condition)}<mo>&gt;</mo><mn>0</mn></mrow></mtd></mtr><mtr><mtd>${this.mathml(value.otherwise)}</mtd><mtd><mtext>otherwise</mtext></mtd></mtr></mtable></mrow>`;
                break;
        }
        return this.precedence(value) < parent ? `<mrow><mo>(</mo>${result}<mo>)</mo></mrow>` : result;
    }
}

/**
 * @brief 共通の数式IRを、区切り記号のないLaTeXへ変換する。
 * @param expression 表示する数式。
 * @return LaTeX数式。
 */
export function formatTensorExpression(expression: TensorExpression): string {
    return new MathFormatter().latex(expression);
}

/**
 * @brief 共通の数式IRを、math要素で囲む前のMathMLへ変換する。
 * @param expression 表示する数式。
 * @return ブラウザー表示用のMathML断片。
 */
export function formatTensorExpressionMathML(expression: TensorExpression): string {
    return new MathFormatter().mathml(expression);
}

/**
 * @brief 全要素代入の左辺と右辺を同じ添字の対応で整形する。
 * @param equation 表示する代入式。
 * @return 等式のLaTeXと、math要素で囲む前のMathML。
 */
export function formatTensorEquation(equation: TensorEquation): { latex: string; mathml: string } {
    const left: TensorExpression = { kind: "load", tensor: equation.output, indices: equation.indices, charPos: equation.charPos };
    const tex = new MathFormatter();
    const ml = new MathFormatter();
    return {
        latex: `${tex.latex(left)} = ${tex.latex(equation.value)}`,
        mathml: `<mrow>${ml.mathml(left)}<mo>=</mo>${ml.mathml(equation.value)}</mrow>`
    };
}

/**
 * @brief 数式関数の全代入式をLaTeXのaligned環境で表す。
 * @param fn 表示する数式関数。
 * @return 表示用区切り記号を含まないLaTeX数式。空の関数は空文字列。
 */
export function formatTensorMath(fn: TensorFunction): string {
    const equations = fn.equations.map(equation => formatTensorEquation(equation).latex.replace(" = ", " &= "));
    return equations.length ? `\\begin{aligned}\n${equations.join(" \\\\\n")}\n\\end{aligned}` : "";
}

/**
 * @brief 未計算の部分微分をLaTeXで表し、実際の微分は行わない。
 * @param expression 分子に置く式。
 * @param variable 分母に置く微分対象のload式。
 * @return 部分微分のLaTeX。
 */
export function formatTensorPartialDerivative(expression: TensorExpression, variable: TensorExpression): string {
    const formatter = new MathFormatter();
    return `\\frac{\\partial\\left(${formatter.latex(expression)}\\right)}{\\partial ${formatter.latex(variable)}}`;
}
