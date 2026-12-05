"""共有VMを直接参照し、Linux用の小さな実行ファイルをビルドする。実行・公開・書込みはしない。"""
import argparse
from pathlib import Path
import subprocess


def build(project, output, compiler="g++"):
    """C++17でColabホストと共通VMをビルドし、結果の実行ファイルのパスを返す。"""
    project = Path(project).resolve()
    output = Path(output).resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    runtime = project / "runtime"
    sources = [runtime / "vm/src" / name for name in (
        "bytecode_vm.cpp", "bytecode_format.cpp", "bytecode_validation.cpp", "bytecode_heap.cpp", "numpy_native.cpp", "formal_values.cpp"
    )]
    subprocess.run([
        compiler, "-std=c++17", "-O2", "-Wall", "-Wextra",
        "-I" + str(runtime / "vm/include"), "-I" + str(runtime / "protocol/include"),
        str(project / "platforms/colab/src/main.cpp"), *map(str, sources),
        str(runtime / "protocol/src/uroa_wire.generated.cpp"), "-o", str(output)
    ], check=True)
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compiler", default="g++")
    args = parser.parse_args()
    build(args.project, args.output, args.compiler)
