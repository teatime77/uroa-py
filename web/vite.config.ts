/**
 * diagramのHTMLをViteで変換し、publicから実行資産を配信する。
 * sharedは通常のTSモジュール。別アプリのHTML生成・上書き・資産コピーは行わない。
 */
import { defineConfig, type Plugin } from 'vite';
import { readdir } from 'node:fs/promises';
import { resolve } from 'node:path';

/**
 * Openの一覧を開発時・公開時に同じURLで提供する。
 * 教材フォルダーがない場合は空一覧とし、個別ファイルはpublicから配信する。
 */
function diagramFileListPlugin(directory: string, extension: string): Plugin {
    const listPath = `/diagram/${directory}-list.json`;
    const listFiles = async () => {
        let entries;
        try {
            entries = await readdir(resolve(import.meta.dirname, 'public/diagram', directory), { withFileTypes: true });
        }
        catch (error) {
            if ((error as NodeJS.ErrnoException).code === 'ENOENT') {
                return '[]';
            }
            throw error;
        }
        return JSON.stringify(entries.filter(entry => entry.isFile() && entry.name.toLowerCase().endsWith(extension))
            .map(entry => entry.name).sort());
    };
    return {
        name: `diagram-${directory}-list`,
        configureServer(server) {
            server.middlewares.use(async (req, res, next) => {
                if ((req.method !== 'GET' && req.method !== 'HEAD') || req.url?.split('?')[0] !== listPath) {
                    next();
                    return;
                }
                try {
                    const body = await listFiles();
                    res.setHeader('Content-Type', 'application/json; charset=utf-8');
                    res.setHeader('Cache-Control', 'no-store');
                    res.end(req.method === 'HEAD' ? undefined : body);
                }
                catch {
                    res.statusCode = 500;
                    res.end('Unable to list diagram files.');
                }
            });
        },
        async generateBundle() {
            this.emitFile({ type: 'asset', fileName: listPath.slice(1), source: await listFiles() });
        },
    };
}

export default defineConfig({
    // 非同期ES moduleを使うBinaryenと、C++ VMのWorkerを維持する。
    worker: { format: 'es' },
    base: './',
    build: {
        target: 'esnext',
        minify: false,
        sourcemap: true,
        emptyOutDir: true,
        outDir: 'dist',
        rollupOptions: {
            input: {
                home: resolve(import.meta.dirname, 'index.html'),
                diagram: resolve(import.meta.dirname, 'diagram/index.html'),
            },
        },
    },
    resolve: {
        alias: {
            '@shared': resolve(import.meta.dirname, 'shared'),
            '@parser': resolve(import.meta.dirname, 'shared/parser'),
            '@algebra': resolve(import.meta.dirname, 'shared/algebra'),
            '@layout': resolve(import.meta.dirname, 'shared/layout'),
            '@plane': resolve(import.meta.dirname, 'shared/plane'),
            '@uroa-firebase': resolve(import.meta.dirname, 'shared/firebase'),
            '@webgpu': resolve(import.meta.dirname, 'shared/webgpu'),
            '@game': resolve(import.meta.dirname, 'shared/game'),
            '@movie': resolve(import.meta.dirname, 'shared/movie'),
        },
    },
    plugins: [diagramFileListPlugin('data', '.json'), diagramFileListPlugin('python', '.py')],
});
