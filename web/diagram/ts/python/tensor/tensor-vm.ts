/**
 * @file tensor-vm.ts
 * @brief 簡約済みの層をPython VMの制御コードとCPUカーネルへ接続する。
 * @details 数式の解析・微分・簡約は既存処理を使い、このファイルは実行接続だけを扱う。
 * カーネルと登録表はC++ソースとして返す。ホストのビルド・起動は呼出し元が担当する。
 */
import { App, BlockStatement, ClassDefinition, ConstNum, Fn, KeywordArgument, Module, RefVar, Term } from "../syntax";
import { analyzePython, resolvePython } from "../semantic";
import type { DeviceApi, PythonAnalysis } from "../semantic";
import type { PythonKernelFunction } from "../kernel";
import { parsePython } from "../parser";
import { parseLayerDefinition } from "./tensor-source";
import { generateCpuBytecode } from "../bytecode";
import type { NumericKernelEntry } from "../kernel-c";
import type { TensorCompilation } from "./tensor-compiler";
import type { TensorExpression, TensorFunction, TensorVariable } from "./tensor-ir";
import { generateTensorVmCpp } from "./tensor-vm-cpp";

/**
 * @brief VMと生成C++で共通に扱う配列の入出力区分。
 */
export type TensorVmAccess = "input" | "output";

/**
 * @brief 数式の配列とVM側フィールドの対応。
 * @details 論理形状はtensor.shapeを正本とし、VMでは行優先の1次元float32配列にする。
 * shape=[]のスカラーは長さ1。数値データはVMだけが所有し、C++のTensorは別途確保しない。
 */
export interface TensorVmArray {
    /**
     * @brief 元の論理形状と同一性を保持する数式の変数。
     */
    readonly tensor: TensorVariable;
    /**
     * @brief 予約語と名前の衝突を避けた、生成Pythonクラスのフィールド名。
     */
    readonly fieldName: string;
    /**
     * @brief 物理配列の要素数。1以上INT32_MAX以下。スカラーは1。
     */
    readonly elements: number;
}

/**
 * @brief 生成カーネルの配列引数と、その入出力区分。
 */
export interface TensorVmArgument {
    /**
     * @brief 受け渡すVM配列。
     */
    readonly array: TensorVmArray;
    /**
     * @brief Inputは読取り専用、Outputは呼出しごとに全要素を上書きする。
     */
    readonly access: TensorVmAccess;
}

/**
 * @brief 数式関数とCPUカーネルID・引数順の対応。
 * @details runtime/tensor/include/tensor_vm.hのVmTensorKernelへ変換する。
 * launchのnは1固定で、function内部の固定形状ループが1バッチ全体を計算する。
 * カーネル呼出し自体の戻り値はNone。スカラー損失も出力配列へ書き込む。
 */
export interface TensorVmKernel {
    /**
     * @brief 生成集合内で一意の非0 uint16 ID。順伝播・損失・逆伝播の順に割り当てる。
     */
    readonly id: number;
    /**
     * @brief 生成Pythonのlaunchで静的に解決するカーネル名。
     */
    readonly name: string;
    /**
     * @brief 簡約済みの数式関数。利用者に逆伝播を書かせず、既存IRから取得する。
     */
    readonly function: TensorFunction;
    /**
     * @brief VMと生成C++が同じ順序で使う配列引数。nは含めない。
     */
    readonly arguments: readonly TensorVmArgument[];
}

/**
 * @brief 固定形状の層とVMの配列・各計算の対応。
 * @details 初期版は1モデル・固定のバッチ件数で、動的形状やGPUの所有状態は持たない。
 */
export interface TensorVmLayer {
    /**
     * @brief 微分・簡約まで完了した生成元。
     */
    readonly compilation: TensorCompilation;
    /**
     * @brief VMへ渡すPython層クラス名。
     */
    readonly className: string;
    /**
     * @brief 入出力・教師値・重み・保存値・勾配を含む全配列。変数の同一性で重複を除く。
     */
    readonly arrays: readonly TensorVmArray[];
    /**
     * @brief 順伝播のカーネル。
     */
    readonly forward: TensorVmKernel;
    /**
     * @brief 損失を接続した場合だけ存在するカーネル。
     */
    readonly loss?: TensorVmKernel;
    /**
     * @brief 外部出力勾配またはスカラー損失から生成した逆伝播のカーネル。
     */
    readonly backward: TensorVmKernel;
    /**
     * @brief 損失を接続した場合の長さ1の出力配列。Pythonのloss()はこの先頭値を返す。
     */
    readonly lossValue?: TensorVmArray;
}

