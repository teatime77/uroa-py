/**
 * @file dl-cpp.ts
 * @brief 自動生成した層へ実データを設定し、順伝播・損失・逆伝播を呼ぶC++のmainを作る。
 */
import type { CppTensorArtifact } from "../diagram/ts/python/tensor/tensor-compiler";
import type { TensorVariable } from "../diagram/ts/python/tensor/tensor-ir";
import type { DeepLearningCase } from "./dl-case";
import { checkTensorFields, flattenTensorValues } from "./dl-case";

/**
 * @brief 検査済みのfloat32値を、C++のfloatリテラルとして出力する。
 * @param value 検査済みの有限のfloat32値。
 * @return 負の0を区別したC++のfloatリテラル。
 */
function floatLiteral(value: number): string {
    if (Object.is(value, -0)) {
        return "-0.0f";
    }
    const text = value.toPrecision(9);
    return text + "f";
}

/**
 * @brief CppTensorArtifactの配列対応を使ってmain.cppを作る。層の計算式は一切実装しない。
 * @details 現在のCLIは出力1個と教師値1個の二乗誤差を扱い、損失側の追加入力を教師値として設定する。
 * 結果はshapeと平坦化したvaluesを持つoutput、loss、名前別のgradientsをJSONで出力する。
 * @param artifact 配列の対応と生成済みカーネルを持つC++成果物。
 * @param data 入力・共有パラメーター・教師値を含む実行条件。
 * @return 実データを設定して1バッチを実行するmain.cppのソース。
 */
export function generateCppMain(artifact: CppTensorArtifact, data: DeepLearningCase): string {
    const compilation = artifact.compilation;
    const layer = compilation.layer;
    checkTensorFields(data.inputs, layer.inputs.map(input => input.name), "inputs");
    checkTensorFields(data.parameters, layer.parameters.map(parameter => parameter.name), "parameters");
    const members = new Map(artifact.tensors.map(binding => [binding.tensor, binding.memberName]));
    /**
     * @brief 数式の変数を生成済みC++モデルの配列メンバー参照へ変換する。
     * @param tensor C++の配列メンバー名を求める変数。
     * @return modelから配列メンバーを参照するC++式。
     */
    function member(tensor: TensorVariable): string {
        const name = members.get(tensor);
        if (name === undefined) {
            throw new Error(`生成したC++の配列メンバーがありません: ${tensor.name}`);
        }
        return "model." + name;
    }
    /**
     * @brief 元の配列変数をバッチ化後の変数へ対応付ける。
     * @param tensor バッチ化前の配列変数。
     * @return 同じ配列に対応するバッチ化後の変数。
     */
    function batched(tensor: TensorVariable): TensorVariable {
        const binding = compilation.batch.bindings.find(item => item.original === tensor);
        if (!binding) {
            throw new Error(`バッチ化した変数がありません: ${tensor.name}`);
        }
        return binding.batched;
    }
    const assignments: string[] = [];
    /**
     * @brief 外部データを検査し、配列へ初期値を設定するC++の代入文を追加する。
     * @param tensor 値を設定するバッチ化後または共有の配列。
     * @param value 設定するスカラーまたは入れ子配列。
     * @param label エラーへ表示する配列名。
     */
    function assign(tensor: TensorVariable, value: unknown, label: string): void {
        const values = flattenTensorValues(value, tensor.shape, label);
        assignments.push(`        ${member(tensor)}.values = {${values.map(floatLiteral).join(", ")}};`);
    }
    for (const input of layer.inputs) {
        assign(batched(input), data.inputs[input.name], "inputs." + input.name);
    }
    for (const parameter of layer.parameters) {
        assign(batched(parameter), data.parameters[parameter.name], "parameters." + parameter.name);
    }
    const layerValues = new Set(compilation.batch.bindings.map(binding => binding.batched));
    const targets = compilation.loss?.inputs.filter(input => !layerValues.has(input)) ?? [];
    if (targets.length !== 1 || layer.outputs.length !== 1) {
        throw new Error("CLIは出力1個と教師値1個の学習用成果物を必要とします。");
    }
    assign(targets[0], data.target, "target");
    const gradients: string[] = [];
    for (const [index, gradient] of compilation.simplified.gradients.entries()) {
        const binding = compilation.batch.bindings.find(item => item.batched === gradient.input);
        const name = binding?.original.name ?? gradient.input.name;
        const key = (index === 0 ? "" : ",") + JSON.stringify(name) + ":";
        gradients.push(`        std::cout << ${JSON.stringify(key)};`);
        gradients.push(`        writeTensor(${member(gradient.gradient)});`);
    }
    return `/**
 * @file main.cpp
 * @brief CLIが実データの設定と生成カーネルの呼出し用に作った実行入口。
 */
#include "model.h"
#include "tensor.h"
#include <cmath>
#include <exception>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

/**
 * @brief 有限のfloat32値をJSONの数値として出力する。
 * @param value 計算結果の値。
 */
void writeNumber(float value) {
    if (!std::isfinite(value)) {
        throw std::runtime_error("Non-finite kernel result");
    }
    std::cout << value;
}

/**
 * @brief 配列の形状と全要素をJSONへ出力する。
 * @param tensor 生成した層が所有する配列。
 */
void writeTensor(const uroa::tensor::Tensor &tensor) {
    std::cout << "{\\\"shape\\\":[";
    for (std::size_t index = 0; index < tensor.shape.size(); ++index) {
        if (index != 0) {
            std::cout << ",";
        }
        std::cout << tensor.shape[index];
    }
    std::cout << "],\\\"values\\\":[";
    for (std::size_t index = 0; index < tensor.values.size(); ++index) {
        if (index != 0) {
            std::cout << ",";
        }
        writeNumber(tensor.values[index]);
    }
    std::cout << "]}";
}

/**
 * @brief 1バッチの順伝播・損失・逆伝播を実行する。
 * @return 成功時0、計算または出力エラー時1。
 */
int main() {
    try {
        ${artifact.className} model;
${assignments.join("\n")}
        model.forward();
        const float loss = model.loss();
        model.backward();
        std::cout << std::setprecision(std::numeric_limits<float>::max_digits10);
        std::cout << "{\\\"output\\\":";
        writeTensor(${member(batched(layer.outputs[0]))});
        std::cout << ",\\\"loss\\\":";
        writeNumber(loss);
        std::cout << ",\\\"gradients\\\":{";
${gradients.join("\n")}
        std::cout << "}}\\n";
        return std::cout ? 0 : 1;
    }
    catch (const std::exception &error) {
        std::cerr << error.what() << "\\n";
        return 1;
    }
}
`;
}
