/**
 * diagram専用入口。diagram、game、WebGPU、movieの順に初期化する。
 * shared/lifecycle.tsが初期化途中の停止と逆順の破棄を所有する。
 * 子画面への切替はdiagram_util.ts、Start/Stopの連鎖はruntime.tsが担当する。
 */
import { cancelSpeech, disposeSpeech } from "@shared/i18n/speech";
import { msg } from "@shared/core/util";
import { initDiagram, stopDiagram, disposeDiagram } from './index';
import { initURL, setOnLeaveModule } from './diagram_util';
import { setStopChildren } from './runtime';
import { initGame, stopGame, disposeGame } from '@game';
import { initMovie, stopMovie, disposeMovie } from '@movie';
import { initWebGPU, stopWebGPU, disposeWebGPU } from '@webgpu';
import { AppLifecycle } from '@shared/lifecycle';

export let application: AppLifecycle;

/** DOM準備後に一度だけ起動し、ページ終了時に全画面の資源を解放する。 */
function boot(): void {
    if (window.uroaApp) {
        application = window.uroaApp;
        return;
    }
    initURL();
    setStopChildren(() => {
        stopGame();
        stopMovie();
        stopWebGPU();
    });
    setOnLeaveModule(id => {
        if (id === 'layer-game') {
            stopGame();
        }
        if (id === 'layer-movie') {
            stopMovie();
        }
        if (id === 'layer-webgpu') {
            stopWebGPU();
        }
    });
    application = new AppLifecycle([
        {
            init: async () => {},
            stop: cancelSpeech,
            dispose: () => {
                window.removeEventListener('pagehide', pagehide);
                disposeSpeech();
                setStopChildren(() => {});
                setOnLeaveModule(() => {});
            },
        },
        { init: initDiagram, stop: stopDiagram, dispose: disposeDiagram },
        { init: initGame, stop: stopGame, dispose: disposeGame },
        { init: initWebGPU, stop: stopWebGPU, dispose: disposeWebGPU },
        { init: initMovie, stop: stopMovie, dispose: disposeMovie },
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
        uroaApp: AppLifecycle;
    }
}

if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', boot, { once: true });
}
else {
    boot();
}
