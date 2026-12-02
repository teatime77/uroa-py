/**
 * @file tensor-vm-cpp.ts
 * @brief 簡約済みの添字付き数式から、VM借用配列を使うC++17カーネルと登録表を生成する。
 */
import type { IndexVariable, TensorExpression } from "./tensor-ir";
import type { TensorVmCppArtifact, TensorVmKernel, TensorVmLayer } from "./tensor-vm";

/**
 * @brief 1カーネルの式を、固定形状ループと順序を明示したfloat演算へ変換する。
 */
export class CppEmitter {
    /**
     * @brief 生成した行。
     */
    protected readonly lines: string[] = [];
    /**
     * @brief 同じ関数内で一時変数と添字を区別する連番。
     */
    protected nextId = 0;
    /**
     * @brief 現在のブロックの字下げ。
     */
    protected indent = 1;

    /**
     * @brief 生成対象のカーネルを保持する。
     * @param kernel 数式と配列引数を確定したカーネル。
     */
    constructor(protected readonly kernel: TensorVmKernel) {
    }

    /**
     * @brief 現在のブロックへ1行を追加する。
     * @param text 追加するC++コード。
     */
    protected line(text: string): void {
        this.lines.push("    ".repeat(this.indent) + text);
    }

    /**
     * @brief floatの一時変数へ式を一度だけ評価する。
     * @param code C++のfloat式。
     * @return 値を保持する変数名。
     */
    protected temporary(code: string): string {
        const name = `t${this.nextId++}`;
        this.line(`const float ${name} = ${code};`);
        return name;
    }

    /**
     * @brief 行優先の多次元添字を平坦化する。
     * @param shape 論理形状。
     * @param indices 対応する添字変数。
     * @param scope 現在のC++添字名。
     * @return 配列の要素単位の位置を表すC++式。
     */
    protected offset(shape: readonly number[], indices: readonly IndexVariable[], scope: ReadonlyMap<IndexVariable, string>): string {
        if (shape.length !== indices.length) {
            throw new SyntaxError("数式の配列と添字の軸数が一致しません");
        }
        let result = "0";
        for (const [axis, index] of indices.entries()) {
            const name = scope.get(index);
            if (name === undefined || index.extent !== shape[axis]) {
                throw new SyntaxError("数式に未束縛または範囲不一致の添字があります");
            }
            result = axis === 0 ? name : `(${result} * ${shape[axis]} + ${name})`;
        }
        return result;
    }

    /**
     * @brief 式を入力位置の順に評価し、総和と分岐も明示的なC++文へ変換する。
     * @param value 評価する数式。
     * @param scope 現在の添字の束縛。
     * @return 計算値を保持するC++変数名。
     */
    protected expression(value: TensorExpression, scope: ReadonlyMap<IndexVariable, string>): string {
        switch (value.kind) {
            case "constant":
                if (!Number.isFinite(Math.fround(value.value))) {
                    throw new RangeError("数式の定数が有限のfloat32の範囲を超えています");
                }
                return this.temporary(Object.is(value.value, -0) ? "-0.0f" : `${value.value.toPrecision(9)}f`);
            case "load": {
                const argument = this.kernel.arguments.findIndex(item => item.array.tensor === value.tensor);
                if (argument < 0) {
                    throw new SyntaxError(`カーネル引数に配列がありません: ${value.tensor.name}`);
                }
                return this.temporary(this.readElement(argument, this.offset(value.tensor.shape, value.indices, scope)));
            }
            case "negate":
                return this.temporary(`-${this.expression(value.value, scope)}`);
            case "binary": {
                const left = this.expression(value.left, scope);
                const right = this.expression(value.right, scope);
                return this.temporary(`${left} ${value.operator} ${right}`);
            }
            case "sum": {
                const result = `t${this.nextId++}`;
                const index = `i${this.nextId++}`;
                this.line(`float ${result} = 0.0f;`);
                this.line(`for (int32_t ${index} = 0; ${index} < ${value.index.extent}; ++${index}) {`);
                this.indent++;
                const inner = new Map(scope);
                inner.set(value.index, index);
                const term = this.expression(value.value, inner);
                this.line(`${result} += ${term};`);
                this.indent--;
                this.line("}");
                return result;
            }
            case "select": {
                const condition = this.expression(value.condition, scope);
                const result = `t${this.nextId++}`;
                this.line(`float ${result};`);
                this.line(`if (${condition} > 0.0f) {`);
                this.indent++;
                const positive = this.expression(value.positive, scope);
                this.line(`${result} = ${positive};`);
                this.indent--;
                this.line("}");
                this.line("else {");
                this.indent++;
                const otherwise = this.expression(value.otherwise, scope);
                this.line(`${result} = ${otherwise};`);
                this.indent--;
                this.line("}");
                return result;
            }
            case "call": {
                const argument = this.expression(value.argument, scope);
                if (value.name === "relu") {
                    return this.temporary(`${argument} > 0.0f ? ${argument} : 0.0f`);
                }
                if (value.name !== "sigmoid") {
                    return this.temporary(this.mathCall(value.name, argument));
                }
                const result = `t${this.nextId++}`;
                this.line(`float ${result};`);
                this.line(`if (${argument} >= 0.0f) {`);
                this.indent++;
                const positive = this.temporary(this.mathCall("exp", `-${argument}`));
                this.line(`${result} = 1.0f / (1.0f + ${positive});`);
                this.indent--;
                this.line("}");
                this.line("else {");
                this.indent++;
                const negative = this.temporary(this.mathCall("exp", argument));
                this.line(`${result} = ${negative} / (1.0f + ${negative});`);
                this.indent--;
                this.line("}");
                return result;
            }
        }
    }

