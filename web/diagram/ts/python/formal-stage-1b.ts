/** formalの1-Bの型・本体解析・所有権検査の公開入口。実行とコード生成は提供しない。 */
export * from "./formal-types.js";
export { FormalBodyAnalyzer, analyzeFormalBodies } from "./formal-body.js";
export { FormalOwnershipChecker, analyzeFormalOwnership, analyzeFormalStage1B } from "./ownership.js";
