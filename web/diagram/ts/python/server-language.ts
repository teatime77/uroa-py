/**
 * サーバー向けPythonの1-A/1-B（構文・署名・本体の型・所有権解析）の公開入口。
 * 構文・宣言はsyntax/parser/server-semantic、本体と所有権はserver-body/ownershipに置く。
 * 借用検査と実行・コード生成は提供しない。
 */
export {
    TypeExpression, TypedDeclarationStatement, Variable, Fn, Domain, Module
} from "./syntax.js";
export type { PythonLanguageProfile } from "./syntax.js";
export { Parser, parsePython } from "./parser.js";
export type { PythonParseOptions } from "./parser.js";
export {
    ServerDeclarationResolver, resolveServerDeclarations, analyzeServerDeclarations
} from "./server-semantic.js";
export type {
    ServerType, ServerTypeUse, ServerParameterSignature, ServerFunctionSignature,
    ServerFieldSignature, ServerClassSignature, ServerDeclarationAnalysis
} from "./server-semantic.js";
export { analyzeServerBodies, ServerBodyAnalyzer } from "./server-body.js";
export { analyzeServerStage1B, analyzeServerOwnership, ServerOwnershipChecker } from "./ownership.js";
