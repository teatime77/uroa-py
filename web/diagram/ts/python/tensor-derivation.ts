/**
 * @file tensor-derivation.ts
 * @brief 自動微分と簡約の導出を記録し、LaTeXとオフラインで開けるHTMLへ整形する。
 */
import type { IndexVariable, TensorEquation, TensorFunction, TensorVariable } from "./tensor-ir";
import {
    escapeTensorHtml, escapeTensorLatex, formatTensorEquation, formatTensorMath
} from "./tensor-latex";
export { formatTensorExpression, formatTensorPartialDerivative } from "./tensor-latex";

/**
 * @brief 連鎖律から局所微分、複数の寄与の集計、最終簡約までの表示段階。
 */
export type TensorDerivationStage = "chain-rule" | "substitute-forward" | "simplify-substitution"
    | "differentiate" | "reindex" | "simplify-derivative" | "combine-contributions" | "simplify-total";

/**
 * @brief 実際の変換直後に記録する、導出の1段階。
 * @details 記録するLaTeXは表示用の文字列であり、数値計算用の別IRとして使用・再解析しない。
 * 部分微分が未計算の段階も含むため、計算可能なTensorExpressionとは区別して保持する。
 */
export interface TensorDerivationStep {
    /**
     * @brief この式を得た処理段階。
     */
    readonly stage: TensorDerivationStage;
    /**
     * @brief 置換や簡約の意味を説明する日本語の文章。
     */
    readonly explanation: string;
    /**
     * @brief この段階の等式全体。$$などの表示用区切りは付けない。
     */
    readonly latex: string;
    /**
     * @brief 同じ処理時点のIRからフレームワークが作る、表示専用のMathML断片。
     * @details LaTeXを再解析せずHTMLに数式を表示するために使う。計算用の別IRではない。
     */
    readonly mathml?: string;
    /**
     * @brief 由来となるPython式のUTF-16位置。由来がない場合だけ-1。
     */
    readonly charPos: number;
}

/**
 * @brief ある変数の使用箇所から戻る1個の寄与の導出。
 * @details 同じ代入文の左右などで同じ変数を複数回使う場合も、別の寄与として配列に残す。
 */
export interface TensorContributionDerivation {
    /**
     * @brief その変数を使用している順伝播の代入式。
     */
    readonly sourceEquation: TensorEquation;
    /**
     * @brief 使用箇所の元位置。同じ式を参照していても、寄与をこの位置だけで重複排除しない。
     */
    readonly referenceCharPos: number;
    /**
     * @brief 各入力位置への連鎖律と局所微分、勾配の添字への対応付けを行った実際の順序の式。
     */
    readonly steps: readonly TensorDerivationStep[];
}

/**
 * @brief 入力・パラメーター・中間変数1個について、勾配を求める導出をまとめる。
 */
export interface TensorGradientDerivation {
    /**
     * @brief 勾配を求める元の変数。外部へ返す勾配の対象だけでなく中間変数も記録する。
     */
    readonly target: TensorVariable;
    /**
     * @brief 対応する勾配変数。
     */
    readonly gradient: TensorVariable;
    /**
     * @brief 勾配の左辺を表す軸順の自由添字。スカラーは空配列。
     */
    readonly indices: readonly IndexVariable[];
    /**
     * @brief 各使用箇所からの寄与。使用箇所の順序を保つ。
     */
    readonly contributions: readonly TensorContributionDerivation[];
    /**
     * @brief 寄与の合計と、その合計を簡約する過程。寄与がない場合の0も明示する。
     */
    readonly resultSteps: readonly TensorDerivationStep[];
}

/**
 * @brief 順伝播、変数ごとの導出、簡約済み逆伝播を同じ計算から作った表示用レポート。
 */