/**
 * @brief 通常のPython解析情報と、外部生成カーネルの呼出し解決結果。
 * @details CPU用の解析では機器APIを公開せず、print・NumPyと登録した外部カーネルを使用する。
 * 通常の参照・型・スロットの情報はPythonAnalysisの型を使い、外部launchの対応を別途保持する。
 */
export interface TensorVmAnalysis {
    /**
     * @brief 変換した制御コードの型・参照・スロットと診断。診断がある場合は生成しない。
     */
    readonly python: PythonAnalysis;
    /**
     * @brief 同じ解析に使用した配列とカーネルの対応。
     */
    readonly layer: TensorVmLayer;
    /**
     * @brief 呼出し構文木から、登録済みの外部カーネルへの対応。動的な関数名解決は行わない。
     */
    readonly calls: ReadonlyMap<App, TensorVmKernel>;
}

/**
 * @brief 同じ数式・引数対応から作る、VM接続用のC++ソースと集合情報。
 * @details header/sourceはVmTensorBufferを受け取る計算本体とVmTensorKernelSetを定義する。
 * カーネルの数値配列は確保せず、VMから貸し出した領域へ直接読み書きする。
 * ソース生成だけを行い、ビルド・リンク・実行はPowerShell上のPCホストまたはColabの担当とする。
 */
export interface TensorVmCppArtifact {
    /**
     * @brief 引数の順序・ID・形状を共有する層の対応。
     */
    readonly layer: TensorVmLayer;
    /**
     * @brief LFに正規化した計算本体とID・引数区分・要素数のSHA-256。小文字16進数64文字。
     * @details 登録表と、そこへ埋め込むハッシュ定義自体は計算対象から除く。
     */
    readonly kernelSetHash: string;
    /**
     * @brief ホストが参照するVmTensorKernelSetの完全修飾C++名。
     */
    readonly kernelSetName: string;
    /**
     * @brief 生成関数と不変の登録集合を宣言するヘッダー。
     */
    readonly header: string;
    /**
     * @brief 同じ集合の計算本体・引数宣言・ID表を定義するC++17翻訳単位。
     */
    readonly source: string;
}

/**
 * @brief 簡約済みの層・損失・逆伝播から、VM配列とカーネル引数を決める。
 * @param compilation 微分と簡約まで完了した数式と、元の層・バッチの対応。
 * @return 固定形状・引数順・入出力区分・IDをまとめた層の対応。
 * @details 簡約後の順伝播を、元の層と損失の代入先に対応付けて分ける。
 * 外部出力勾配を使う場合はその入力配列を含め、損失の勾配1を使う場合は不要とする。
 * 動的形状、同じ配列をInputとOutputの両方に指定する呼出し、INT32_MAXを超える要素数は拒否する。
 */
