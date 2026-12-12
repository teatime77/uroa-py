"""自作Pythonのimport先をソースと宣言から読み取る。

利用者の.pyと専用の.pyiだけを読み、CPythonのimportlibやsys.pathを使わない。
.pyiは解析用の宣言であり、ホストPythonや自作VMで実行しない。
絶対・相対importと別名を扱い、循環参照では先に登録した公開宣言を共有する。
ワイルドカードimportは対応しない。
"""
from __future__ import annotations

from pathlib import Path
from typing import TYPE_CHECKING

from .parser import parsePython
from .syntax import Module

if TYPE_CHECKING:
    from .semantic import DeviceApi, DeviceClass, PythonAnalysis, PythonAnalysisOptions, PythonBinding, PythonResolver


class PythonModule:
    """同じ解析で所有するモジュール・公開名・解析結果。"""
    name: str
    path: Path | None
    module: Module
    exports: dict[str, PythonBinding]
    analysis: PythonAnalysis
    ready: bool = False

    def __init__(self, name: str, path: Path | None, module: Module, exports: dict[str, PythonBinding], analysis: PythonAnalysis, ready: bool = False) -> None:
        """各フィールドの初期値を保持する。

        :param name: nameとして保持する値。
        :param path: pathとして保持する値。
        :param module: moduleとして保持する値。
        :param exports: exportsとして保持する値。
        :param analysis: analysisとして保持する値。
        :param ready: readyとして保持する値。
        """
        self.name = name
        self.path = path
        self.module = module
        self.exports = exports
        self.analysis = analysis
        self.ready = ready


