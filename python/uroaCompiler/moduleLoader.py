"""自作Pythonのimport先をソースと宣言から読み取る。

利用者の.pyと専用の.pyiだけを読み、CPythonのimportlibやsys.pathを使わない。
.pyiは解析用の宣言であり、ホストPythonや自作VMで実行しない。
絶対import・from-import・別名・通常のパッケージを扱う。
相対import・循環import・ワイルドカードimportは明示的に診断する。
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
from typing import TYPE_CHECKING

from .parser import parsePython
from .syntax import Module

if TYPE_CHECKING:
    from .semantic import DeviceApi, DeviceClass, PythonAnalysis, PythonAnalysisOptions, PythonBinding, PythonResolver


@dataclass(eq=False)
class PythonModule:
    """同じ解析で所有するモジュール・公開名・解析結果。"""
    name: str
    path: Path | None
    module: Module
    exports: dict[str, PythonBinding]
    analysis: PythonAnalysis
    ready: bool = False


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

    def nextClassId(self) -> int:
        """既存APIとimport先のクラスに重複しないIDを返す。

        :return: 次に使用するクラスID。
        """
        return max((owner.id for owner in self.api.classes), default=0) + 1

    def register(self, resolver: PythonResolver) -> PythonModule:
        """importを読む前にモジュールの公開表を登録する。

        :param resolver: このモジュールの解析状態。
        :return: 登録したモジュール情報。
        """
        path = Path(resolver.module.sourcePath).resolve() if resolver.module.sourcePath is not None else None
        name = getattr(resolver, 'moduleName', path.stem if path is not None else '__main__')
        record = PythonModule(name, path, resolver.module, resolver.exports, resolver.result)
        self.modules[str(path) if path is not None else name] = record
        return record

    def load(self, name: str, importerPath: Path | None, level: int = 0) -> PythonModule:
        """絶対モジュール名を.pyまたは.pyiへ解決して解析する。

        ソースと宣言を読み取るだけで、対象のコードは実行しない。

        :param name: ドットで区切ったモジュール名。
        :param importerPath: 診断に使うimport元のファイル。
        :param level: 相対importの深さ。現在は0だけを受理する。
        :return: 公開名と解析結果を持つモジュール。
        :raises ValueError: 名前・相対import・循環importが未対応の場合。
        :raises FileNotFoundError: 対応するソース・宣言がない場合。
        """
        from .semantic import PythonResolver

        if level:
            raise ValueError('相対importは現在未対応です。絶対モジュール名を指定してください')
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
            if not cached.ready:
                raise ValueError('循環importは現在未対応です: ' + name)
            return cached
        module = parsePython(path.read_text(encoding='utf-8'))
        module.sourcePath = path
        module.isStub = path.suffix == '.pyi'
        options = replace(self.options, modulePath=path, moduleLoader=self)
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
