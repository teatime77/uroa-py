/** 通常のWeb版では資産をHTTPで取得する。Colabビルドだけがこのモジュールを埋込みデータへ置き換える。 */
export interface EmbeddedAssets {
    /** 公開URLをキーとするUTF-8の翻訳・API定義・教材・一覧。 */
    text: Record<string, string>;
    /** 公開URLをキーとする画像のdata URL。 */
    images: Record<string, string>;
}

/** Colabの生成処理が設定する。通常版は公開ファイルを使う。 */
export const embeddedAssets: EmbeddedAssets | undefined = undefined;
