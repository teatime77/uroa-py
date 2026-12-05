/**
 * Formal向けPythonの構文・署名・本体の型・所有状態解析の公開入口。
 * 構文・宣言はsyntax/parser/formal-semantic、本体と所有権はformal-body/ownershipに置く。
 * 新仕様の弱参照アクセス・共通管理テーブルへの移行は未完了。実行・コード生成は提供しない。
 */
export {
    TypeExpression, TypedDeclarationStatement, Variable, Fn, Domain, Module
} from "./syntax.js";
export type { PythonLanguageProfile } from "./syntax.js";
export { Parser, parsePython } from "./parser.js";
export type { PythonParseOptions } from "./parser.js";
export {
    FormalDeclarationResolver, resolveFormalDeclarations, analyzeFormalDeclarations
} from "./formal-semantic.js";
export type {
    FormalType, FormalParameterSignature, FormalFunctionSignature,
    FormalFieldSignature, FormalClassSignature, FormalDeclarationAnalysis
} from "./formal-semantic.js";
export { analyzeFormalBodies, FormalBodyAnalyzer } from "./formal-body.js";
export { analyzeFormalStage1B, analyzeFormalOwnership, FormalOwnershipChecker } from "./ownership.js";
