/** serverの1-Bの型・本体解析・所有権検査の公開入口。実行とコード生成は提供しない。 */
export * from "./server-types.js";
export { ServerBodyAnalyzer, analyzeServerBodies } from "./server-body.js";
export { ServerOwnershipChecker, analyzeServerOwnership, analyzeServerStage1B } from "./ownership.js";