class ModuleLoader:
    """一回の解析のimportグラフと共通クラスIDを所有する。"""

    def __init__(self, api: DeviceApi, options: PythonAnalysisOptions, sourcePath: Path | None) -> None:
        """探索ルートと解析済みモジュールの表を初期化する。

        :param api: この解析グラフで共有するAPI定義。
        :param options: 探索先と解析条件。
        :param sourcePath: 最初のソースファイル。省略時は現在の作業フォルダーを基準にする。
        """
        self.api = api
        self.options = options
        base = Path(sourcePath).resolve().parent if sourcePath is not None else Path.cwd()
        self.searchPaths = [base, *(Path(path).resolve() for path in options.searchPaths)]
        self.stubPaths = [*(Path(path).resolve() for path in options.stubPaths), Path(__file__).parent / 'stubs']
        self.modules: dict[str, PythonModule] = {}
        self.resolvers: list[PythonResolver] = []
        self.containerClasses: dict[tuple[object, ...], DeviceClass] = {}
        self.arrayClasses: dict[tuple[str, int], DeviceClass] = {}
        self.classById: dict[int, DeviceClass] = {owner.id: owner for owner in api.classes}  # クラスIDから定義を直接引く索引。
        self.nextId = max(self.classById, default=0) + 1
        self.arrayParents: dict[int, int] = {}  # import全体で共有する列・配列の統合先。
        self.builtins: PythonModule | None = None

    def nextClassId(self) -> int:
        """既存APIとimport先のクラスに重複しないIDを一つ予約して返す。

        :return: 次に使用するクラスID。
        """
        classId = self.nextId
        self.nextId += 1
        return classId

    def registerClass(self, owner: DeviceClass) -> None:
        """追加したクラスを定義一覧とID索引へ同時に登録する。

        :param owner: 重複しないIDを持つクラス定義。
        """
        self.api.classes.append(owner)
        self.classById[owner.id] = owner
        self.nextId = max(self.nextId, owner.id + 1)

    def register(self, resolver: PythonResolver) -> PythonModule:
        """importを読む前にモジュールの公開表を登録する。

        :param resolver: このモジュールの解析状態。
        :return: 登録したモジュール情報。
        """
        path = Path(resolver.module.sourcePath).resolve() if resolver.module.sourcePath is not None else None
        name = getattr(resolver, 'moduleName', path.stem if path is not None else '__main__')
        record = PythonModule(name, path, resolver.module, resolver.exports, resolver.result)
        self.modules[str(path) if path is not None else name] = record
        if name == 'builtins':
            self.builtins = record
        return record

    def load(self, name: str, importerPath: Path | None, level: int = 0) -> PythonModule:
        """絶対または相対モジュール名を.pyまたは.pyiへ解決して解析する。

        ソースと宣言を読み取るだけで、対象のコードは実行しない。

        :param name: ドットで区切ったモジュール名。
        :param importerPath: 診断に使うimport元のファイル。
        :param level: 相対importの深さ。絶対importでは0。
        :return: 公開名と解析結果を持つモジュール。
        :raises ValueError: モジュール名や相対importの深さが不正な場合。
        :raises FileNotFoundError: 対応するソース・宣言がない場合。
        """
        from .semantic import PythonAnalysisOptions, PythonResolver

        if level:
            if importerPath is None:
                raise ValueError('相対importにはソースファイルの位置が必要です')
            package = Path(importerPath).resolve().parent
            for index in range(level - 1):
                if not (package / '__init__.py').is_file() and not (package / '__init__.pyi').is_file():
                    raise ValueError('相対importがパッケージの範囲を越えています')
                package = package.parent
            parts = []
            current = package
            while (current / '__init__.py').is_file() or (current / '__init__.pyi').is_file():
                parts.insert(0, current.name)
                current = current.parent
            if not parts:
                raise ValueError('相対import元がパッケージ内にありません')
            name = '.'.join([*parts, *([name] if name else [])])
            if current not in self.searchPaths:
                self.searchPaths.append(current)
        if not name or any(not part.isidentifier() for part in name.split('.')):
            raise ValueError('不正なモジュール名です: ' + name)
        relative = Path(*name.split('.'))
        candidates = []
        for root in self.searchPaths:
            target = root / relative
            candidates.extend([target.with_suffix('.py'), target / '__init__.py', target.with_suffix('.pyi'), target / '__init__.pyi'])
        for root in self.stubPaths:
            target = root / relative
            candidates.extend([target.with_suffix('.pyi'), target / '__init__.pyi'])
        path = next((path.resolve() for path in candidates if path.is_file()), None)
        if path is None:
            raise FileNotFoundError('モジュールの.pyまたは専用.pyiがありません: ' + name)
        cached = self.modules.get(str(path))
        if cached is not None:
            return cached
        module = parsePython(path.read_text(encoding='utf-8'))
        module.sourcePath = path
        module.isStub = path.suffix == '.pyi'
        options = PythonAnalysisOptions(target=self.options.target, externalKernels=self.options.externalKernels,
                                        remote=self.options.remote, modulePath=path,
                                        searchPaths=self.options.searchPaths, stubPaths=self.options.stubPaths,
                                        moduleLoader=self)
        resolver = PythonResolver(module, self.api, options)
        resolver.moduleName = name
        resolver.prepare()
        return self.modules[str(path)]

    def loadChild(self, parent: PythonModule, name: str) -> PythonModule:
        """パッケージ直下のサブモジュールを読み取る。

        :param parent: 公開名を照会したパッケージ。
        :param name: サブモジュール名。
        :return: 読み取った子モジュール。
        :raises ValueError: 通常モジュールの未定義属性を参照した場合。
        """
        if parent.path is None or parent.path.name not in {'__init__.py', '__init__.pyi'}:
            raise ValueError('モジュールに公開名がありません: ' + parent.name + '.' + name)
        child = self.load(parent.name + '.' + name, parent.path)
        from .semantic import _PythonBindingModule
        parent.exports[name] = _PythonBindingModule(kind='module', module=child)
        return child

    def topModule(self, name: str, leaf: PythonModule) -> PythonModule:
        """import a.bでaを束縛し、bへの属性参照を登録する。

        :param name: import文の完全なモジュール名。
        :param leaf: 最後の要素に対応するモジュール。
        :return: 別名なしのimportで束縛する最上位モジュール。
        """
        from .semantic import _PythonBindingModule

        parts = name.split('.')
        if len(parts) == 1:
            return leaf
        root = self.load(parts[0], leaf.path)
        current = root
        for index in range(1, len(parts)):
            child = leaf if index == len(parts) - 1 else self.load('.'.join(parts[:index + 1]), leaf.path)
            current.exports[parts[index]] = _PythonBindingModule(kind='module', module=child)
            current = child
        return root
