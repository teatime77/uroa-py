/**
 * @file tensor-cuda.ts
 * @brief 同じ簡約済み数式と配列配置からCUDAカーネルを生成する。
 */
import type { TensorVmAnalysis, TensorVmArray, TensorVmCppArtifact } from "./tensor-vm";
import type { IndexVariable } from "./tensor-ir";
import { CppEmitter } from "./tensor-vm-cpp";
import { layerKernels } from "./tensor-vm";
import { usesIndex } from "./tensor-simplify";

/**
 * @brief CPUと同じ式の評価順を使い、出力要素ごとに1スレッドを割り当てる。
 */
class CudaEmitter extends CppEmitter {
    /**
     * @brief デバイスポインターから要素を参照する。
     * @param argument 引数番号。
     * @param offset 平坦な添字式。
     * @return CUDAの要素参照式。
     */
    protected override readElement(argument: number, offset: string): string {
        return `p${argument}[${offset}]`;
    }

    /**
     * @brief CUDAの単精度数学関数を呼ぶ。
     * @param name 数学関数名。
     * @param argument 引数式。
     * @return expfまたはtanhfの呼出し。
     */
    protected override mathCall(name: "exp" | "tanh", argument: string): string {
        return `${name}f(${argument})`;
    }

    /**
     * @brief 各式のGPU本体と、それらを依存順に投入するホスト関数を生成する。
     * @return CUDA翻訳単位に置く定義。
     */
    override generate(): string {
        const parameters = this.kernel.arguments.map((argument, index) =>
            `${argument.access === "input" ? "const " : ""}float *p${index}`).join(", ");
        const pointers = this.kernel.arguments.map((_argument, index) => `buffers[${index}].data`).join(", ");
        for (const [number, equation] of this.kernel.function.equations.entries()) {
            const elements = equation.output.shape.reduce((product, extent) => product * extent, 1);
            this.line("/**");
            this.line(" * @brief 出力の1要素を計算する。総和はスレッド内で直列に評価する。");
            for (const [index] of this.kernel.arguments.entries()) {
                this.line(` * @param p${index} 同じ生成集合のデバイス配列。`);
            }
            this.line(" */");
            this.line(`static __global__ void equation_${this.kernel.id}_${number}(${parameters}) {`);
            this.indent++;
            this.line("const uint32_t element = blockIdx.x * blockDim.x + threadIdx.x;");
            this.line(`if (element >= ${elements}u) {`);
            this.indent++;
            this.line("return;");
            this.indent--;
            this.line("}");
            const scope = new Map<IndexVariable, string>();
            let stride = elements;
            for (const index of equation.indices) {
                stride /= index.extent;
                // 定数の式などで使わない軸は復元しない。出力先は常にelementで決める。
                if (!usesIndex(equation.value, index)) {
                    continue;
                }
                const name = `i${this.nextId++}`;
                scope.set(index, name);
                this.line(`const int32_t ${name} = (element / ${stride}u) % ${index.extent}u;`);
            }
            const result = this.expression(equation.value, scope);
            const output = this.kernel.arguments.findIndex(argument => argument.array.tensor === equation.output);
            if (output < 0 || this.kernel.arguments[output].access !== "output") {
                throw new SyntaxError(`CUDAの出力引数がありません: ${equation.output.name}`);
            }
            this.line(`p${output}[element] = ${result};`);
            this.indent--;
            this.line("}");
        }
        this.line("/**");
        this.line(" * @brief 同じストリームへ式を依存順に投入する。");
        this.line(" * @param buffers 引数順のGPU配列。");
        this.line(" * @param count 引数数。");
        this.line(" * @param stream 実行先のストリーム。");
        this.line(" * @return 投入時のCUDAエラー。");
        this.line(" */");
        this.line(`static cudaError_t launch_${this.kernel.id}(const CudaTensorBuffer *buffers, uint16_t count, cudaStream_t stream) {`);
        this.indent++;
        this.line(`if (!buffers || count != ${this.kernel.arguments.length}) {`);
        this.indent++;
        this.line("return cudaErrorInvalidValue;");
        this.indent--;
        this.line("}");
        for (const [number, equation] of this.kernel.function.equations.entries()) {
            const elements = equation.output.shape.reduce((product, extent) => product * extent, 1);
            this.line(`equation_${this.kernel.id}_${number}<<<${Math.ceil(elements / 256)}u, 256u, 0, stream>>>(${pointers});`);
            this.line(`const cudaError_t error_${number} = cudaGetLastError();`);
            this.line(`if (error_${number} != cudaSuccess) {`);
            this.indent++;
            this.line(`return error_${number};`);
            this.indent--;
            this.line("}");
        }
        this.line("return cudaSuccess;");
        this.indent--;
        this.line("}");
        return this.lines.join("\n") + "\n";
    }
}

