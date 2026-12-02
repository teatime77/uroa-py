/**
 * @file build-dl-cli.mjs
 * @brief 共通の数式処理とCLIを、Node.js用の単一mjsへ束ねる。C++のビルドや実行はしない。
 */
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { build } from "vite";

/**
 * @brief このファイルからwebを解決し、通常のWebビルド設定やpublicのコピーを使用しない。
 */
const web = resolve(dirname(fileURLToPath(import.meta.url)), "..");
await build({
    configFile: false,
    root: web,
    publicDir: false,
    resolve: {
        alias: { "@shared": resolve(web, "shared") }
    },
    build: {
        ssr: resolve(web, "scripts/dl-cli.ts"),
        target: "node22",
        outDir: resolve(web, "tmp"),
        emptyOutDir: false,
        minify: false,
        sourcemap: false,
        rollupOptions: {
            output: { entryFileNames: "dl-cli.mjs", inlineDynamicImports: true }
        }
    }
});
