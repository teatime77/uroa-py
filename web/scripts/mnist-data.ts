/**
 * @file mnist-data.ts
 * @brief MNISTのIDXファイルを読み、配布済みの学習用・テスト用の分割を保持する。
 */
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { join } from "node:path";
import { gunzipSync } from "node:zlib";

/**
 * @brief 画像をuint8のまま保持するMNISTの片方の分割。
 */
export interface MnistSplit {
    /**
     * @brief 画像とラベルの件数。
     */
    readonly count: number;
    /**
     * @brief 画像番号・行・列の順の画素列。1画像は28×28画素。
     */
    readonly images: Uint8Array;
    /**
     * @brief 画像ごとの0～9の正解ラベル。
     */
    readonly labels: Uint8Array;
}

/**
 * @brief 互いに混ぜずに扱う学習用とテスト用のデータ。
 */
export interface MnistDataset {
    /**
     * @brief trainファイルから取得した学習用データ。公式配布は60,000件。
     */
    readonly training: MnistSplit;
    /**
     * @brief t10kファイルから取得したテスト用データ。公式配布は10,000件。
     */
    readonly test: MnistSplit;
}

/**
 * @brief ファイルが存在する場合だけ読み、他の読込みエラーは呼出し元へ返す。
 * @param path ファイルのパス。
 * @return 読み込んだ内容。存在しない場合だけundefined。
 */
async function readIfPresent(path: string): Promise<Buffer | undefined> {
    try {
        return await readFile(path);
    }
    catch (error) {
        if ((error as NodeJS.ErrnoException).code === "ENOENT") {
            return undefined;
        }
        throw error;
    }
}

/**
 * @brief IDXを読み、未展開ならgzipを展開し、必要な場合だけ公開ミラーから取得する。
 * @details 配布元はhttps://github.com/cvdfoundation/mnistを参照する。
 * 展開済みファイル・ローカルgzip・ダウンロードの順で使い、自動再試行は行わない。
 * @param directory データの保存先。
 * @param name gzip拡張子を含まない配布ファイル名。
 * @param download ファイルがない場合のダウンロードを許すか。
 * @param maximumLength IDXの最大バイト数。gzipの展開量もこの上限で制限する。
 * @return 展開済みのIDX全体。
 */
async function readIdx(directory: string, name: string, download: boolean, maximumLength: number): Promise<Buffer> {
    const path = join(directory, name);
    const existing = await readIfPresent(path);
    if (existing) {
        if (existing.length > maximumLength) {
            throw new Error(`MNISTファイルが大きすぎます: ${path}`);
        }
        return existing;
    }
    let compressed = await readIfPresent(path + ".gz");
    if (!compressed) {
        if (!download) {
            throw new Error(`MNISTファイルがありません: ${path} または ${path}.gz`);
        }
        console.error(`[取得] MNIST ${name}.gz`);
        const response = await fetch(`https://storage.googleapis.com/cvdf-datasets/mnist/${name}.gz`, {
            signal: AbortSignal.timeout(60_000)
        });
        if (!response.ok) {
            throw new Error(`MNISTの取得に失敗しました: ${response.status} ${name}`);
        }
        compressed = Buffer.from(await response.arrayBuffer());
    }
    const data = gunzipSync(compressed, { maxOutputLength: maximumLength });
    await mkdir(directory, { recursive: true });
    await writeFile(path, data);
    return data;
}

/**
 * @brief 画像・ラベルのIDXヘッダーと長さを検査し、ヘッダーを除いた列を借用する。
 * @param images 画像IDX全体。
 * @param labels ラベルIDX全体。
 * @param maximumCount 配布分割の最大件数。
 * @return 同じ件数の画像とラベル。画素はまだfloat32へ変換しない。
 */
function parseSplit(images: Buffer, labels: Buffer, maximumCount: number): MnistSplit {
    if (images.length < 16 || labels.length < 8 || images.readUInt32BE(0) !== 2051
        || labels.readUInt32BE(0) !== 2049) {
        throw new Error("MNISTのIDXマジック番号またはヘッダーが不正です。");
    }
    const count = images.readUInt32BE(4);
    if (count === 0 || count > maximumCount || labels.readUInt32BE(4) !== count
        || images.readUInt32BE(8) !== 28 || images.readUInt32BE(12) !== 28
        || images.length !== 16 + count * 784 || labels.length !== 8 + count) {
        throw new Error("MNISTの画像形状・件数・ファイル長が一致しません。");
    }
    const values = labels.subarray(8);
    if (values.some(value => value > 9)) {
        throw new Error("MNISTのラベルは0～9で指定してください。");
    }
    return { count, images: images.subarray(16), labels: values };
}

/**
 * @brief MNISTを読み、公式のtrain/t10kの境界で学習用とテスト用に分ける。
 * @details テスト用を学習側へ混ぜない。画素の0～1への正規化とone-hot教師値は
 * platforms/pc/src/mnist.cppでバッチを作るときに行い、全画像のfloat32コピーは持たない。
 * @param directory IDXまたはgzipファイルを置くディレクトリー。
 * @param download 不足ファイルを公開ミラーから取得するか。既定はtrue。
 * @return 明示的に分離した学習用・テスト用データ。
 */
export async function readMnistDataset(directory: string, download = true): Promise<MnistDataset> {
    const images = await readIdx(directory, "train-images-idx3-ubyte", download, 16 + 60_000 * 784);
    const labels = await readIdx(directory, "train-labels-idx1-ubyte", download, 8 + 60_000);
    const testImages = await readIdx(directory, "t10k-images-idx3-ubyte", download, 16 + 10_000 * 784);
    const testLabels = await readIdx(directory, "t10k-labels-idx1-ubyte", download, 8 + 10_000);
    return { training: parseSplit(images, labels, 60_000), test: parseSplit(testImages, testLabels, 10_000) };
}
