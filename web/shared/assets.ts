/** 通常版の公開ファイルと、Colab単一HTMLの埋込み資産を同じ読込み箇所へ渡す。 */
import { embeddedAssets } from "./embedded-assets";

/** ViteのColabビルドでだけtrueになる。Node.jsで型解析を使う場合のenv未定義も許可する。 */
export const isColab = import.meta.env?.MODE === "colab";

/** アイコンの公開URLを、Colab版では埋込み画像のdata URLへ置き換える。 */
export function imageURL(path: string): string {
    if (!embeddedAssets) {
        return path;
    }
    const image = embeddedAssets.images[path];
    if (image === undefined) {
        throw new Error(`HTML内に画像がありません: ${path}`);
    }
    return image;
}

/**
 * 同梱する公開資産を取得する。Colabではネットワークへフォールバックしない。
 * queryはキャッシュ制御用なので埋込み辞書のキーには含めない。外部サービスの通信には使わない。
 * @param path 公開URL。画像以外の翻訳・API定義・教材・一覧を対象とする。
 * @param options 通常版のfetchと、Colabでの取消確認に使う。
 */
export async function fetchAsset(path: string, options?: RequestInit): Promise<Response> {
    options?.signal?.throwIfAborted();
    if (!embeddedAssets) {
        return fetch(path, options);
    }
    const key = decodeURIComponent(new URL(path, location.href).pathname);
    const text = embeddedAssets.text[key];
    if (text === undefined) {
        throw new Error(`HTML内に資産がありません: ${key}`);
    }
    return new Response(text, { headers: { "Content-Type": "text/plain; charset=utf-8" } });
}