export function createTensorVmLayer(compilation: TensorCompilation): TensorVmLayer {
    const used = new Set(["__init__", "forward", "loss", "backward", ...compilation.layer.shapeValues.keys()]);
    const arrays = new Map<TensorVariable, TensorVmArray>();
    /**
     * @brief 数式変数へ一意のVM配列を割り当てる。
     * @param tensor 論理形状を持つ変数。
     * @return 同じ変数なら同じ配列の対応。
     */
    const array = (tensor: TensorVariable): TensorVmArray => {
        let result = arrays.get(tensor);
        if (!result) {
            let elements = 1;
            for (const extent of tensor.shape) {
                elements *= extent;
                if (!Number.isInteger(extent) || extent <= 0 || elements > 0x7fffffff) {
                    throw new RangeError(`VM配列の形状が不正です: ${tensor.name}`);
                }
            }
            const base = pythonName(tensor.name);
            let fieldName = base;
            let suffix = 1;
            while (used.has(fieldName)) {
                fieldName = `${base}_${suffix++}`;
            }
            used.add(fieldName);
            result = { tensor, fieldName, elements };
            arrays.set(tensor, result);
        }
        return result;
    };
    // 外部から設定する配列は、可能なら元のフィールド名を維持する。
    for (const binding of compilation.batch.bindings) {
        array(binding.batched);
    }
    let nextId = 1;
    /**
     * @brief 実際に参照する配列と代入先からカーネルの引数を決める。
     * @param fn 対象の数式関数。
     * @param phase 順伝播・損失・逆伝播の区分。
     * @return 引数順とIDを確定したカーネル。
     */
    const kernel = (fn: TensorFunction, phase: string): TensorVmKernel => {
        const written = new Set(fn.equations.map(equation => equation.output));
        const reads = new Set<TensorVariable>();
        for (const equation of fn.equations) {
            visitTensorLoads(equation.value, tensor => {
                if (!written.has(tensor)) {
                    reads.add(tensor);
                }
            });
        }
        const inputs = [...new Set([...fn.inputs.filter(input => reads.has(input)), ...reads])];
        const arguments_: TensorVmArgument[] = inputs.map(input => ({ array: array(input), access: "input" }));
        for (const output of written) {
            if (inputs.includes(output)) {
                throw new SyntaxError(`入出力を同じ配列にできません: ${output.name}`);
            }
            arguments_.push({ array: array(output), access: "output" });
        }
        if (arguments_.length + 1 > 1024) {
            throw new RangeError("カーネル引数がVMのスタック上限を超えます");
        }
        return {
            id: nextId++, name: `__tensor_${pythonName(compilation.layer.name)}_${phase}`,
            function: { ...fn, inputs }, arguments: arguments_
        };
    };
    const layerOutputs = new Set(compilation.batch.forward.equations.map(equation => equation.output));
    const forward = kernel({
        ...compilation.batch.forward,
        equations: compilation.simplified.forward.equations.filter(equation => layerOutputs.has(equation.output))
    }, "forward");
    const loss = compilation.loss ? kernel({
        ...compilation.loss,
        equations: compilation.simplified.forward.equations.filter(equation => !layerOutputs.has(equation.output))
    }, "loss") : undefined;
    const backward = kernel(compilation.simplified.backward, "backward");
    const lossValue = loss ? array(loss.function.outputs[0]) : undefined;
    if (lossValue && (loss!.function.outputs.length !== 1 || lossValue.elements !== 1)) {
        throw new SyntaxError("VMへ接続する損失はスカラー出力1個にしてください");
    }
    return { compilation, className: compilation.layer.name, arrays: [...arrays.values()], forward, loss, backward, lossValue };
}

/**
 * @brief 数式用の層クラスを、VMの制御コードとCPUカーネルへ接続する。
 * @details 数式そのものをVMの命令として逐次実行せず、生成カーネルを同期呼出しする。
 * 総和は生成ループ、exp・sigmoid・tanh・reluは生成C++の数学関数・分岐へ変換する。
 * 初期版では、通常VMへ生成式・sum・活性化関数の実行機能を追加する必要はない。
 */