export interface TensorDerivationReport {
    /**
     * @brief 層名などの表示用タイトル。
     */
    readonly title: string;
    /**
     * @brief 導出の出発点となる順伝播。学習用の場合は損失も含める。
     */
    readonly forward: TensorFunction;
    /**
     * @brief 中間変数を含む、各勾配の導出。
     */
    readonly gradients: readonly TensorGradientDerivation[];
    /**
     * @brief 簡約後の逆伝播。コード生成へ渡す数式と同じものを使用する。
     */
    readonly backward: TensorFunction;
}

/**
 * @brief 微分器と簡約器が同じコンパイル中に使う記録先。コンパイルごとに1個作る。
 * @details 最終式から途中の式を推定せず、処理時点のLaTeXを保存する。共有の大域状態やDOMを使わない。
 * tensor-autodiff.tsとtensor-simplify.tsが実際に行った処理を記録する。
 */
export class TensorDerivationRecorder {
    /**
     * @brief 記録順に保持する各勾配の導出。
     */
    private gradients: TensorGradientDerivation[];

    /**
     * @brief 空の記録先を作る。
     */
    constructor() {
        this.gradients = [];
    }

    /**
     * @brief 微分器が求めた1変数分の局所的な導出と寄与の合計を記録する。
     * @param derivation 中間変数を含む、1変数分の勾配の導出。
     */
    recordGradient(derivation: TensorGradientDerivation): void {
        this.gradients.push({
            ...derivation, indices: [...derivation.indices],
            contributions: derivation.contributions.map(contribution => ({ ...contribution, steps: [...contribution.steps] })),
            resultSteps: [...derivation.resultSteps]
        });
    }

    /**
     * @brief 簡約器が、既に記録した対象のresultStepsへ簡約段階を追加する。
     * @param target 簡約した勾配の変数、または対応する元の変数。
     * @param step 寄与の合計を簡約した導出段階。
     */
    recordSimplification(target: TensorVariable, step: TensorDerivationStep): void {
        const index = this.gradients.findIndex(item => item.target === target || item.gradient === target);
        if (index < 0) {
            throw new Error(`簡約を記録する勾配がありません: ${target.name}`);
        }
        const previous = this.gradients[index];
        this.gradients[index] = { ...previous, resultSteps: [...previous.resultSteps, { ...step }] };
    }

    /**
     * @brief 記録した導出と最終数式を一組にする。後の記録で既存レポートの配列を変更しない。
     * @param title 層名などのタイトル。
     * @param forward 微分の入力となった順伝播・損失の数式。
     * @param backward 最後に簡約した逆伝播の数式。
     * @return 順伝播、各勾配の導出、最終逆伝播を含むレポート。
     */
    createReport(title: string, forward: TensorFunction, backward: TensorFunction): TensorDerivationReport {
        return {
            title, forward, backward,
            gradients: this.gradients.map(item => ({
                ...item, indices: [...item.indices],
                contributions: item.contributions.map(contribution => ({ ...contribution, steps: contribution.steps.map(step => ({ ...step })) })),
                resultSteps: item.resultSteps.map(step => ({ ...step }))
            }))
        };
    }
}

/**
 * @brief MathML断片をブラウザー標準の表示用math要素で囲む。
 * @param fragment IRから生成したMathML断片。
 * @return 外部スクリプトを必要としない表示用要素。
 */
function displayMath(fragment: string): string {
    return `<div class="math"><math xmlns="http://www.w3.org/1998/Math/MathML" display="block">${fragment}</math></div>`;
}

/**
 * @brief 導出の1段階を、数式とコピー用LaTeXを持つHTMLへ変換する。
 * @param step 実際の変換時点で記録した表示用の段階。
 * @return 説明、MathML数式、エスケープしたLaTeXを持つHTML。
 */
function stepHtml(step: TensorDerivationStep): string {
    return `<p>${escapeTensorHtml(step.explanation)}</p>${step.mathml ? displayMath(step.mathml) : ""}<details><summary>LaTeX</summary><pre>${escapeTensorHtml(step.latex)}</pre></details>`;
}

/**
 * @brief 記録済みの導出を、CLIとWebが共通に使うLaTeX・HTMLへ整形する。
 */
