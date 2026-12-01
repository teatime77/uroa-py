/**
 * 公開入口、HTML/CSSのローカル参照、publicの全実行資産、Open一覧、WorkerとVMを静的照合する。
 * 外部CDN、動的な機器URL、GPU描画、ブラウザー操作、VM実行そのものは検証しない。
 */
import { readdir, readFile, stat } from 'node:fs/promises';
import { dirname, isAbsolute, relative, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHash } from 'node:crypto';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const dist = process.argv[2] ? resolve(process.argv[2]) : resolve(root, 'dist');
const errors = [];
const origin = 'https://uroa-py.invalid';

/** 指定フォルダー以下の通常ファイルを相対パスで列挙する。 */
async function files(directory, prefix = '') {
    const result = [];
    for (const entry of await readdir(directory, { withFileTypes: true })) {
        const name = prefix + entry.name;
        if (entry.isDirectory()) {
            result.push(...await files(resolve(directory, entry.name), name + '/'));
        }
        else if (entry.isFile()) {
            result.push(name);
        }
    }
    return result;
}

/** 欠落した通常ファイルを診断へ加える。 */
async function requireFile(path, description) {
    try {
        if ((await stat(path)).isFile()) {
            return true;
        }
    }
    catch (error) {
        if (error.code !== 'ENOENT') {
            throw error;
        }
    }
    errors.push(`Missing file: ${description}`);
    return false;
}

/** 外部URLを除き、配信ルートから参照先を解決する。 */
async function checkReference(page, reference) {
    const url = new URL(reference, `${origin}/${page}`);
    if (url.origin !== origin || reference.startsWith('#')) {
        return false;
    }
    const pathname = decodeURIComponent(url.pathname);
    if (/\.(?:tsx?|mts|cts)$/i.test(pathname)) {
        errors.push(`Uncompiled TypeScript reference in ${page}: ${reference}`);
    }
    const target = resolve(dist, '.' + pathname);
    const rel = relative(dist, target);
    if (rel.startsWith('..') || isAbsolute(rel)) {
        errors.push(`Reference outside dist in ${page}: ${reference}`);
        return false;
    }
    return requireFile(target, `${page} -> ${reference}`);
}

function attribute(tag, name) {
    return tag.match(new RegExp(`\\b${name}\\s*=\\s*(["'])(.*?)\\1`, 'i'))?.[2];
}

/** HTML断片も含め、画像・スクリプト・スタイルの参照を確認する。 */
async function checkPage(page) {
    const html = await readFile(resolve(dist, page), 'utf8');
    let hasModule = false;
    for (const match of html.matchAll(/<(script|link|img|audio|source)\b[^>]*>/gi)) {
        const tag = match[0];
        const name = match[1].toLowerCase();
        const reference = attribute(tag, name === 'link' ? 'href' : 'src');
        if (!reference) {
            continue;
        }
        const exists = await checkReference(page, reference);
        if (name === 'script' && attribute(tag, 'type') === 'module' && exists) {
            hasModule = true;
        }
    }
    if (page === 'diagram/index.html' && !hasModule) {
        errors.push('Missing diagram module entry');
    }
    if (page === 'index.html' && !html.includes('./diagram/index.html')) {
        errors.push('Missing diagram redirect');
    }
    if (/\b(?:movie_ts|firebase_ts)\./.test(html)) {
        errors.push(`Obsolete global event handler in ${page}`);
    }
}

/** 公開した一覧がpublicの実ファイル名と一致することを確認する。 */
async function checkList(directory, extension) {
    const source = resolve(root, 'public/diagram', directory);
    let entries = [];
    try {
        entries = await readdir(source, { withFileTypes: true });
    }
    catch (error) {
        if (error.code !== 'ENOENT') {
            throw error;
        }
    }
    const expected = entries.filter(entry => entry.isFile() && entry.name.toLowerCase().endsWith(extension))
        .map(entry => entry.name).sort();
    const actual = JSON.parse(await readFile(resolve(dist, `diagram/${directory}-list.json`), 'utf8'));
    if (JSON.stringify(expected) !== JSON.stringify(actual)) {
        errors.push(`Diagram ${directory} list mismatch`);
    }
}

