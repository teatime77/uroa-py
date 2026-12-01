/** 生成した単一HTML・ノートブック・共有ソースの対応を静的確認する。ブラウザーやVMは起動しない。 */
import { readFile, readdir } from "node:fs/promises";
import { dirname, resolve, relative, isAbsolute } from "node:path";
import { fileURLToPath } from "node:url";
import { Script } from "node:vm";
import { unzipSync } from "fflate";

/** 出力先はbuild-colab.mjsと同じリポジトリー内に固定する。 */
const project = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const output = resolve(project, "platforms/colab/dist");
const decoder = new TextDecoder("utf-8", { fatal: true });
const htmlBytes = await readFile(resolve(output, "diagram-colab.html"));
const html = decoder.decode(htmlBytes);
const notebook = JSON.parse(decoder.decode(await readFile(resolve(output, "uroa-py.ipynb"))));
if (notebook.nbformat !== 4 || notebook.cells.length !== 4) {
    throw new Error("Colabノートブックの形式が不正です。");
}
for (const cell of notebook.cells) {
    if (!Array.isArray(cell.source) || cell.source.some(line => typeof line !== "string")) {
        throw new Error("セルのsourceが行配列ではありません。");
    }
    if (/\?{2,}|\ufffd/.test(cell.source.join(""))) {
        throw new Error("ノートブックの日本語が置換されています。");
    }
}
const scripts = [...html.matchAll(/<script\b([^>]*)>([\s\S]*?)<\/script>/gi)];
if (scripts.length !== 1 || scripts[0][1].includes("src=")) {
    throw new Error("実行JSが単一のインラインscriptではありません。");
}
new Script(scripts[0][2], { filename: "diagram-colab-inline.js" });
// JSONのtypeNameはconstructor.nameと照合する。esbuildのkeepNamesが出力した名前保持処理を静的に確認する。
// 教材内の文字列が残るだけでは不十分なので、クラスのstatic初期化で保持される名前を対象にする。
const classNames = new Set([...scripts[0][2].matchAll(/\bstatic\s*\{\s*[\w$]+\(\s*this\s*,\s*"([^"]+)"\s*\)/g)]
    .map(match => match[1]));
const savedTypes = new Set();
for (const name of await readdir(resolve(project, "web/public/diagram/data"))) {
    if (!name.endsWith(".json")) {
        continue;
    }
    const blocks = JSON.parse(await readFile(resolve(project, "web/public/diagram/data", name), "utf8"));
    for (const block of blocks) {
        savedTypes.add(block.typeName);
        if (!classNames.has(block.typeName)) {
            throw new Error(`保存JSONの型名が圧縮後に保持されていません: ${name}: ${block.typeName}`);
        }
    }
}
if (/\bnew\s+Worker\s*\(/.test(scripts[0][2]) || scripts[0][2].includes("wccfiles.zip")) {
    throw new Error("Colabの実行経路へブラウザー用VM・Cコンパイラーが混入しています。");
}
if (/<(?:script|link)\b[^>]*(?:src|href)=/i.test(html) || /<img\b[^>]*src="(?!data:)/i.test(html)) {
    throw new Error("外部の画面資産への参照が残っています。");
}
const encoded = notebook.cells[1].source.join("").match(/base64\.b64decode\('([A-Za-z0-9+/=]+)'\)/)?.[1];
if (!encoded) {
    throw new Error("ノートブック内に配布データがありません。");
}
const archiveBytes = Buffer.from(encoded, "base64");
if (!archiveBytes.equals(await readFile(resolve(output, "uroa-py-colab.zip")))) {
    throw new Error("ノートブックと配布アーカイブが一致しません。");
}
const archive = unzipSync(archiveBytes);
if (!Buffer.from(archive["diagram-colab.html"]).equals(htmlBytes)) {
    throw new Error("ノートブック内のHTMLが一致しません。");
}
for (const [name, bytes] of Object.entries(archive)) {
    if (name === "diagram-colab.html") {
        continue;
    }
    const path = resolve(project, name);
    const local = relative(project, path);
    if (local.startsWith("..") || isAbsolute(local) || !Buffer.from(bytes).equals(await readFile(path))) {
        throw new Error(`配布ソースが一致しません: ${name}`);
    }
}
console.log(`Colab dist OK: inline JS syntax, ${savedTypes.size} saved block names, UTF-8 notebook, ${Object.keys(archive).length} matching archive files; browser/Colab operation not checked.`);