export class TensorDerivationRenderer {
    /**
     * @brief 順伝播、対象ごとの各段階、最終逆伝播の順にLaTeX本文を作る。
     * @param report 同じ計算から記録した導出。
     * @return derivation.texへ保存する本文。TeXコンパイラーやファイル操作は使わない。
     */
    toLatex(report: TensorDerivationReport): string {
        const parts = [
            `% UTF-8のLaTeX本文。日本語対応の文書へ取り込んで使用する。`,
            `\\section*{${escapeTensorLatex(report.title)}}`,
            `\\subsection*{順伝播・損失}`, `\\[\n${formatTensorMath(report.forward)}\n\\]`
        ];
        for (const gradient of report.gradients) {
            parts.push(`\\subsection*{${escapeTensorLatex(gradient.target.name)}の勾配}`);
            for (const [index, contribution] of gradient.contributions.entries()) {
                parts.push(`\\paragraph{使用箇所 ${index + 1}}`, `\\[${formatTensorEquation(contribution.sourceEquation).latex}\\]`);
                for (const step of contribution.steps) {
                    parts.push(`${escapeTensorLatex(step.explanation)}`, `\\[${step.latex}\\]`);
                }
            }
            for (const step of gradient.resultSteps) {
                parts.push(`${escapeTensorLatex(step.explanation)}`, `\\[${step.latex}\\]`);
            }
        }
        parts.push(`\\subsection*{簡約後の逆伝播}`, `\\[\n${formatTensorMath(report.backward)}\n\\]`);
        return parts.join("\n\n") + "\n";
    }

    /**
     * @brief 日本語の段階見出しと数式を持つHTML全体を作る。
     * @details 表示にはブラウザー標準のMathMLを使い、各式のLaTeXも展開・コピーできる。
     * MathJaxの同梱・外部CDN・HTTPサーバーを必要とせず、生成ファイルを直接開ける。
     * @param report 表示する導出。
     * @return derivation.htmlへ保存するHTML。タイトル・説明・属性値はHTML用にエスケープする。
     * @remarks 外部CDNへの接続、HTTPサーバー起動、ブラウザー操作は行わない。
     */
    toHtml(report: TensorDerivationReport): string {
        const sections = [`<h1>${escapeTensorHtml(report.title)}</h1>`, "<h2>順伝播・損失</h2>"];
        for (const equation of report.forward.equations) {
            const formatted = formatTensorEquation(equation);
            sections.push(displayMath(formatted.mathml));
        }
        for (const gradient of report.gradients) {
            sections.push(`<h2>${escapeTensorHtml(gradient.target.name)}の勾配</h2>`);
            for (const [index, contribution] of gradient.contributions.entries()) {
                sections.push(`<details open><summary>使用箇所 ${index + 1}</summary>`, displayMath(formatTensorEquation(contribution.sourceEquation).mathml));
                sections.push(...contribution.steps.map(stepHtml), "</details>");
            }
            sections.push(...gradient.resultSteps.map(stepHtml));
        }
        sections.push("<h2>簡約後の逆伝播</h2>");
        for (const equation of report.backward.equations) {
            const formatted = formatTensorEquation(equation);
            sections.push(displayMath(formatted.mathml), `<details><summary>LaTeX</summary><pre>${escapeTensorHtml(formatted.latex)}</pre></details>`);
        }
        return `<!DOCTYPE html>
<html lang="ja"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>${escapeTensorHtml(report.title)}</title>
<style>body{font-family:system-ui,sans-serif;max-width:1100px;margin:2rem auto;padding:0 1rem;line-height:1.7}h2{border-bottom:1px solid #ccc;padding-top:1rem}details{margin:1rem 0;padding:.5rem;border:1px solid #ddd}summary{cursor:pointer}.math,pre{overflow-x:auto;padding:.8rem}math{font-size:1.15rem}pre{background:#f5f5f5}</style>
</head><body>${sections.join("\n")}</body></html>\n`;
    }
}