/**
 * @brief GPU配列番号と、同じ生成結果のVM配列の対応。
 */
export interface CudaTensorArray {
    /**
     * @brief arrays内の0始まりの連続番号。C++のCudaTensorArgument.arrayIdと対応する。
     */
    readonly id: number;
    /**
     * @brief 元の論理形状・float32要素数・VMフィールド名。
     */
    readonly array: TensorVmArray;
    /**
     * @brief 同じPython型解析で解決した、モデル本体のValueフィールド番号。
     */
    readonly fieldIndex: number;
}

/**
 * @brief CPUの比較用カーネルと、同じ数式・配列・ID順から生成するCUDAソース。
 * @details platforms/pc/include/tensor_cuda.hのCudaTensorKernelSetへ変換する。
 * CPUの集合とバイトコードの既存ハッシュは変更しない。CUDA用の別バイトコード形式も作らない。
 * VMの初期化はcpuの集合で既存のstartTensorを使い、Halted後の計算はCudaTensorRuntimeが担当する。
 * これらを一組で所有し、別の生成結果の配列・登録表・バイトコードを混ぜない。
 */
export interface CudaTensorArtifact {
    /**
     * @brief 生成元。CPUの比較・VM配列の初期化にそのまま使う。
     */
    readonly cpu: TensorVmCppArtifact;
    /**
     * @brief VMフィールドへ結び付けるGPU配列の順序。全カーネル・SGDが共用する。
     */
    readonly arrays: readonly CudaTensorArray[];
    /**
     * @brief 生成するCudaTensorKernelSetの完全修飾C++名。
     */
    readonly kernelSetName: string;
    /**
     * @brief tensor_model_cuda.hとして保存する登録集合の宣言。
     */
    readonly header: string;
    /**
     * @brief tensor_model_cuda.cuとして保存するGPU計算本体・起動関数・登録表。
     */
    readonly source: string;
}

/**
 * @brief 既存のバッチ化・微分・簡約済みIRを、float32のCUDAソースへ変換する。
 */