try {
    const output = await files(dist);
    for (const page of ['index.html', 'diagram/index.html']) {
        await requireFile(resolve(dist, page), page);
    }
    for (const page of output.filter(name => name.endsWith('.html'))) {
        await checkPage(page);
    }
    for (const css of output.filter(name => name.endsWith('.css'))) {
        const text = await readFile(resolve(dist, css), 'utf8');
        for (const match of text.matchAll(/url\(\s*["']?([^"')]+)["']?\s*\)/g)) {
            await checkReference(css, match[1].trim());
        }
    }
    // fetchや動的importが使う資産も、HTML参照の有無によらず全て同じバイト列で配布する。
    const publicFiles = await files(resolve(root, 'public'));
    for (const name of publicFiles) {
        if (await requireFile(resolve(dist, name), name)) {
            const source = await readFile(resolve(root, 'public', name));
            const target = await readFile(resolve(dist, name));
            if (!source.equals(target)) {
                errors.push(`Public asset mismatch: ${name}`);
            }
        }
    }
    await checkList('data', '.json');
    await checkList('python', '.py');
    // シェーダー・画像の固定URLもソースから照合する。変数を含むURLはpublic全件の照合で補う。
    const webgpuSources = resolve(root, 'shared/webgpu');
    for (const name of (await files(webgpuSources)).filter(name => name.endsWith('.ts'))) {
        const source = await readFile(resolve(webgpuSources, name), 'utf8');
        for (const match of source.matchAll(/["'`](\/webgpu\/[^"'`$]+)["'`]/g)) {
            await checkReference('diagram/index.html', match[1]);
        }
    }
    // 同梱図が示すPythonソース名もcloneで欠落しないことを確認する。
    for (const name of publicFiles.filter(name => name.startsWith('diagram/data/') && name.endsWith('.json'))) {
        const sample = JSON.parse(await readFile(resolve(dist, name), 'utf8'));
        const checkSource = async value => {
            if (!value || typeof value !== 'object') {
                return;
            }
            if (typeof value.sourceFilename === 'string' && value.sourceFilename) {
                await requireFile(resolve(dist, 'diagram/python', value.sourceFilename), `${name} -> ${value.sourceFilename}`);
            }
            for (const child of Object.values(value)) {
                await checkSource(child);
            }
        };
        await checkSource(sample);
    }
    const runtime = resolve(dist, 'diagram/runtime/v1');
    const manifest = JSON.parse(await readFile(resolve(runtime, 'assets.json'), 'utf8'));
    if (manifest.wccCommit !== '659a1773f20499864a8c3fdc7cd25cb506092bc1' || manifest.emscriptenVersion !== '4.0.23') {
        errors.push('Browser runtime toolchain version mismatch');
    }
    for (const name of ['python-vm.mjs', 'python-vm.wasm', 'wccfiles.zip']) {
        const bytes = await readFile(resolve(runtime, name));
        if (manifest.files[name]?.sha256 !== createHash('sha256').update(bytes).digest('hex') || manifest.files[name]?.bytes !== bytes.length) {
            errors.push(`Browser runtime hash mismatch: ${name}`);
        }
    }
    for (const name of ['wcc-LICENSE.txt', 'emscripten-LICENSE.txt', 'third-party-licenses.txt']) {
        await requireFile(resolve(runtime, name), name);
    }
    for (const prefix of ['assets/browser-vm-worker-', 'assets/browser-kernel-worker-']) {
        if (!output.some(name => name.startsWith(prefix) && name.endsWith('.js'))) {
            errors.push(`Browser worker missing: ${prefix}`);
        }
    }
    for (const app of ['algebra', 'game', 'movie', 'webgpu', 'plane', 'parser', 'layout']) {
        if (output.includes(`${app}/index.html`)) {
            errors.push(`Unneeded application page: ${app}`);
        }
    }
    if (errors.length) {
        console.error(errors.join('\n'));
        process.exitCode = 1;
    }
    else {
        console.log(`dist OK: diagram entry, local HTML/CSS references, ${publicFiles.length} public assets, sample lists, workers and VM hashes.`);
    }
}
catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}
