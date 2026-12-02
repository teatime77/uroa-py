/**
 * @file tensor-ir.ts
 * @brief Pythonの層定義、添字付き数式、バッチ化、自動微分の内部表現の宣言。
 * @details tensor-source.tsが既存Parserから構築し、tensor-autodiff.tsがバッチ化と逆伝播の生成に使う。
 * 実データは保持せず、通常VMの実行経路にはまだ接続しない。
 */

/**
 * @brief コンパイル時のfloat32配列。同一変数は同じインスタンスで参照し、実データは所有しない。
 * @details shape=[]はスカラー1要素。各軸長と要素数は正の整数かつ2^31-1以下とする。
 * 1件分の配列はバッチ化時に[B,...shape]へ変換する。共有パラメーターの形状は変えない。
 */
export class TensorVariable {
    /**
     * @brief Pythonのフィールド名または生成した変数名。C++の識別名とは分離する。
     */
    readonly name: string;
    /**
     * @brief 固定の軸長。バッチ化後は物理的な配列の形状を表す。
     */
    readonly shape: readonly number[];
    /**
     * @brief 元ソースのUTF-16位置。由来のある生成変数はその位置、由来がない場合だけ-1。
     */
    readonly charPos: number;

    /**
     * @brief 名前・形状・元位置を保持する。形状配列を複製し、その後は変更しない。
     * @param name Pythonのフィールド名または生成した変数名。
     * @param shape 固定の軸長。空配列はスカラー。
     * @param charPos 元ソースのUTF-16位置。由来がない場合は-1。
     */
    constructor(name: string, shape: readonly number[], charPos: number) {
        this.name = name;
        this.shape = [...shape];
        this.charPos = charPos;
    }
}

/**
 * @brief 自由添字または総和の束縛添字。同名でもインスタンスが異なれば別の添字とする。
 */
export class IndexVariable {
    /**
     * @brief 数式表示に用いる添字名。
     */
    readonly name: string;
    /**
     * @brief 0以上extent未満を走る、正の整数の範囲。
     */
    readonly extent: number;

    /**
     * @brief 添字名と固定の範囲を保持する。
     * @param name 数式表示に使う添字名。
     * @param extent 0以上extent未満を走る、正の整数の範囲。
     */
    constructor(name: string, extent: number) {
        this.name = name;
        this.extent = extent;
    }
}

/**
 * @brief フレームワークが計算と微分の規則を持つ単項関数。利用者による導関数の指定は不要。
 */
export type TensorScalarFunction = "exp" | "sigmoid" | "tanh" | "relu";

/**
 * @brief 数式の共通表現。微分・簡約・生成で同じ型を使い、式自身に係数フィールドを持たせない。
 * @details 3*xはbinary("*", constant(3), load(x))、-xはnegate(load(x))で表す。
 * 同じ子の参照は共有できるが、同じ演算の左右など入力位置が異なる使用は別の寄与として扱う。
 * loadは全軸の相異なる直接の添字だけを許す。対角参照は未対応。
 * sumはindexを束縛し、他の演算は自由添字を引き継ぐ。
 * selectはcondition > 0の場合だけpositiveを評価し、それ以外はotherwiseを評価する。
 * 一般の制御分岐、添字計算、部分更新、実行時の形状変更は初期対象外。
 */
export type TensorExpression = {
    /**
     * @brief 元の式のUTF-16位置。微分・簡約後も由来のある位置を保持する。
     */
    readonly charPos: number;
} & (
    { readonly kind: "constant"; readonly value: number }
    | { readonly kind: "load"; readonly tensor: TensorVariable; readonly indices: readonly IndexVariable[] }
    | { readonly kind: "negate"; readonly value: TensorExpression }
    | {
        readonly kind: "binary";
        readonly operator: "+" | "-" | "*" | "/";
        readonly left: TensorExpression;
        readonly right: TensorExpression;
    }
    | { readonly kind: "sum"; readonly index: IndexVariable; readonly value: TensorExpression }
    | { readonly kind: "call"; readonly name: TensorScalarFunction; readonly argument: TensorExpression }
    | {
        readonly kind: "select";
        readonly condition: TensorExpression;
        readonly positive: TensorExpression;
        readonly otherwise: TensorExpression;
    }
);

/**
 * @brief 配列の全要素を定義する1本の式。indicesはoutputの軸順の相異なる自由添字。
 * @details 右辺の自由添字はindicesに含まれ、右辺からoutput自身を参照しない。
 * 同じ配列への定義は関数内で1回だけとする。スカラー出力のindicesは空配列。
 */
