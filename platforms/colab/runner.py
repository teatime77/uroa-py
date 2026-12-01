"""Colabコールバックから1個の共有C++ VMプロセスを所有し、開始・出力取得・停止を扱う。"""
import atexit
import base64
from pathlib import Path
import json
import queue
import re
import subprocess
import tempfile
import threading


class ColabRuntime:
    """1ノートブックに1個。コールバックは終了まで待たず、短い操作だけを行う。

    colab-runtime.tsからstart(id, base64, print_id, abi_hash)、poll(id)、stop(id)を呼ぶ。
    idはフロントのStartごとに生成し、古いセルの停止を新しい実行へ適用しない。
    stdoutはpollで消費し、正常終了後の値はC++側がstop前にresult.jsonへコピーする。
    30秒またはUTF-8出力256KiBで終了する。セルの再表示時はcloseして旧プロセスを回収する。
    """

    def __init__(self, executable):
        """ビルド済み実行ファイルだけを受け取り、まだプロセスは開始しない。"""
        self.executable = str(Path(executable).resolve())
        self.directory = None
        self.process = None
        self.run_id = None
        self.reader = None
        self.timer = None
        self.reason = ""
        self.output = queue.Queue()
        self.lock = threading.RLock()
        atexit.register(self.close)

    def start(self, run_id, encoded, print_id, abi_hash):
        """外部入力を検査し、前回を回収してこの要求専用のファイルとプロセスを作る。"""
        if not isinstance(run_id, str) or not re.fullmatch(r"[a-zA-Z0-9-]{1,64}", run_id):
            raise ValueError("Invalid run id")
        if not isinstance(encoded, str) or len(encoded) > 175000:
            raise ValueError("Bytecode exceeds 128KiB")
        image = base64.b64decode(encoded, validate=True)
        if not 64 <= len(image) <= 128 * 1024:
            raise ValueError("Invalid bytecode size")
        if type(print_id) is not int or not 1 <= print_id <= 65535:
            raise ValueError("Invalid print native id")
        if not isinstance(abi_hash, str) or not re.fullmatch(r"[0-9a-f]{64}", abi_hash):
            raise ValueError("Invalid ABI hash")
        with self.lock:
            if self.process is not None and self.process.poll() is None:
                raise RuntimeError("ColabのVMは実行中です。停止してから開始してください。")
            self.close()
            self.directory = tempfile.TemporaryDirectory(prefix="uroa-py-")
            directory = Path(self.directory.name)
            (directory / "image.bin").write_bytes(image)
            self.run_id = run_id
            self.reason = ""
            self.output = queue.Queue()
            self.process = subprocess.Popen([
                self.executable, str(directory / "image.bin"), str(directory / "result.json"), str(print_id), abi_hash
            ], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
            self.reader = threading.Thread(target=self._read, args=(self.process, self.output), daemon=True)
            self.reader.start()
            self.timer = threading.Timer(30, self.stop, args=(run_id, "実行時間が30秒を超えました。"))
            self.timer.daemon = True
            self.timer.start()
        return {"started": True}

    def _read(self, process, output):
        """printの行を短い断片で回収する。出力超過時は生成元のプロセスを止める。"""
        output_bytes = 0
        with process.stdout:
            for text in iter(lambda: process.stdout.readline(4096), ""):
                output_bytes += len(text.encode("utf-8"))
                if output_bytes > 256 * 1024:
                    # closeがjoinしている間もこのスレッドで終了できるよう、所有するプロセスを直接止める。
                    self.reason = "出力が256KiBを超えました。"
                    try:
                        process.terminate()
                    except ProcessLookupError:
                        pass
                    break
                output.put(text)

    def poll(self, run_id):
        """取得済みの出力を返し、終了時は結果ファイルを読む。別の実行IDは拒否する。"""
        with self.lock:
            if run_id != self.run_id or self.process is None:
                raise RuntimeError("Colabの実行は終了または置換されています。")
            done = self.process.poll() is not None and not self.reader.is_alive()
            chunks = []
            while True:
                try:
                    chunks.append(self.output.get_nowait())
                except queue.Empty:
                    break
            response = {"stdout": "".join(chunks), "done": done}
            if done:
                self.timer.cancel()
                result_path = Path(self.directory.name) / "result.json"
                if self.reason:
                    result = {"state": "Stopped", "error": 0, "pc": 0, "instructions": 0, "reason": self.reason}
                elif result_path.exists():
                    result = json.loads(result_path.read_text(encoding="utf-8"))
                else:
                    result = {"state": "Error", "error": -1, "pc": 0, "instructions": 0,
                              "reason": f"VMプロセスが結果を返さず終了しました: {self.process.returncode}"}
                response["result"] = result
            return response

    def stop(self, run_id, reason="停止しました。"):
        """要求IDに対応する実行だけを停止する。読込みスレッド自身からも呼べる。"""
        with self.lock:
            if run_id == self.run_id and self.process is not None and self.process.poll() is None:
                self.reason = reason
                self.process.terminate()
                try:
                    self.process.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.wait()
            return {"stopped": True}

    def close(self):
        """再表示・再ビルド・Python終了時に、旧プロセスと一時ファイルを回収する。"""
        self.stop(self.run_id)
        if self.timer is not None:
            self.timer.cancel()
        if self.reader is not None:
            self.reader.join(timeout=2)
        if self.directory is not None:
            self.directory.cleanup()
        self.directory = None
        self.process = None
        self.run_id = None
        self.reader = None
        self.timer = None
        self.output = queue.Queue()


def register(runtime):
    """Colabの実際のAPIへJSON応答のコールバックを登録する。通常Pythonでは呼ばない。"""
    from google.colab import output
    from IPython.display import JSON

    output.register_callback("uroa_py.start", lambda *args: JSON(runtime.start(*args)))
    output.register_callback("uroa_py.poll", lambda *args: JSON(runtime.poll(*args)))
    output.register_callback("uroa_py.stop", lambda *args: JSON(runtime.stop(*args)))