export class TensorVmCompiler {
    /**
     * @brief 元の層クラスを、固定配列とカーネル呼出しを持つVM用クラスへ変換する。
     * @param module 層定義と、それを呼ぶ制御コードを含む構文木。
     * @param layer 簡約済みの層とVM配列・カーネルの対応。
     * @return 元の構文木を変更せずに作る、VM向けのモジュール。
     * @details 初期版では層の構築引数を定数に限定し、解析時の固定形状との一致を確認する。
     * 未変換の文の文字列表現を保つため、parsePythonがsourceを保持したモジュールを使用する。
     * クラスの配列確保を1次元のnp.zerosへ、forward/loss/backwardをlaunch(name,1,配列...)へ変換する。
     * lossがある場合は損失配列の先頭値を返す。元の順伝播の数式はVMで再実行しない。
     * 生成クラスの配列は1次元で操作する。一般の多次元アクセスの自動変換は初期対象外。
     */
    createModule(module: Module, layer: TensorVmLayer): Module {
        const definitions = module.block.statements.filter(statement => statement instanceof ClassDefinition && statement.name === layer.className);
        if (definitions.length !== 1) {
            throw new SyntaxError(`層クラスを一意に指定してください: ${layer.className}`);
        }
        const definition = definitions[0] as ClassDefinition;
        const init = definition.block.statements.find(statement => statement instanceof Fn && statement.name === "__init__") as Fn | undefined;
        if (!init) {
            throw new SyntaxError("層の__init__がありません");
        }
        const nodes: import("../syntax").AbstractSyntaxNode[] = [];
        module.getAll(nodes);
        for (const node of nodes) {
            if (node instanceof App && node.fncName === layer.className) {
                validateConstruction(node, init, definition, module, layer);
            }
        }
        const lines = [`class ${layer.className}:`, `    def __init__(${init.args.map(arg => arg.toString()).join(", ")}):`];
        for (const [name, value] of layer.compilation.layer.shapeValues) {
            lines.push(`        self.${name} = ${value}`);
        }
        for (const array of layer.arrays) {
            lines.push(`        self.${array.fieldName} = np.zeros(${array.elements}, dtype=np.float32)`);
        }
        for (const [phase, kernel] of [["forward", layer.forward], ["loss", layer.loss], ["backward", layer.backward]] as const) {
            if (!kernel) {
                continue;
            }
            const args = kernel.arguments.map(argument => `self.${argument.array.fieldName}`);
            lines.push("", `    def ${phase}(self):`, `        launch(${kernel.name}, 1${args.length ? ", " + args.join(", ") : ""})`);
            if (phase === "loss") {
                lines.push(`        return self.${layer.lossValue!.fieldName}[0]`);
            }
        }
        if (module.source === undefined) {
            throw new SyntaxError("層の変換には元ソースを保持したモジュールが必要です");
        }
        const replacements = new Map<import("../syntax").Statement, string>([[definition, lines.join("\n") + "\n\n"]]);
        const forward = definition.block.statements.find(statement => statement instanceof Fn && statement.name === "forward");
        const formulaNodes: import("../syntax").AbstractSyntaxNode[] = [];
        forward?.getAll(formulaNodes);
        for (const helper of module.fns) {
            if (!formulaNodes.some(node => node instanceof App && node.fncName === helper.name)) {
                continue;
            }
            const outside: import("../syntax").AbstractSyntaxNode[] = [];
            for (const statement of module.block.statements) {
                if (statement !== definition && statement !== helper) {
                    statement.getAll(outside);
                }
            }
            // 数式専用の活性化ヘルパーはC++側へ展開済み。VMの未使用関数として再解析しない。
            if (!outside.some(node => node instanceof App && node.fncName === helper.name)) {
                replacements.set(helper, "");
            }
        }
        let text = module.source;
        for (let index = module.block.statements.length - 1; index >= 0; --index) {
            const statement = module.block.statements[index];
            const replacement = replacements.get(statement);
            if (replacement !== undefined) {
                const end = module.block.statements[index + 1]?.charPos ?? module.source.length;
                text = text.slice(0, statement.charPos) + replacement + text.slice(end);
            }
        }
        const hasImport = module.block.statements.some(statement => statement.keyword === "import"
            && statement.imports.some(item => item.name === "numpy" && item.alias === "np"));
        const result = parsePython((hasImport ? "" : "import numpy as np\n\n") + text + "\n");
        const generatedNodes: import("../syntax").AbstractSyntaxNode[] = [];
        result.getAll(generatedNodes);
        for (const node of generatedNodes) {
            if (node instanceof App && node.fncName === layer.className && node.args.some(argument => argument instanceof KeywordArgument)) {
                // 構築引数は定数に検査済みなので、評価順を変えても副作用はない。
                // 通常VMのユーザー関数は位置引数を使うため、仮引数順へ並べる。
                const values = new Map(node.args.map((argument, index) => [
                    argument instanceof KeywordArgument ? argument.name : init.args[index + 1].name,
                    argument instanceof KeywordArgument ? argument.value : argument
                ]));
                node.args = init.args.slice(1).map(parameter => values.get(parameter.name)!);
            }
        }
        result.setParent();
        return result;
    }

