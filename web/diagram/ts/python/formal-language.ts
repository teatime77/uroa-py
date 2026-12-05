/**
 * Formal向けPythonの1-A〜1-D（構文・署名・本体の型・所有権・借用・ストア解析）の公開入口。
 * 構文・宣言はsyntax/parser/formal-semantic、本体と所有権はformal-body/ownershipに置く。
 * 借用の寿命・競合はborrow、関連型はborrow-typesに置く。実行・コード生成は提供しない。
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
export { FormalBorrowWithStatement } from "./syntax.js";
export {
    FormalBorrowBodyAnalyzer, FormalBorrowChecker, analyzeFormalBorrowBodies, analyzeFormalBorrows, analyzeFormalStage1C
} from "./borrow.js";
export type { FormalBorrowAnalysis, FormalBorrowBodyAnalysis } from "./borrow-types.js";
export { FormalStoreResolveStatement } from "./syntax.js";
export {
    FormalStoreBodyAnalyzer, FormalStoreChecker, analyzeFormalStoreBodies, analyzeFormalStores, analyzeFormalStage1D
} from "./stores.js";
export { getFormalStoreElementType, canStoreFormalType } from "./store-types.js";
export type { FormalStoreAnalysis, FormalStoreBodyAnalysis } from "./store-types.js";
