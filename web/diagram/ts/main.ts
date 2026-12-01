/**
 * diagram専用入口。文字・翻訳・音声の共通処理とdiagramを初期化する。
 * shared/lifecycle.tsが初期化途中の停止と逆順の破棄を所有する。
 * Start/Stopの連鎖はruntime.ts、Python VMの停止はその購読者が担当する。
 */
import { cancelSpeech, disposeSpeech, initSpeech } from "@shared/i18n/speech";
import { msg } from "@shared/core/util";
import { initDiagram, stopDiagram, disposeDiagram } from './index';
import { initURL } from './diagram_util';
import { initI18n } from '@shared/i18n/reading';
import { setIsProof } from '@parser';
import { AppLifecycle } from '@shared/lifecycle';
import { isColab } from '@shared/assets';

export let application: AppLifecycle;

/** DOM準備後に一度だけ起動し、ページ終了時に全画面の資源を解放する。 */
export function boot(): void {
    if (window.uroaApp) {
        application = window.uroaApp;
        return;
    }
    initURL();
    application = new AppLifecycle([
        {
            // 文字・翻訳の共有状態とTTSの音声イベントを、編集器を作る前に準備する。
            init: async () => {
                await initI18n();
                // 従来gameの初期化で設定していたCalcBlock／CompareBlockの解析モードを維持する。
                setIsProof(true);
                initSpeech();
            },
            stop: cancelSpeech,
            dispose: () => {
                window.removeEventListener('pagehide', pagehide);
                disposeSpeech();
            },
        },
        { init: initDiagram, stop: stopDiagram, dispose: disposeDiagram },
    ], () => msg('diagram ready'));
    window.uroaApp = application;
    const pagehide = (event: PageTransitionEvent) => {
        if (event.persisted) {
            application.stop();
        }
        else {
            void dispose().catch(error => console.error('uroa-py cleanup failed', error));
        }
    };
    window.addEventListener('pagehide', pagehide);
    async function dispose(): Promise<void> {
        window.removeEventListener('pagehide', pagehide);
        await application.dispose();
    }
    if (import.meta.hot) {
        import.meta.hot.dispose(() => {
            void dispose();
        });
    }
    void application.start().catch(error => console.error('uroa-py initialization failed', error));
}

declare global {
    interface Window {
        // 既存の診断用API名を維持する。startは教材再生ではなく初期化を共有する。
        uroaApp?: AppLifecycle;
    }
}

// Colabはcolab-main.tsが前回の資源を解放してから明示的に起動する。
if (!isColab) {
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', boot, { once: true });
    }
    else {
        boot();
    }
}
