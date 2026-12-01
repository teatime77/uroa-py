/** Colabの出力セルでdiagramを起動し、再実行時は前回のイベント・VM・DOMを解放する。 */
import { boot, application } from "./main";
import { imageURL } from "@shared/assets";

/** セルに表示した初期化状態。失敗時もコンソールだけに隠さない。 */
const status = document.getElementById("colab-status")!;

/** Colab公式の出力例と同じ高さ調整API。通常のブラウザーで開く場合は存在しない。 */
declare const google: { colab?: { output?: { setIframeHeight?(height: number, resize: boolean): void } } } | undefined;

/** 表示済みの同一セルを再実行しても、古い所有者を新しい画面で再利用しない。 */
async function start(): Promise<void> {
    try {
        await window.uroaApp?.dispose();
        window.uroaApp = undefined;
        // 大きいPNGをHTMLとJSへ二重に埋め込まず、同じ辞書から画像要素へ渡す。
        const images = [...document.querySelectorAll<HTMLImageElement>("img[data-uroa-image]")];
        for (const image of images) {
            image.src = imageURL(image.dataset.uroaImage!);
        }
        await Promise.all(images.map(image => image.decode()));
        boot();
        await application.start();
        if (typeof google !== "undefined") {
            google?.colab?.output?.setIframeHeight?.(document.getElementById("uroa-colab-root")!.clientHeight, true);
        }
        status.textContent = "diagram ready — Colab";
    }
    catch (error) {
        status.textContent = `diagramを初期化できません: ${error instanceof Error ? error.message : String(error)}`;
    }
}

void start();