    /**
     * @brief VMの制御部を型解析し、生成済み外部カーネルのlaunchを静的に解決する。
     * @param module createModuleで変換したモジュール。
     * @param layer 同じ変換に使用した層の対応。
     * @param api 検査済みのAPI定義。Node.jsから使う場合は明示する。省略時はWeb資産から読む。
     * @return 通常の解析情報・診断と、カーネル呼出しの対応。
     * @details カーネル本体のPython関数を要求せず、layerのID・入出力区分・配列型から解決する。
     * 機器APIは公開せず、既存の意味解析へCPU用署名を渡す。
     */
    async analyze(module: Module, layer: TensorVmLayer, api?: DeviceApi): Promise<TensorVmAnalysis> {
        const kernels = layerKernels(layer);
        const externalKernels: PythonKernelFunction[] = kernels.map(kernel => {
            const node = new Fn(kernel.name, [], new BlockStatement([]));
            node.decorators = [new RefVar("kernel")];
            return {
                node, returnType: "none",
                parameters: [{ name: "index", type: "int" }, ...kernel.arguments.map((argument, index) => ({
                    name: `buffer${index}`, type: argument.access === "input" ? "in_f32" as const : "out_f32" as const
                }))]
            };
        });
        const options = { target: "cpu" as const, externalKernels };
        const python = api ? resolvePython(module, api, options) : await analyzePython(module, undefined, options);
        const calls = new Map<App, TensorVmKernel>();
        for (const [app, launch] of python.kernelLaunches) {
            const kernel = kernels.find(item => item.name === launch.kernel.node.name);
            if (!kernel || !(launch.count instanceof ConstNum) || launch.count.value !== 1) {
                throw new SyntaxError(`生成層のカーネルはlaunch(name, 1, ...)で呼んでください (charPos=${app.charPos})`);
            }
            calls.set(app, kernel);
        }
        return { python, layer, calls };
    }

    /**
     * @brief 同じ層の計算本体とCPU登録表をC++へ生成する。
     * @param layer VM配列・簡約済み数式・カーネルIDの対応。
     * @return ビルド前のC++ソースと集合のハッシュ。
     * @details 簡約済みIRを固定形状のループとfloat演算へ直接変換する。
     * 共有重みと保存値はVM配列に保持し、生成C++に独立したモデル状態を二重に持たせない。
     */
    generateCpp(layer: TensorVmLayer): Promise<TensorVmCppArtifact> {
        return generateTensorVmCpp(layer);
    }

    /**
     * @brief CPUカーネル呼出しを含む、PC／Colab用バイトコードを生成する。
     * @param analysis 同じ層の制御コードとカーネル呼出しの解析結果。
     * @param artifact 同じlayerから生成したC++の集合とハッシュ。
     * @return version 8の96バイトヘッダーとCALL_KERNELを含むイメージ。
     * @details layerの一致と診断がないことを確認し、artifactのIDとハッシュを使用する。
     * runtime/vmのstartTensorで同じ集合と照合する。既存version 7送信やブラウザー経路は変更しない。
     * ネイティブVMでは、同じ集合を登録してからstartTensorで開始する。
     */
    generateBytecode(analysis: TensorVmAnalysis, artifact: TensorVmCppArtifact): Uint8Array {
        if (analysis.layer !== artifact.layer || !/^[0-9a-f]{64}$/.test(artifact.kernelSetHash)) {
            throw new Error("同じ層から生成したC++成果物が必要です");
        }
        const kernels: NumericKernelEntry[] = layerKernels(analysis.layer).map(kernel => ({
            id: kernel.id, name: kernel.name, publicName: `kernel_${kernel.id}`,
            argumentTypes: kernel.arguments.map(argument => argument.access === "input" ? "in_f32" : "out_f32")
        }));
        return generateCpuBytecode(analysis.python, { kernelSetHash: artifact.kernelSetHash, kernels });
    }
}

/**
 * @brief 層のカーネルをID順に列挙する。
 * @param layer 対象の層。
 * @return 順伝播・存在する場合の損失・逆伝播。
 */
export function layerKernels(layer: TensorVmLayer): TensorVmKernel[] {
    return [layer.forward, ...(layer.loss ? [layer.loss] : []), layer.backward];
}

/**
 * @brief 予約語と数字始まりを避けたPython識別名を作る。
 * @param name 元の名前。
 * @return PythonとC++の双方で使える基礎識別名。
 */
