"""Windows GCCの引数長を抑える。SDKを変えず、プロジェクト内の短い参照へ置換する。"""
Import("env", "projenv")
import hashlib
import os
from pathlib import Path
import subprocess
import shutil

if os.name == "nt":
    sdk = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32")) / "tools/sdk" / env.BoardConfig().get("build.mcu")
    suffix = hashlib.sha1(str(sdk).encode()).hexdigest()[:8]
    short = Path(env.subst("$PROJECT_DIR")) / ".pio" / ("sdk-" + suffix)
    if not short.exists():
        short.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["cmd", "/c", "mklink", "/J", str(short), str(sdk)], check=True, stdout=subprocess.DEVNULL)
    include_flags = env["_CPPINCFLAGS"]

    def short_include_flags(target, source, env, for_signature):
        """依存ライブラリーが後から加えたSDK参照も、コンパイル直前に短縮する。"""
        flags = env.subst_list(include_flags, target=target, source=source)[0]
        return [str(flag).replace("\\", "/").replace(sdk.as_posix(), short.as_posix()) for flag in flags]

    for build_env in [env, projenv, *[builder.env for builder in env.GetLibBuilders()]]:
        build_env.Replace(_CPPINCFLAGS=short_include_flags)
        for command in ("CC", "CXX"):
            executable = shutil.which(build_env[command], path=build_env["ENV"]["PATH"])
            if executable:
                build_env.Replace(**{command: executable})
