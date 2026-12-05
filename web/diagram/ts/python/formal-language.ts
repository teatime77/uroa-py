/**
 * Formal向けPythonの1-A/1-B（構文・署名・本体の型・所有権解析）の公開入口。
 * 構文・宣言はsyntax/parser/formal-semantic、本体と所有権はformal-body/ownershipに置く。
 * 借用検査と実行・コード生成は提供しない。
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
    FormalType, FormalTypeUse, FormalParameterSignature, FormalFunctionSignature,
    FormalFieldSignature, FormalClassSignature, FormalDeclarationAnalysis
} from "./formal-semantic.js";
export { analyzeFormalBodies, FormalBodyAnalyzer } from "./formal-body.js";
export { analyzeFormalStage1B, analyzeFormalOwnership, FormalOwnershipChecker } from "./ownership.js";
