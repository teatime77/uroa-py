/**
 * @file dl-wsl.ts
 * @brief Windows側で生成したPC用ファイルのパスを、既定のWSLから参照するパスへ変換する。
 */
import { execFile } from "node:child_process";
import { resolve } from "node:path";
import { promisify } from "node:util";

/**
 * @brief シェルを介さずWSL内のコマンドを実行し、変換結果だけを回収する。
 */
const execute = promisify(execFile);

/**
 * @brief Windowsの絶対パスを、既定のWSLディストリビューションのwslpathで変換する。
 * @details ドライブのマウント先を決め打ちせず、引数を分離して空白を含むパスにも対応する。
 * WSLの導入・既定ディストリビューション・マウント設定は変更しない。
 * @param path Windows側の生成先・データ保存先・リポジトリーのパス。
 * @return WSL側で同じファイルを参照する絶対パス。起動失敗は手順付きの例外。
 */
export async function toWslPath(path: string): Promise<string> {
    try {
        const { stdout } = await execute("wsl.exe", ["--exec", "wslpath", "-a", "-u", resolve(path)], {
            encoding: "utf8", windowsHide: true
        });
        const result = stdout.trim();
        if (!result.startsWith("/")) {
            throw new Error("wslpath did not return an absolute Linux path");
        }
        return result;
    }
    catch {
        throw new Error("WSLのパス変換に失敗しました。PowerShellでwsl --list --verboseを確認し、"
            + "既定のLinuxディストリビューションを起動できる状態にしてください。");
    }
}
