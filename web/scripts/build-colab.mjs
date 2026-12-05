/** diagramを単一HTMLへ束ね、共有C++ VMのソースとともにColabノートブックへ内包する。 */
import { readFile, readdir, mkdir, writeFile } from "node:fs/promises";
import { dirname, resolve, relative } from "node:path";
import { fileURLToPath } from "node:url";
import { build } from "vite";
import { strToU8, zipSync } from "fflate";

/** このスクリプトの位置から解決し、作業ディレクトリーやWindowsの絶対パスへ依存しない。 */
const web = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const project = resolve(web, "..");
const output = resolve(project, "platforms/colab/dist");

/** 実在するファイルを列挙する。生成物・隠しファイル・依存ディレクトリーは呼出元の対象へ含めない。 */
async function files(directory) {
    const result = [];
    for (const entry of await readdir(directory, { withFileTypes: true })) {
        const path = resolve(directory, entry.name);
        if (entry.isDirectory()) {
            result.push(...await files(path));
        }
        else if (entry.isFile()) {
            result.push(path);
        }
    }
    return result.sort();
}

/** 必要な公開資産だけを集め、実行JSから参照できる辞書にする。 */
const embedded = { text: {}, images: {} };
for (const directory of ["diagram/images", "diagram/data", "diagram/python", "diagram/device", "i18n/translation"]) {
    for (const path of await files(resolve(web, "public", directory))) {
        const name = "/" + relative(resolve(web, "public"), path).replaceAll("\\", "/");
        const bytes = await readFile(path);
        if (directory === "diagram/images") {
            const mime = path.endsWith(".svg") ? "image/svg+xml" : "image/png";
            embedded.images[name] = `data:${mime};base64,${bytes.toString("base64")}`;
        }
        else {
            embedded.text[name] = bytes.toString("utf8");
        }
    }
}
for (const [directory, extension] of [["data", ".json"], ["python", ".py"]]) {
    const prefix = `/diagram/${directory}/`;
    embedded.text[`/diagram/${directory}-list.json`] = JSON.stringify(Object.keys(embedded.text)
        .filter(name => name.startsWith(prefix) && name.endsWith(extension)).map(name => name.slice(prefix.length)).sort());
}

/** publicをコピーせず、通常版の空の資産モジュールだけをビルド時に置換する。 */
const assetPlugin = {
    name: "uroa-colab-assets",
    enforce: "pre",
    resolveId(source, importer) {
        if (source === "./embedded-assets" && importer?.replaceAll("\\", "/").endsWith("/shared/assets.ts")) {
            return "\0uroa-colab-assets";
        }
        // ColabはネイティブVMを使う。未選択のブラウザー入口からWorkerとCコンパイラーを取り込まない。
        if (source === "./browser-runtime" && importer?.replaceAll("\\", "/").includes("/diagram/ts/python/")) {
            return "\0uroa-colab-runtime";
        }
    },
    load(id) {
        if (id === "\0uroa-colab-assets") {
            return `export const embeddedAssets = ${JSON.stringify(embedded)};`;
        }
        if (id === "\0uroa-colab-runtime") {
            // PythonBlockがColabのRemoteを解析時に拒否する。到達した場合も模擬実行せず失敗させる。
            return `export { ColabPythonRuntime as BrowserPythonRuntime } from ${JSON.stringify(resolve(web, "diagram/ts/python/colab-runtime.ts").replaceAll("\\", "/"))};
                export class BrowserRemoteRuntime { constructor() { throw new Error("ColabではRemote RPCは未対応です。"); } }`;
        }
    }
};

const result = await build({
    configFile: false,
    root: web,
    mode: "colab",
    publicDir: false,
    // JSONのtypeName・ブロック登録・コピーはconstructor.nameを使う。圧縮時も元の名前を必ず保持する。
    esbuild: { keepNames: true },
    resolve: { alias: { "@shared": resolve(web, "shared"), "@parser": resolve(web, "shared/parser/index.ts") } },
    plugins: [assetPlugin],
    build: {
        target: "es2022",
        minify: "esbuild",
        sourcemap: false,
        write: false,
        modulePreload: false,
        lib: { entry: resolve(web, "diagram/ts/colab-main.ts"), name: "UroaColab", formats: ["iife"] },
        rollupOptions: { output: { inlineDynamicImports: true } }
    }
});
const bundles = Array.isArray(result) ? result : [result];
const chunks = bundles.flatMap(bundle => bundle.output);
const scripts = chunks.filter(chunk => chunk.type === "chunk");
if (scripts.length !== 1 || chunks.some(chunk => chunk.type === "asset" && !chunk.fileName.endsWith(".css"))) {
    throw new Error("Colabビルドに外部のWorker・Wasm・分割JSが残っています。");
}

let html = await readFile(resolve(web, "diagram/index.html"), "utf8");
html = html.replace(/<script\b[^>]*src="\/diagram\/ts\/main\.ts"[^>]*><\/script>/, "");
html = html.replace(/<img\b[^>]*\bsrc="([^"]+)"[^>]*>/g, (element, src) => {
    const key = src.startsWith("./") ? "/diagram/" + src.slice(2) : src;
    if (!embedded.images[key]) {
        throw new Error(`画像を埋め込めません: ${src}`);
    }
    return element.replace(`src="${src}"`, `data-uroa-image="${key}"`);
});
// 固定高を持たせ、絶対配置のCanvasだけの出力がColabで高さ0にならないようにする。
html = html.replace(/<body>/, '<body><section id="uroa-colab-root" style="position:relative;width:100%;height:760px">');
html = html.replace('id="module-layers-container" style="position: relative; width: 100%; height: 100%;"',
    'id="module-layers-container" style="position: relative; width: 100%; height: 732px;"');
