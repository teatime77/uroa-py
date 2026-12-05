/** Formalの1-Cの公開解析入口。ストア・例外構文・コード生成と実行への接続は後続段階。 */
export { FormalBorrowWithStatement } from "./syntax.js";
export * from "./borrow-types.js";
export {
    FormalBorrowBodyAnalyzer, FormalBorrowChecker, formalPlacesMayOverlap, containsFormalBorrow,
    analyzeFormalBorrowBodies, analyzeFormalBorrows, analyzeFormalStage1C
} from "./borrow.js";
