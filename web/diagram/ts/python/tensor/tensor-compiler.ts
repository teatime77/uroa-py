/**
 * @file tensor-compiler.ts
 * @brief 層の解析・微分・簡約・数式表示の公開入口と、後続のC++生成の未実装本体。
 * @details 解析はtensor-source.ts、微分はtensor-autodiff.ts、簡約はtensor-simplify.ts、表示はtensor-latex.tsが担当する。
 */
import { TensorVariable } from "./tensor-ir";
import type { NumericKernelProgram } from "../kernel-ir";
import type { TensorDerivationRecorder, TensorDerivationReport } from "./tensor-derivation";
import type { BatchedTensorFunction, DifferentiatedFunction, LayerDefinition, TensorFunction } from "./tensor-ir";
import { batchTensorFunction, batchMeanLoss, composeTensorFunctions, ReverseModeDifferentiator } from "./tensor-autodiff";
import { TensorSimplifier } from "./tensor-simplify";
export { TensorSimplifier, sameTensorExpression } from "./tensor-simplify";
export { formatTensorMath } from "./tensor-latex";
export { parseLayerSource, parseLayerDefinition, parseTensorFunction, parseScalarFunction, inlineScalarFunction } from "./tensor-source";
export { batchTensorFunction, batchMeanLoss, composeTensorFunctions, createSquaredErrorLoss, differentiateScalarFunction, ReverseModeDifferentiator } from "./tensor-autodiff";

/**
 * @brief 既存の型付きKernel IRと、数値呼出しから参照する数学組込みの宣言。
 */
export interface TensorKernelProgram {
    /**
     * @brief 各式を独立のカーネルへ変換した、既存kernel-ir.tsの型付きIR。
     */
    readonly ir: NumericKernelProgram;
    /**
     * @brief irのcall.nameで参照し、C++ではstd::exp・std::tanhを呼ぶ。
     */
    readonly mathFunctions: readonly ("exp" | "tanh")[];
}

/**
 * @brief 簡約した数式をKernel IRへ変換する。出力は行優先で走査し、総和は直列ループとする。
 * @details 全配列の添字はここで平坦化する。sigmoidはexpと四則演算、relu・selectは比較とifへ変換する。
 * sigmoidは引数の正負でexpへ渡す式を分け、有限な大きい負の入力でもオーバーフローを避ける。
 * 現在のkernel-c.tsには数学組込みを追加せず、このIRは新しいCppKernelGeneratorで扱う。
 * 初期版は数式簡約までとし、融合・並列化・メモリー再利用で計算順序を変えない。
 * @remarks 現在は未実装エラーを送出する。
 * @param fn 簡約済みの添字付き数式関数。
 * @return 添字を平坦化したKernel IRと必要な数学組込みの一覧。
 */
export function lowerTensorFunction(fn: TensorFunction): TensorKernelProgram {
    throw new Error("未実装: lowerTensorFunction");
}

/**
 * @brief 簡約前までの解析結果。C++生成・LaTeX表示を通さず、生成された逆伝播IRを確認できる。
 */
export interface TensorAnalysis {
    /**
     * @brief 1件分のPython層定義。
     */
    readonly layer: LayerDefinition;
    /**
     * @brief バッチ化した層と変数の対応。
     */
    readonly batch: BatchedTensorFunction;
    /**
     * @brief 学習時だけ存在する、バッチ平均したスカラー損失の関数。
     */
    readonly loss?: TensorFunction;
    /**
     * @brief 簡約前の自動微分結果。
     */
    readonly differentiated: DifferentiatedFunction;
}

/**
 * @brief 各段階の数式を保持するコンパイル結果。簡約前後と元の層定義を確認できる。
 */
export interface TensorCompilation extends TensorAnalysis {
    /**
     * @brief C++生成に使用する、簡約後の自動微分結果。
     */
    readonly simplified: DifferentiatedFunction;
    /**
     * @brief 同じ微分・簡約処理から作る導出表示用のレポート。記録を指定した場合に格納する。
     */
    readonly derivation?: TensorDerivationReport;
}

/**
 * @brief 数式中の配列と、自動生成するC++データのメンバーの対応。
 */
export interface CppTensorBinding {
    /**
     * @brief バッチ化・微分後の配列変数。
     */
    readonly tensor: TensorVariable;
    /**
     * @brief C++予約語・名前の重複を避けたメンバー名。
     */
    readonly memberName: string;
}

/**
 * @brief モデル固有のC++宣言・実装と、その生成元を一組にした成果物。
 */
export interface CppTensorArtifact {
    /**
     * @brief 元位置・簡約前後の数式を含む生成元。
     */
    readonly compilation: TensorCompilation;
    /**
     * @brief 元のPythonクラス名を基にした、完全修飾されたC++クラス名。
     */
    readonly className: string;
    /**
     * @brief 入出力・パラメーター・保存値・必要な中間勾配の配列メンバー。
     */
    readonly tensors: readonly CppTensorBinding[];
    /**
     * @brief 簡約済み順伝播の層部分。
     */
    readonly forward: TensorKernelProgram;
    /**
     * @brief 学習時だけ存在する、簡約済み順伝播の損失部分。
     */
    readonly loss?: TensorKernelProgram;
    /**
     * @brief 簡約済み逆伝播。全結合層専用の手書き式は使わない。
     */
    readonly backward: TensorKernelProgram;
    /**
     * @brief モデル固有の配列・コンストラクター・forward/backward等を宣言するヘッダー。
     */
    readonly header: string;
    /**
     * @brief model.hをincludeし、ヘッダーに対応する関数本体を生成したC++17の翻訳単位。
     */
    readonly source: string;
}

/**
 * @brief runtime/tensor/include/tensor.hのCPU配列を使う、モデル固有のC++を生成する。
 */
