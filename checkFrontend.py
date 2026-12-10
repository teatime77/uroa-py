import sys
from pathlib import Path

sys.path.insert(0, str(Path("python").resolve()))

from uroaCompiler.lex import lexicalAnalysis
from uroaCompiler.parser import Parser
from uroaCompiler.semantic import (
    PythonAnalysisOptions,
    loadDeviceApi,
    resolvePython,
)

api = loadDeviceApi("web/public/diagram/device/device-api.json")

for sourcePath in sorted(Path("python/uroaCompiler").glob("*.py")):
    print(f"\n--- {sourcePath} ---")
    source = sourcePath.read_text(encoding="utf-8")

    try:
        tokens = lexicalAnalysis(source)
    except SyntaxError as error:
        print("字句解析で停止:", error)
        continue

    print("字句解析OK:", len(tokens), "トークン")

    try:
        module = Parser(tokens).parseSource()
        module.source = source
    except SyntaxError as error:
        print("構文解析で停止:", error)
        continue

    print("構文解析OK")

    analysis = resolvePython(
        module,
        api,
        PythonAnalysisOptions(
            target="cpu",
            modulePath=sourcePath.resolve(),
            searchPaths=(Path("python").resolve(),),
        ),
    )

    for diagnostic in analysis.diagnostics:
        print(
            diagnostic.sourcePath,
            f"charPos={diagnostic.charPos}",
            diagnostic.message,
        )

    print("診断数:", len(analysis.diagnostics))
    print("解決した参照数:", len(analysis.references))
    print("型を記録した式数:", len(analysis.types))

    for name, variable in analysis.globals.items():
        inferredType = variable.type
        print(
            "変数:", name,
            "型:", inferredType.kind if inferredType else "未定",
            "classId:", getattr(inferredType, "classId", None),
        )