export class CudaKernelGenerator {
    /**
     * @brief 順伝播・損失・逆伝播を、同じID・引数順のCUDA呼出しへ変換する。
     * @details 各TensorEquationの出力要素をGPUスレッドへ割り当て、添字を行優先へ平坦化する。
     * 式は依存順に別カーネルとして同じストリームへ投入する。総和は各出力スレッド内で直列に計算し、
     * 共有重みの勾配も出力ごとの総和として生成する。浮動小数点atomicAddによる集約は行わない。
     * selectの未選択側を評価せず、sigmoidの正負分岐とexp・tanh・reluの意味をCPU版と合わせる。
     * 起動関数はデバイスポインターだけをGPUへ渡し、ホスト側の配列記述子を保持させない。
     * 配列表・共有パラメーターと勾配の対・CPU初期化用集合への参照も同じIRから生成する。
     * 融合・並列総和・cuBLAS・NVRTCは初期対象に含めず、nvccによる事前コンパイルを使う。
     * @param cpu 同じTensorVmLayerから生成済みのCPU比較用ソースと集合情報。
     * @param analysis 同じ層の初期化専用Pythonの解析結果。診断がなく、analysis.layerがcpu.layerと同一であること。
     * @return 同じ生成元を保持するCUDAソースとGPU配列の対応。保存・ビルド・実行は行わない。
     */
    generate(cpu: TensorVmCppArtifact, analysis: TensorVmAnalysis): CudaTensorArtifact {
        if (cpu.layer !== analysis.layer || analysis.python.diagnostics.length !== 0) {
            throw new Error("CUDA生成には同じ層の診断のない解析結果を指定してください。");
        }
        const layer = cpu.layer;
        const owner = analysis.python.api.classes.find(item => item.name === layer.className && item.userClass);
        if (!owner) {
            throw new Error("CUDA生成元のモデル型がありません。");
        }
        const arrays: CudaTensorArray[] = layer.arrays.map((array, id) => {
            const field = owner.fields.find(item => item.name === array.fieldName);
            if (!field) {
                throw new Error(`CUDAのVMフィールドがありません: ${array.fieldName}`);
            }
            return { id, array, fieldIndex: field.id - 1 };
        });
        const ids = new Map(arrays.map(item => [item.array.tensor, item.id]));
        const kernels = layerKernels(layer);
        const definitions: string[] = [];
        definitions.push("    /**\n     * @brief GPU配列とVMフィールドの対応。\n     */", "    static const CudaTensorArray arrays[] = {");
        definitions.push(...arrays.map(item => `        {${item.fieldIndex}, ${item.array.elements}},`), "    };");
        for (const kernel of kernels) {
            definitions.push(`    /**\n     * @brief カーネル${kernel.id}のGPU配列引数順。\n     */`,
                `    static const CudaTensorArgument arguments_${kernel.id}[] = {`,
                ...kernel.arguments.map(argument => `        {${ids.get(argument.array.tensor)}, tensor::VmTensorAccess::${argument.access === "input" ? "Input" : "Output"}},`), "    };");
        }
        definitions.push("    /**\n     * @brief 生成したGPU起動関数。\n     */", "    static const CudaTensorKernel kernels[] = {",
            ...kernels.map(kernel => `        {${kernel.id}, arguments_${kernel.id}, ${kernel.arguments.length}, launch_${kernel.id}},`), "    };");
        const pairs = layer.compilation.layer.parameters.map(parameter => {
            const value = layer.compilation.batch.bindings.find(item => item.original === parameter)!.batched;
            const gradient = layer.compilation.simplified.gradients.find(item => item.input === value)!.gradient;
            if (!ids.has(value) || !ids.has(gradient)) {
                throw new Error(`CUDAのパラメーター対がありません: ${parameter.name}`);
            }
            return `        {${ids.get(value)}, ${ids.get(gradient)}},`;
        });
        if (pairs.length) {
            definitions.push("    /**\n     * @brief 共有パラメーターと勾配の対。\n     */", "    static const CudaTensorParameter parameters[] = {", ...pairs, "    };");
        }
        const name = cpu.kernelSetName.split("::").at(-1)! + "_cuda";
        definitions.push("    /**\n     * @brief 同じ生成のCPU初期化表とGPU計算表。\n     */",
            `    const CudaTensorKernelSet ${name}{&${cpu.kernelSetName}, arrays, ${arrays.length}, kernels, ${kernels.length}, ${pairs.length ? "parameters" : "nullptr"}, ${pairs.length}};`);
        const header = `/**\n * @file tensor_model_cuda.h\n * @brief 生成したCUDA集合の宣言。\n */\n#pragma once\n#include "tensor_cuda.h"\nnamespace uroa::pc::generated {\n    extern const CudaTensorKernelSet ${name}; ///< 同じ生成結果の不変の集合。\n}\n`;
        const source = `/**\n * @file tensor_model_cuda.cu\n * @brief 簡約済みの数式から生成したCUDA計算本体と登録表。\n */\n#include "tensor_model_cuda.h"\n#include "tensor_model_vm.h"\n#include <cuda_runtime.h>\n#include <cmath>\nnamespace uroa::pc::generated {\n${kernels.map(kernel => new CudaEmitter(kernel).generate()).join("\n")}\n${definitions.join("\n")}\n}\n`;
        return { cpu, arrays, kernelSetName: `uroa::pc::generated::${name}`, header, source };
    }
}