export class CppKernelGenerator {
    /**
     * @brief 簡約済み順伝播から層と損失の式を依存順に分け、逆伝播もlowerTensorFunctionで変換する。
     * @details 必要な入力・教師値・重み・中間値・外部出力勾配・中間勾配のメンバーを数式から列挙する。
     * 固定形状の配列を確保するコンストラクター、forward、backwardを生成する。
     * lossがある場合は計算値を返すfloat loss()も生成する。外部出力勾配はその場合不要。
     * backwardは各勾配を上書きし、計算中に確保しない。保存値は同じforwardの値を使用する。
     * 正規化の係数は損失の式から導く。重み更新・CUDA・VM接続は生成しない。
     * @param compilation 簡約まで完了した数式と、元の層・バッチの情報。
     * @return ヘッダー、C++本体、変数の対応、比較用のIR。
     * @remarks 現在は未実装エラーを送出する。
     */
    generate(compilation: TensorCompilation): CppTensorArtifact {
        throw new Error("未実装: CppKernelGenerator.generate");
    }
}

/**
 * @brief 層をバッチ化し、外部出力勾配からの逆伝播を生成する。微分対象は層の入力とパラメーター。
 * @details 順伝播→バッチ化→differentiate→simplifyDerivative→C++生成の順に処理する。
 * @param layer parseLayerDefinitionで解析した1件分の層。
 * @param batchSize バッチ件数B。
 * @return コンパイル・ロードは行わず、生成ソースと途中の数式を返す。
 */
export function compileLayerBatch(layer: LayerDefinition, batchSize: number): CppTensorArtifact {
    const analysis = analyzeLayerBatch(layer, batchSize);
    const simplified = new TensorSimplifier().simplifyDerivative(analysis.differentiated);
    return new CppKernelGenerator().generate({ ...analysis, simplified });
}

/**
 * @brief 層の出力勾配を外部入力として、バッチ化・自動微分までを実行する。簡約・生成は行わない。
 * @param layer 解析済みの1件分の層定義。
 * @param batchSize 固定の正の整数のバッチ件数。
 * @param derivation 微分過程の記録先。省略時は記録しない。
 * @return バッチ化した順伝播と、外部出力勾配から生成した簡約前の逆伝播。
 */
export function analyzeLayerBatch(layer: LayerDefinition, batchSize: number,
    derivation?: TensorDerivationRecorder): TensorAnalysis {
    const batch = batchTensorFunction(layer.forward, batchSize, layer.parameters);
    const outputGradients = batch.forward.outputs.map(output => ({
        output,
        gradient: new TensorVariable(output.name + "Gradient", output.shape, output.charPos)
    }));
    const differentiated = new ReverseModeDifferentiator().differentiate(
        batch.forward, outputGradients, batchDifferentiationInputs(layer, batch), derivation);
    return { layer, batch, differentiated };
}

/**
 * @brief 層をバッチ化し、batchMeanLossで損失を作り、結合してからgradientで自動微分する。
 * @details 簡約・C++生成はcompileLayerBatchと共通。表示する損失とその微分の正規化を一致させる。
 * 微分対象はバッチ化した層の入力と共有パラメーターで、損失側の教師値は対象にしない。
 * @param layer 利用者が順伝播だけを記述した1件分の層。
 * @param sampleLoss 層の出力を同じ変数で参照する、1件分のスカラー損失。
 * @param batchSize バッチ件数B。
 * @return 順伝播・損失・逆伝播を自動生成する成果物。実行や重み更新はしない。
 */
export function compileTrainingBatch(layer: LayerDefinition, sampleLoss: TensorFunction,
    batchSize: number): CppTensorArtifact {
    const analysis = analyzeTrainingBatch(layer, sampleLoss, batchSize);
    const simplified = new TensorSimplifier().simplifyDerivative(analysis.differentiated);
    return new CppKernelGenerator().generate({ ...analysis, simplified });
}

/**
 * @brief 二乗誤差などの1件分の損失をバッチ平均し、自動微分まで進める。数値計算や重み更新はしない。
 * @param layer 解析済みの1件分の層定義。
 * @param sampleLoss 層の変数を同じインスタンスで参照する1件分のスカラー損失。
 * @param batchSize 固定の正の整数のバッチ件数。
 * @param derivation 微分過程の記録先。省略時は記録しない。
 * @return バッチ化した層、平均損失、その損失から生成した簡約前の逆伝播。
 */
export function analyzeTrainingBatch(layer: LayerDefinition, sampleLoss: TensorFunction,
    batchSize: number, derivation?: TensorDerivationRecorder): TensorAnalysis {
    const batch = batchTensorFunction(layer.forward, batchSize, layer.parameters);
    const loss = batchMeanLoss(sampleLoss, batch);
    const forward = composeTensorFunctions(batch.forward, loss);
    const differentiated = new ReverseModeDifferentiator().gradient(
        forward, batchDifferentiationInputs(layer, batch), derivation);
    return { layer, batch, loss, differentiated };
}

/**
 * @brief 層の入力と共有パラメーターを、バッチ化後の微分対象へ対応付ける。
 * @param layer 入力と共有パラメーターを取得する元の層。
 * @param batch 元の変数とバッチ化後の変数の対応。
 * @return 層の入力、共有パラメーターの順に並べたバッチ化後の微分対象。
 */
function batchDifferentiationInputs(layer: LayerDefinition, batch: BatchedTensorFunction): TensorVariable[] {
    return [...layer.inputs, ...layer.parameters].map(input => {
        const binding = batch.bindings.find(item => item.original === input);
        if (!binding) {
            throw new Error(`バッチ化した入力がありません: ${input.name}`);
        }
        return binding.batched;
    });
}