export interface TensorEquation {
    /**
     * @brief 計算結果の変数。
     */
    readonly output: TensorVariable;
    /**
     * @brief 出力の各軸を走る添字。
     */
    readonly indices: readonly IndexVariable[];
    /**
     * @brief 各要素に代入する値。
     */
    readonly value: TensorExpression;
    /**
     * @brief 元の代入文のUTF-16位置。
     */
    readonly charPos: number;
}

/**
 * @brief 副作用のない数式関数。中間変数を保持し、入力を変更せず依存順に式を評価する。
 */
export interface TensorFunction {
    /**
     * @brief 数式表示と生成名の基になる名前。
     */
    readonly name: string;
    /**
     * @brief 呼出し元が値を渡す変数。
     */
    readonly inputs: readonly TensorVariable[];
    /**
     * @brief 各式はinputsまたは先行する式の出力だけを参照する。
     */
    readonly equations: readonly TensorEquation[];
    /**
     * @brief 外部へ返す変数。入力またはequationsの出力を指定する。
     */
    readonly outputs: readonly TensorVariable[];
}

/**
 * @brief MkFnと同様にPythonクラスの__init__とforwardから読み取った、1件分の層定義。
 * @details 全結合層ではx[X]・w[Y,X]・b[Y]、中間u[Y]、出力y[Y]となるが、名前や式は固定しない。
 * forwardの各代入を数式として解析し、全結合層の式に一致するかを特別扱いで判定しない。
 */
export interface LayerDefinition {
    /**
     * @brief Pythonクラス名。
     */
    readonly name: string;
    /**
     * @brief クラス宣言のUTF-16位置。
     */
    readonly charPos: number;
    /**
     * @brief __init__の引数を束縛して求めたself.X・self.Yなどの整数値。
     */
    readonly shapeValues: ReadonlyMap<string, number>;
    /**
     * @brief 1件分の読取り専用入力。解析時にフィールド名で指定する。
     */
    readonly inputs: readonly TensorVariable[];
    /**
     * @brief 1件分の出力。解析時にフィールド名で指定する。
     */
    readonly outputs: readonly TensorVariable[];
    /**
     * @brief forwardで読み、書き換えない配列のうち、inputs以外の共有パラメーター。
     */
    readonly parameters: readonly TensorVariable[];
    /**
     * @brief 入力とパラメーターから中間値・出力を定義する順伝播。
     */
    readonly forward: TensorFunction;
}

/**
 * @brief 1件分の変数とバッチ化後の変数の対応。
 */
export interface TensorBatchBinding {
    /**
     * @brief バッチ化前の変数。
     */
    readonly original: TensorVariable;
    /**
     * @brief バッチ軸を追加した変数。共有パラメーターはoriginal自身。
     */
    readonly batched: TensorVariable;
}

/**
 * @brief 1件分の数式へ明示的なバッチ軸を追加した結果。
 */
export interface BatchedTensorFunction {
    /**
     * @brief 正の整数のバッチ件数B。
     */
    readonly batchSize: number;
    /**
     * @brief 元の入力・中間値・出力すべての対応。
     */
    readonly bindings: readonly TensorBatchBinding[];
    /**
     * @brief 各軸長と要素数がi32に収まる、バッチ化した順伝播。
     */
    readonly forward: TensorFunction;
}

/**
 * @brief 外部から与える出力勾配。微分器はこれを使って入力側への寄与を作る。
 */
export interface TensorOutputGradient {
    /**
     * @brief 元の数式関数の出力。
     */
    readonly output: TensorVariable;
    /**
     * @brief outputと同じ形状の、逆伝播の読取り専用入力。
     */
    readonly gradient: TensorVariable;
}

/**
 * @brief 微分対象の入力と、その勾配。
 */
export interface TensorGradient {
    /**
     * @brief 微分対象。元の数式関数の入力。
     */
    readonly input: TensorVariable;
    /**
     * @brief inputと同じ形状の勾配。
     */
    readonly gradient: TensorVariable;
}

/**
 * @brief 順伝播と、同じ数式表現で自動生成する逆伝播。
 */
export interface DifferentiatedFunction {
    /**
     * @brief 必要な中間値をoutputsへ追加した順伝播。
     */
    readonly forward: TensorFunction;
    /**
     * @brief 元の入力・保存値・外部出力勾配を読み、要求した勾配を返す逆伝播。
     */
    readonly backward: TensorFunction;
    /**
     * @brief 外部から与える出力勾配。スカラー損失の勾配を1とする場合は空配列。
     */
    readonly outputGradients: readonly TensorOutputGradient[];
    /**
     * @brief 逆伝播まで保持する中間値。forward.outputsに含まれる。
     */
    readonly savedValues: readonly TensorVariable[];
    /**
     * @brief 要求順の勾配。共有入力への各寄与は加算し、1個の勾配にまとめる。
     */
    readonly gradients: readonly TensorGradient[];
}