const css = chunks.filter(chunk => chunk.type === "asset").map(chunk => String(chunk.source)).join("\n");
const licensePaths = ["web/LICENSE", "web/diagram/LICENSE", "web/shared/parser/LICENSE", "web/shared/i18n/LICENSE", "runtime/LICENSE"];
const licenses = await Promise.all(licensePaths.map(async path => `/*! ${path}\n${await readFile(resolve(project, path), "utf8")}\n*/`));
const script = (licenses.join("\n") + "\n" + scripts[0].code).replace(/<\/script/gi, "<\\/script");
html = html.replace("</body>", () => `<div id="colab-status" role="status" style="height:28px;background:white;color:#17384f">diagramを初期化しています…</div></section>
<style>${css}</style>
<script>${script}</script>
</body>`);
if (/<(?:script|link)\b[^>]*(?:src|href)=/i.test(html) || /<img\b[^>]*src="(?!data:)/i.test(html)) {
    throw new Error("HTMLに外部の表示資産が残っています。");
}
await mkdir(output, { recursive: true });
await writeFile(resolve(output, "diagram-colab.html"), html, "utf8");

/** ビルド用の共有ソースを同じ成果物へ含め、ColabでGit・Node・HTTPを必要としない。 */
const archive = { "diagram-colab.html": strToU8(html) };
const sourcePaths = [
    ...await files(resolve(project, "runtime/vm/include")),
    ...await files(resolve(project, "runtime/protocol/include")),
    ...["bytecode_vm.cpp", "bytecode_format.cpp", "bytecode_validation.cpp", "bytecode_heap.cpp", "numpy_native.cpp", "server_values.cpp"]
        .map(name => resolve(project, "runtime/vm/src", name)),
    resolve(project, "runtime/protocol/src/uroa_wire.generated.cpp"),
    ...licensePaths.map(path => resolve(project, path)),
    resolve(project, "platforms/colab/src/main.cpp"),
    resolve(project, "platforms/colab/build.py"),
    resolve(project, "platforms/colab/runner.py")
];
for (const path of sourcePaths) {
    archive[relative(project, path).replaceAll("\\", "/")] = new Uint8Array(await readFile(path));
}
const archiveBytes = zipSync(archive, { level: 9 });
const payload = Buffer.from(archiveBytes).toString("base64");
const codeCell = (id, source) => ({ id, cell_type: "code", metadata: {}, execution_count: null, outputs: [],
    source: source.match(/[^\n]*\n|[^\n]+$/g) ?? [] });
const notebook = {
    nbformat: 4,
    nbformat_minor: 5,
    metadata: { kernelspec: { display_name: "Python 3", language: "python", name: "python3" },
        language_info: { name: "python" }, colab: { name: "uroa-py.ipynb" } },
    cells: [
        { id: "intro", cell_type: "markdown", metadata: {}, source: [
            "# uroa-py：diagramと共有C++ Python VM\n",
            "CPUランタイムで、次の3セルを上から実行してください。HTTPサーバー・外部JS・Git・Node.jsは不要です。\n",
            "準備後はPythonブロックの実行先Colabから実行します。初期ホストはversion 7、print、共有VMの演算・配列に対応します。\n",
            "Pythonツールを画面へドラッグし、最大化 → Open → colab-basic.py → Startで最初の例を実行できます。\n",
            "Remote RPC、数値カーネル、ステップデバッグ、機器接続はこのColab実行先の対象外です。実行は30秒・出力256KiBまでです。\n",
            "ノートブックを再接続した場合は先頭から実行してください。表示セルの再実行は旧VMを停止します。"
        ] },
        codeCell("unpack", `#@title 1. 教材ファイルを展開\n# このノートブックと同じビルドのHTML・共有VMソースを展開する。\nimport base64\nimport io\nfrom pathlib import Path\nimport zipfile\n\nuroa_root = Path('/content/uroa-py-colab')\nuroa_root.mkdir(exist_ok=True)\nwith zipfile.ZipFile(io.BytesIO(base64.b64decode('${payload}'))) as archive:\n    archive.extractall(uroa_root)\nprint('uroa-pyの展開が完了しました。')\n`),
        codeCell("build", `# 前回の実行を止めてから共有C++ VMをビルドする。\nimport runpy\n\nif 'uroa_runtime' in globals():\n    uroa_runtime.close()\nuroa_build = runpy.run_path(str(uroa_root / 'platforms/colab/build.py'))\nuroa_executable = uroa_build['build'](uroa_root, uroa_root / 'uroa-vm')\nprint('共有C++ VMのビルドが完了しました。')\n`),
        codeCell("display", `# コールバックを登録し、単一HTMLのdiagramを出力欄で起動する。\nfrom IPython.display import HTML, display\n\nif 'uroa_runtime' in globals():\n    uroa_runtime.close()\nuroa_runner = runpy.run_path(str(uroa_root / 'platforms/colab/runner.py'))\nuroa_runtime = uroa_runner['ColabRuntime'](uroa_executable)\nuroa_runner['register'](uroa_runtime)\ndisplay(HTML(filename=str(uroa_root / 'diagram-colab.html')))\n`)
    ]
};
// 配布データの長いbase64はColabのフォーム表示へ畳み、学習者は準備セルを実行するだけにする。
notebook.cells[1].metadata.cellView = "form";
await writeFile(resolve(output, "uroa-py.ipynb"), JSON.stringify(notebook, null, 2) + "\n", "utf8");
await writeFile(resolve(output, "uroa-py-colab.zip"), archiveBytes);
console.log(`Colab: HTML ${Buffer.byteLength(html).toLocaleString()} bytes, text ${Object.keys(embedded.text).length}, images ${Object.keys(embedded.images).length}`);
console.log(output);
