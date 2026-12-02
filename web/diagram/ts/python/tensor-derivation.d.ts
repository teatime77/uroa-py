/**
 * @file tensor-derivation.d.ts
 * @brief MkFnと同様に、順伝播から逆伝播・簡約までの導出を記録してLaTeXで表示するための宣言。
 * @details 数式処理・記録・表示の実装はまだなく、CLIやWebの実行経路にも接続しない。
 */
import type { IndexVariable, TensorEquation, TensorExpression, TensorFunction, TensorVariable } from "./tensor-ir";

/**
 * @brief 連鎖律から局所微分、複数の寄与の集計、最終簡約までの表示段階。
 */
export type TensorDerivationStage = "chain-rule" | "substitute-forward" | "simplify-substitution"
    | "differentiate" | "simplify-derivative" | "combine-contributions" | "simplify-total";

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
     * @brief 連鎖律→定義式代入→置換式の簡約→微分→微分結果の簡約の順の式。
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
 * 現在は宣言のみ。tensor-autodiff.tsとtensor-compiler.tsの簡約器へ記録処理を追加する段階で実装する。
 */
export declare class TensorDerivationRecorder {
    /**
     * @brief 記録順に保持する各勾配の導出。
     */
    private gradients: TensorGradientDerivation[];

    /**
     * @brief 空の記録先を作る。
     */
    constructor();

    /**
     * @brief 微分器が求めた1変数分の局所的な導出と寄与の合計を記録する。
     * @param derivation 中間変数を含む、1変数分の勾配の導出。
     */
    recordGradient(derivation: TensorGradientDerivation): void;

    /**
     * @brief 簡約器が、既に記録した対象のresultStepsへ簡約段階を追加する。
     * @param target 簡約段階を追加する元の変数。
     * @param step 寄与の合計を簡約した導出段階。
     */
    recordSimplification(target: TensorVariable, step: TensorDerivationStep): void;

    /**
     * @brief 記録した導出と最終数式を一組にする。後の記録で既存レポートの配列を変更しない。
     * @param title 層名などのタイトル。
     * @param forward 微分の入力となった順伝播・損失の数式。
     * @param backward 最後に簡約した逆伝播の数式。
     * @return 順伝播、各勾配の導出、最終逆伝播を含むレポート。
     */
    createReport(title: string, forward: TensorFunction, backward: TensorFunction): TensorDerivationReport;
}

/**
 * @brief 共通の数式IRを、区切り記号のないLaTeX数式へ変換する。
 * @param expression LaTeXへ変換する共通IRの式。
 * @return 表示用区切り記号を含まないLaTeX数式。
 */
export declare function formatTensorExpression(expression: TensorExpression): string;

/**
 * @brief 微分を実行せず、まだ計算していない部分微分をLaTeXで表す。
 * @param expression 分子に置く式または順伝播先の配列要素。
 * @param variable 分母に置く、微分対象のload式。
 * @return 部分微分のLaTeX。数値計算用の式は作らない。
 */
export declare function formatTensorPartialDerivative(expression: TensorExpression,
    variable: TensorExpression): string;

/**
 * @brief 記録済みの導出を、CLIとWebが共通に使うLaTeX・HTMLへ整形する。
 */
export declare class TensorDerivationRenderer {
    /**
     * @brief 順伝播、対象ごとの各段階、最終逆伝播の順にLaTeX本文を作る。
     * @param report 同じ計算から記録した導出。
     * @return derivation.texへ保存する本文。TeXコンパイラーやファイル操作は使わない。
     */
    toLatex(report: TensorDerivationReport): string;

    /**
     * @brief 旧MkFnのHTMLと同様に、日本語の段階見出しとMathJax用数式を持つHTML全体を作る。
     * @param report 表示する導出。
     * @param mathJaxScriptPath HTMLから参照する、同梱MathJaxの相対パス。
     * @return derivation.htmlへ保存するHTML。タイトル・説明・属性値はHTML用にエスケープする。
     * @remarks 外部CDNへの接続、HTTPサーバー起動、ブラウザー操作は行わない。
     */
    toHtml(report: TensorDerivationReport, mathJaxScriptPath: string): string;
}
