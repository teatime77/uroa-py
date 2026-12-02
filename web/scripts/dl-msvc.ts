/**
 * @file dl-msvc.ts
 * @brief 通常のPowerShellから使うMSVCの環境を、インストール済みのVisual Studioから取得する。
 */
import { execFile } from "node:child_process";
import { access } from "node:fs/promises";
import { join } from "node:path";
import { promisify } from "node:util";

/**
 * @brief シェルを介さず実行し、出力を呼出し元だけへ返す。環境変数の本文は表示しない。
 */
const execute = promisify(execFile);

/**
 * @brief 既存の開発環境を引き継ぐか、登録されたMSVCのx64開発環境を子PowerShellで取得する。
 * @details 親PowerShell・ユーザーのPATH・実行ポリシーは変更しない。vswhereでC++ツールを持つ
 * Visual StudioまたはBuild Toolsを探し、MicrosoftのDevShellモジュールを読み込む。
 * 初期化済みのDeveloper PowerShellでは現在の環境をそのまま使う。コンパイラーは起動しない。
 * @return C++コンパイラーの子プロセスへだけ渡す環境変数。未導入・初期化失敗は手順付きの例外。
 */
export async function getMsvcEnvironment(): Promise<NodeJS.ProcessEnv> {
    if (process.platform !== "win32" || (process.env.VSCMD_VER && process.env.INCLUDE && process.env.LIB)) {
        return process.env;
    }
    const installationHelp = "MSVCのC++開発環境が見つかりません。Visual Studio Installerで"
        + "「C++によるデスクトップ開発」（MSVC x64/x86とWindows SDK）を追加してください。"
        + "導入済みの場合はDeveloper PowerShell for VSから実行するか、Windows版g++を--cxxで指定してください。";
    const programFiles = process.env["ProgramFiles(x86)"] ?? process.env.ProgramFiles;
    if (!programFiles) {
        throw new Error(installationHelp);
    }
    const vswhere = join(programFiles, "Microsoft Visual Studio/Installer/vswhere.exe");
    try {
        await access(vswhere);
    }
    catch (error) {
        if (["ENOENT", "ENOTDIR"].includes((error as NodeJS.ErrnoException).code ?? "")) {
            throw new Error(installationHelp);
        }
        throw error;
    }
    const { stdout } = await execute(vswhere, ["-latest", "-products", "*", "-requires",
        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-format", "json", "-utf8"], {
        encoding: "utf8", windowsHide: true
    });
    const installations = JSON.parse(stdout) as { instanceId: string; installationPath: string }[];
    if (installations.length === 0) {
        throw new Error(installationHelp);
    }
    const installation = installations[0];
    const modulePath = join(installation.installationPath, "Common7/Tools/Microsoft.VisualStudio.DevShell.dll");
    // PowerShellの単一引用符リテラルへ変換してから、全体をUTF-16LEのEncodedCommandで渡す。
    const quotedModule = "'" + modulePath.replaceAll("'", "''") + "'";
    const quotedId = "'" + installation.instanceId.replaceAll("'", "''") + "'";
    const script = `$ErrorActionPreference = 'Stop'\n`
        + `[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)\n`
        + `Import-Module ${quotedModule}\n`
        + `Enter-VsDevShell ${quotedId} -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64 -no_logo' 6>$null | Out-Null\n`
        + `[Console]::Write(([Environment]::GetEnvironmentVariables('Process') | ConvertTo-Json -Compress))\n`;
    console.error(`[環境] MSVC ${installation.installationPath}`);
    try {
        const powershell = join(process.env.SystemRoot ?? "C:\\Windows", "System32/WindowsPowerShell/v1.0/powershell.exe");
        const result = await execute(powershell, ["-NoLogo", "-NoProfile", "-NonInteractive", "-EncodedCommand",
            Buffer.from(script, "utf16le").toString("base64")], {
            encoding: "utf8", windowsHide: true, maxBuffer: 4 * 1024 * 1024
        });
        // 完全な環境を返し、PathとPATHなど大文字小文字だけが異なるキーをマージで重複させない。
        return JSON.parse(result.stdout) as NodeJS.ProcessEnv;
    }
    catch {
        // 子プロセスの出力に環境変数が含まれるため、例外や標準出力をそのまま表示しない。
        throw new Error("MSVCの開発環境を初期化できませんでした。Developer PowerShell for VSから実行してください。");
    }
}