    /**
     * @brief CPU配列の要素を参照する式を作る。CUDA生成器ではデバイスポインターへ置き換える。
     * @param argument 引数番号。
     * @param offset 平坦な添字式。
     * @return 要素を参照するC++式。
     */
    protected readElement(argument: number, offset: string): string {
        return `buffers[${argument}].data[${offset}]`;
    }

    /**
     * @brief 計算先に対応した数学関数の呼出し式を作る。
     * @param name 数学関数名。
     * @param argument 単精度の引数式。
     * @return 数学関数のC++呼出し。
     */
    protected mathCall(name: "exp" | "tanh", argument: string): string {
        return `std::${name}(${argument})`;
    }

    /**
     * @brief 登録表から呼べるカーネル関数を生成する。
     * @return 動的確保を行わないC++関数の定義。
     */
    generate(): string {
        this.line("/**");
        this.line(" * @brief 簡約済みの数式から生成した1バッチの計算。");
        this.line(" * @param buffers 検査済みのVM配列。");
        this.line(" * @param count 配列数。呼出し元で照合済み。");
        this.line(" * @return 正常終了時None。");
        this.line(" */");
        this.line(`static BytecodeVM::Error kernel_${this.kernel.id}(const VmTensorBuffer *buffers, uint16_t count) {`);
        this.indent++;
        this.line("(void)buffers;");
        this.line("(void)count;");
        for (const equation of this.kernel.function.equations) {
            const scope = new Map<IndexVariable, string>();
            for (const index of equation.indices) {
                const name = `i${this.nextId++}`;
                scope.set(index, name);
                this.line(`for (int32_t ${name} = 0; ${name} < ${index.extent}; ++${name}) {`);
                this.indent++;
            }
            const result = this.expression(equation.value, scope);
            const output = this.kernel.arguments.findIndex(argument => argument.array.tensor === equation.output && argument.access === "output");
            if (output < 0) {
                throw new SyntaxError(`カーネル出力がありません: ${equation.output.name}`);
            }
            this.line(`buffers[${output}].output[${this.offset(equation.output.shape, equation.indices, scope)}] = ${result};`);
            for (const _index of equation.indices) {
                this.indent--;
                this.line("}");
            }
        }
        this.line("return BytecodeVM::Error::None;");
        this.indent--;
        this.line("}");
        return this.lines.join("\n") + "\n";
    }
}

/**
 * @brief VM接続用のC++本体、固定の引数宣言、集合ハッシュを同時に生成する。
 * @param layer 簡約済み数式とVM配列の対応。
 * @return tensor_model_vm.hとして保存するヘッダーとC++翻訳単位。ビルド・実行はしない。
 * @details ハッシュ入力はJSON配列[LFの計算本体, [ID,名前,[区分,要素数]...]...]のUTF-8。
 * 登録表に埋め込むハッシュ定義はハッシュ計算の対象に含めない。
 */
export async function generateTensorVmCpp(layer: TensorVmLayer): Promise<TensorVmCppArtifact> {
    const kernels = [layer.forward, ...(layer.loss ? [layer.loss] : []), layer.backward];
    const body = kernels.map(kernel => new CppEmitter(kernel).generate()).join("\n");
    const metadata = kernels.map(kernel => [kernel.id, kernel.name, kernel.arguments.map(argument => [argument.access, argument.array.elements])]);
    const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(JSON.stringify([body, metadata])));
    const bytes = new Uint8Array(digest);
    const kernelSetHash = [...bytes].map(value => value.toString(16).padStart(2, "0")).join("");
    const name = `model_${layer.className.replace(/[^A-Za-z0-9_]/g, "_").replace(/_+/g, "_").replace(/^_+|_+$/g, "") || "tensor"}_kernels`;
    const header = `/**
 * @file tensor_model_vm.h
 * @brief 生成したCPUカーネル集合の宣言。
 */
#pragma once
#include "tensor_vm.h"
namespace uroa::tensor::generated {
    extern const VmTensorKernelSet ${name}; ///< 同じ生成結果の不変の登録集合。
}
`;
    const definitions: string[] = [];
    for (const kernel of kernels) {
        if (kernel.arguments.length) {
            definitions.push(`    /**\n     * @brief カーネル${kernel.id}の引数宣言。\n     */`, `    static const VmTensorArgument arguments_${kernel.id}[] = {`);
            definitions.push(...kernel.arguments.map(argument => `        {VmTensorAccess::${argument.access === "input" ? "Input" : "Output"}, ${argument.array.elements}},`));
            definitions.push("    };");
        }
    }
    definitions.push("    /**\n     * @brief 計算本体と引数宣言を結び付けるSHA-256。\n     */", `    static const uint8_t kernelHash[] = {${[...bytes].join(", ")}};`);
    definitions.push("    /**\n     * @brief ID昇順の不変のカーネル登録表。\n     */", "    static const VmTensorKernel kernels[] = {");
    definitions.push(...kernels.map(kernel => `        {${kernel.id}, ${kernel.arguments.length ? `arguments_${kernel.id}` : "nullptr"}, ${kernel.arguments.length}, kernel_${kernel.id}},`));
    definitions.push("    };", "    /**\n     * @brief 同じ生成結果の計算本体・引数・ハッシュの組。\n     */", `    const VmTensorKernelSet ${name} = {kernelHash, kernels, ${kernels.length}};`);
    const source = `/**
 * @file tensor_model_vm.cpp
 * @brief 簡約済みの数式から生成したCPUカーネルと登録表。
 */
#include "tensor_model_vm.h"
#include <cmath>
namespace uroa::tensor::generated {
${body}
${definitions.join("\n")}
}
`;
    return { layer, kernelSetHash, kernelSetName: `uroa::tensor::generated::${name}`, header, source };
}