function pythonName(name: string): string {
    const cleaned = name.replace(/[^A-Za-z0-9_]/g, "_");
    const reserved = new Set("False None True and as assert async await break class continue def del elif else except finally for from global if import in is lambda nonlocal not or pass raise return try while with yield".split(" "));
    return !cleaned || /^\d/.test(cleaned) || reserved.has(cleaned) ? `tensor_${cleaned}` : cleaned;
}

/**
 * @brief 式の各loadを出現順に走査する。
 * @param value 走査する式。
 * @param visit 参照する配列を受け取る処理。
 */
function visitTensorLoads(value: TensorExpression, visit: (tensor: TensorVariable) => void): void {
    switch (value.kind) {
        case "load":
            visit(value.tensor);
            break;
        case "negate":
        case "sum":
            visitTensorLoads(value.value, visit);
            break;
        case "binary":
            visitTensorLoads(value.left, visit);
            visitTensorLoads(value.right, visit);
            break;
        case "call":
            visitTensorLoads(value.argument, visit);
            break;
        case "select":
            visitTensorLoads(value.condition, visit);
            visitTensorLoads(value.positive, visit);
            visitTensorLoads(value.otherwise, visit);
            break;
    }
}

/**
 * @brief 層の構築引数として使う固定整数式を評価する。
 * @param term 元の引数式。
 * @return 安全に表せる整数。
 */
function integerArgument(term: Term): number {
    let result: number;
    if (term instanceof ConstNum) {
        result = term.value;
    }
    else if (term instanceof App && ["+", "-", "*", "/", "//", "%"].includes(term.fncName) && term.args.length <= 2) {
        const left = integerArgument(term.args[0]);
        const right = term.args.length === 2 ? integerArgument(term.args[1]) : undefined;
        switch (term.fncName) {
            case "+":
                result = right === undefined ? left : left + right;
                break;
            case "-":
                result = right === undefined ? -left : left - right;
                break;
            case "*":
                result = left * right!;
                break;
            case "/":
                result = left / right!;
                break;
            case "//":
                result = Math.floor(left / right!);
                break;
            default:
                result = left - Math.floor(left / right!) * right!;
                break;
        }
    }
    else {
        throw new SyntaxError(`層の構築引数は固定整数式にしてください (charPos=${term.charPos})`);
    }
    if (!Number.isSafeInteger(result)) {
        throw new RangeError("層の構築引数は安全に表せる整数にしてください");
    }
    return result;
}

/**
 * @brief 構築呼出しを再解析し、生成時に固定した形状と一致することを確認する。
 * @param call 層の構築呼出し。
 * @param init 元のコンストラクター。
 * @param definition 元の層クラス。
 * @param module 元のモジュール。
 * @param layer 固定済みの層の対応。
 */
function validateConstruction(call: App, init: Fn, definition: ClassDefinition, module: Module, layer: TensorVmLayer): void {
    const parameters = init.args.slice(1).map(parameter => parameter.name);
    const values = new Map<string, number>();
    for (const [index, argument] of call.args.entries()) {
        const name = argument instanceof KeywordArgument ? argument.name : parameters[index];
        if (!parameters.includes(name) || values.has(name)) {
            throw new SyntaxError("層の構築引数が一致しません");
        }
        values.set(name, integerArgument(argument instanceof KeywordArgument ? argument.value : argument));
    }
    const original = layer.compilation.layer;
    const parsed = parseLayerDefinition(definition, values, original.inputs.map(input => input.name), original.outputs.map(output => output.name), module.fns);
    const expectedArrays = [...original.forward.inputs, ...original.forward.equations.map(equation => equation.output)];
    const parsedArrays = new Map([...parsed.forward.inputs, ...parsed.forward.equations.map(equation => equation.output)].map(tensor => [tensor.name, tensor]));
    if (parsed.shapeValues.size !== original.shapeValues.size
        || [...original.shapeValues].some(([name, value]) => parsed.shapeValues.get(name) !== value)
        || expectedArrays.some(tensor => {
            const actual = parsedArrays.get(tensor.name);
            return !actual || actual.shape.length !== tensor.shape.length || tensor.shape.some((extent, axis) => actual.shape[axis] !== extent);
        })) {
        throw new SyntaxError("層の構築引数がカーネル生成時の形状と一致しません");
    }
}
