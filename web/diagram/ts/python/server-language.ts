/**
 * サーバー向けPythonの1-A（構文・型注釈・宣言・署名解析）の公開入口。
 * 実装は既存のsyntax/parserとserver-semanticに置き、実行・コード生成は提供しない。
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
