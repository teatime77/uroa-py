/** Colab出力のPythonコールバックを介し、共有C++ VMの開始・状態取得・停止を接続する。 */
import { generateBytecode } from "./bytecode";
import type { PythonAnalysis } from "./semantic";

/** runner.pyが返す1回の状態取得。出力は取得時に消費し、再送しない。 */
interface ColabPoll {
    /** 前回取得後の標準出力。 */
    stdout: string;
    /** プロセス終了と標準出力の回収が終わったか。 */
    done: boolean;
    /** 終了時だけ存在する、C++ホストまたはPython所有者の結果。 */
    result?: {
        /** Halted・Error・Stoppedのいずれか。 */
        state: string;
        /** VMエラー番号。プロセス異常終了は-1。 */
        error: number;
        /** VMが記録した命令位置。 */
        pc: number;
        /** VMが実行した命令数。 */
        instructions: number;
        /** スロット番号順のコピー。オブジェクトのポインターは含めない。 */
        globals?: unknown[];
        /** 入力失敗・時間制限・停止の説明。 */
        reason?: string;
    };
}

/** Colabの現在の出力にだけ存在する呼出し入口。模擬の応答や外部HTTPへフォールバックしない。 */
interface ColabAPI {
    colab?: { kernel?: {
        invokeFunction(name: string, args: unknown[], kwargs: Record<string, unknown>): Promise<{
            data: Record<string, unknown>;
        }>;
    } };
}

/** 確認用HTMLと同じ、Colabが出力へ公開するグローバルAPIを使う。 */
declare const google: ColabAPI | undefined;

/** runner.pyの登録関数を呼び、JSON結果またはColabが返した失敗を受け取る。 */
async function call<T>(operation: string, ...args: unknown[]): Promise<T> {
    const kernel = typeof google === "undefined" ? undefined : google?.colab?.kernel;
    if (!kernel?.invokeFunction) {
        throw new Error("Colabノートブックの準備セルを実行してください。");
    }
    const response = await kernel.invokeFunction(`uroa_py.${operation}`, args, {});
    const result = response.data["application/json"];
    if (result === undefined) {
        throw new Error("ColabからJSON応答を受け取れませんでした。準備セルを再実行してください。");
    }
    return result as T;
}

/** 1回のStartが1個のプロセスを所有する。runner.pyの契約とともに変更する。 */
export class ColabPythonRuntime {
    /** 古い出力セルのStopが新しい実行を停止しないための要求ID。 */
    private readonly id = crypto.randomUUID();
    /** 開始待ち中の取消も、開始応答後に停止へ反映する。 */
    private stopped = false;
    /** プロセス開始を受け付けたか。停止と再実行の所有権に使う。 */
    private started = false;

    /**
     * 同じ解析からversion 7を生成し、UTF-8出力と終了前にコピーした大域値を受け取る。
     * 初期ホストはprint・共有VMの演算とNumPyに対応する。Remote・CALL_KERNEL・デバッグは使わない。
     * 開始後は200ms間隔で状態を取得する。runner.pyが30秒の実時間・出力量上限も所有する。
     */
    async run(analysis: PythonAnalysis, signal: AbortSignal, status: (text: string) => void,
        output: (text: string) => void): Promise<Record<string, unknown>> {
        if (analysis.kernelAnalysis.kernels.size !== 0 || analysis.kernelLaunches.size !== 0) {
            throw new Error("Colab版の数値カーネル実行は未対応です。通常のPython演算を使用してください。");
        }
        const print = analysis.api.functions.find(fn => fn.name === "print");
        if (!print) {
            throw new Error("printのAPI定義がありません。");
        }
        const cancel = () => this.stop();
        signal.addEventListener("abort", cancel, { once: true });
        try {
            signal.throwIfAborted();
            status("ColabのC++ Python VMを開始しています…");
            const bytes = generateBytecode(analysis);
            const binary = Array.from(bytes, value => String.fromCharCode(value)).join("");
            await call("start", this.id, btoa(binary), print.nativeId, analysis.api.abiHash);
            this.started = true;
            if (this.stopped || signal.aborted) {
                await call("stop", this.id);
            }
            status("ColabのC++ Python VMを実行しています…");
            while (true) {
                const poll = await call<ColabPoll>("poll", this.id);
                output(poll.stdout);
                if (poll.done) {
                    const result = poll.result!;
                    if (this.stopped || signal.aborted || result.state === "Stopped") {
                        throw new DOMException(result.reason ?? "ColabのVMを停止しました。", "AbortError");
                    }
                    if (result.state !== "Halted" || result.error !== 0) {
                        throw new Error(`Colab VMエラー: ${result.error}、PC=${result.pc}${result.reason ? `: ${result.reason}` : ""}`);
                    }
                    status(`Colabで実行完了：VM命令数=${result.instructions}`);
                    return Object.fromEntries([...analysis.globals.values()].map(variable =>
                        [variable.name, result.globals?.[variable.slot]]));
                }
                await new Promise(resolve => setTimeout(resolve, 200));
            }
        }
        finally {
            signal.removeEventListener("abort", cancel);
            if (this.started) {
                await call("stop", this.id).catch(() => undefined);
            }
        }
    }

    /** Python側で対象IDのプロセスだけを終了する。開始待ちならrun()が開始応答後に停止する。 */
    stop(): void {
        this.stopped = true;
        if (this.started) {
            void call("stop", this.id).catch(() => undefined);
        }
    }
}
