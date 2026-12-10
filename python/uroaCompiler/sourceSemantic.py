"""コンパイラ自身を含むPythonソースの参照解決と型推論。

CPython ASTを静的に走査し、宣言・型別名・ジェネリック・分岐の型絞込みを扱う。
対象コードのimport・eval・実行はしない。外部機能は専用.pyiの宣言だけを読む。
unknownをAnyとして許可せず、収束後も残る未定型と未解決の参照は診断する。
"""
from __future__ import annotations

import ast
from dataclasses import dataclass, field, replace
from pathlib import Path
from typing import TYPE_CHECKING

from .staticTypes import StaticParameter, StaticSymbol, StaticType, hasUnknown, plainType, typeKey, unionType
from .syntax import Fn, Module, RefVar, Term

if TYPE_CHECKING:
    from .semantic import DeviceApi, PythonAnalysis, PythonAnalysisOptions


@dataclass(eq=False)
class SourceModule:
    """一つのソースファイルと、その宣言・import表。"""
    name: str
    path: Path
    syntax: Module
    symbols: dict[str, StaticSymbol] = field(default_factory=dict)
    declared: bool = False
    stub: bool = False

    @property
    def tree(self) -> ast.Module:
        """構文解析済みのCPython ASTを取得する。

        :return: 元モジュールのAST。
        :raises ValueError: 完全な構文木がない場合。
        """
        tree = self.syntax.pythonTree
        if tree is None:
            raise ValueError('完全なPython構文木が必要です')
        return tree


class SourceResolver:
    """一つのimportグラフの宣言と型を収束させる。"""

    def __init__(self, module: Module, api: DeviceApi, options: PythonAnalysisOptions) -> None:
        """API・ソース・専用宣言の探索先を保持する。

        :param module: CPython ASTを保持する構文木。
        :param api: 検証済みの既存device API。
        :param options: 実行先・モジュールパス・探索先。
        """
        self.api = api
        self.options = options
        self.modules: dict[str, SourceModule] = {}
        self.classes: dict[str, StaticSymbol] = {}
        self.functions: list[StaticSymbol] = []
        self.references: dict[RefVar, StaticSymbol] = {}
        self.types: dict[Term, StaticType] = {}
        self.diagnostics: list[tuple[SourceModule, ast.AST, str]] = []
        self.reported: set[tuple[str, int, int, str]] = set()
        self.checking = False
        self.currentFunction: StaticSymbol | None = None
        self.nextId = max((owner.id for owner in api.classes), default=0) + 1
        self.aliasStack: set[StaticSymbol] = set()
        self.symbolByNode: dict[ast.AST, StaticSymbol] = {}
        self.builtins: dict[str, StaticSymbol] = {}
        for name in ('object', 'int', 'float', 'bool', 'str', 'bytes', 'list', 'tuple', 'dict', 'set',
                     'type', 'BaseException', 'Exception', 'ValueError', 'TypeError', 'SyntaxError',
                     'OSError', 'FileNotFoundError', 'IndentationError', 'NotImplementedError', 'RuntimeError'):
            symbol = StaticSymbol(name, 'class', StaticType('unknown'), qualifiedName='builtins.' + name,
                                  classId=self.nextId)
            self.nextId += 1
            instance = StaticType(name if name in {'int', 'float', 'bool', 'str', 'bytes', 'object'} else 'object',
                                  name, symbol=symbol)
            symbol.type = StaticType('type', name, (instance,), symbol)
            self.builtins[name] = symbol
            self.classes[symbol.qualifiedName] = symbol
        for name, type in [('True', StaticType('bool')), ('False', StaticType('bool')),
                           ('None', StaticType('none')), ('Ellipsis', StaticType('ellipsis')),
                           ('__file__', StaticType('str')), ('__name__', StaticType('str'))]:
            self.builtins[name] = StaticSymbol(name, 'variable', type, declared=True)
        path = Path(options.modulePath or module.sourcePath or '__main__.py').resolve()
        self.searchPaths = [*(Path(item).resolve() for item in options.searchPaths), path.parent]
        self.stubPaths = [*(Path(item).resolve() for item in options.stubPaths), Path(__file__).parent / 'stubs']
        self.root = SourceModule(self.moduleName(path), path, module)
        self.currentModule = self.root
        self.modules[str(path)] = self.root
        builtinModule = self.loadModule('builtins', None)
        self.builtins.update(builtinModule.members)
        self.declareModule(self.root)

    def moduleName(self, path: Path) -> str:
        """__init__.pyをたどって正規のモジュール名を求める。

        :param path: 対象ソースのパス。
        :return: パッケージ名を含むモジュール名。
        """
        parts = [] if path.stem == '__init__' else [path.stem]
        parent = path.parent
        while (parent / '__init__.py').is_file() or (parent / '__init__.pyi').is_file():
            parts.insert(0, parent.name)
            parent = parent.parent
        return '.'.join(parts) or '__main__'

    def fail(self, node: ast.AST, message: str, module: SourceModule | None = None) -> None:
        """診断の重複を除いて、元ファイルと位置を記録する。

        :param node: 問題の元ノード。
        :param message: 診断メッセージ。
        :param module: 診断元。省略時は現在のモジュール。
        """
        if not self.checking:
            return
        source = module or self.currentModule or self.root
        key = (str(source.path), getattr(node, 'lineno', 1), getattr(node, 'col_offset', 0), message)
        if key not in self.reported:
            self.reported.add(key)
            self.diagnostics.append((source, node, message))

    def loadModule(self, name: str, importer: SourceModule | None, level: int = 0) -> StaticSymbol:
        """相対指定を含むimportをソースまたは専用宣言へ解決する。

        循環importでは登録済みの宣言表を返し、型は全モジュールを読み終えてから推論する。

        :param name: importするモジュール名。
        :param importer: import元。組込み宣言の読込みではNone。
        :param level: 相対importのドット数。
        :return: モジュールの公開表を参照する束縛。
        :raises FileNotFoundError: ソースまたは.pyiが見つからない場合。
        """
        if name == '__future__' and level == 0:
            return StaticSymbol(name, 'module', StaticType('module', name), members={})
        candidates = []
        if level:
            if importer is None:
                raise FileNotFoundError('相対importには元ファイルが必要です')
            base = importer.path.parent
            for index in range(level - 1):
                base = base.parent
            target = base.joinpath(*name.split('.')) if name else base
            candidates.extend([target.with_suffix('.py'), target / '__init__.py', target.with_suffix('.pyi'), target / '__init__.pyi'])
        else:
            roots = [*self.stubPaths, *self.searchPaths]
            for root in roots:
                target = root.joinpath(*name.split('.'))
                candidates.extend([target.with_suffix('.pyi'), target / '__init__.pyi', target.with_suffix('.py'), target / '__init__.py'])
            for record in self.modules.values():
                if record.name == name:
                    result = StaticSymbol(name, 'module', StaticType('module', name), members=record.symbols, module=record)
                    result.type.symbol = result
                    return result
        path = next((path.resolve() for path in candidates if path.is_file()), None)
        if path is None:
            raise FileNotFoundError('モジュールのソースまたは専用.pyiがありません: ' + name)
        record = self.modules.get(str(path))
        if record is None:
            from .sourceParser import PythonSourceParser
            syntax = PythonSourceParser(path.read_text(encoding='utf-8'), 'standard').parseSource()
            syntax.sourcePath = path
            record = SourceModule(self.moduleName(path), path, syntax, stub=path.suffix == '.pyi')
            self.modules[str(path)] = record
            self.declareModule(record)
        symbol = StaticSymbol(record.name, 'module', StaticType('module', record.name), members=record.symbols, module=record)
        symbol.type.symbol = symbol
        return symbol

    def declareModule(self, module: SourceModule) -> None:
        """import前に全宣言を登録し、循環する型注釈を解決可能にする。

        :param module: 宣言を登録するモジュール。
        """
        if module.declared:
            return
        module.declared = True
        self.declareBlock(module.tree.body, module.symbols, module, None)
        moduleImports = set(self.moduleImports(module))
        for node in ast.walk(module.tree):
            if isinstance(node, (ast.Import, ast.ImportFrom)):
                scope = module.symbols if node in moduleImports else {}
                self.importStatement(node, scope, module, report=False)

    def moduleImports(self, module: SourceModule) -> list[ast.Import | ast.ImportFrom]:
        """関数・クラスの局所importを除き、モジュールのimportを収集する。

        :param module: import文を探すモジュール。
        :return: TYPE_CHECKING内を含むモジュール直下のimport文。
        """
        result: list[ast.Import | ast.ImportFrom] = []
        pending: list[ast.AST] = list(module.tree.body)
        while pending:
            node = pending.pop()
            if isinstance(node, (ast.Import, ast.ImportFrom)):
                result.append(node)
            elif not isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
                pending.extend(ast.iter_child_nodes(node))
        return list(reversed(result))

    def declareBlock(self, body: list[ast.stmt], scope: dict[str, StaticSymbol], module: SourceModule,
                     owner: StaticSymbol | None) -> None:
        """クラス・関数・変数・型別名の宣言を先に収集する。

        :param body: 宣言を探す文列。
        :param scope: 宣言先の名前空間。
        :param module: 所属するモジュール。
        :param owner: クラスの所有者。モジュール直下ではNone。
        """
        for node in body:
            if isinstance(node, ast.ClassDef):
                existing = self.symbolByNode.get(node)
                if existing is not None:
                    scope[node.name] = existing
                    continue
                enclosing = owner or (self.currentFunction if self.currentFunction is not None and self.currentFunction.module is module else None)
                qualified = (enclosing.qualifiedName if enclosing is not None else module.name) + '.' + node.name
                symbol = self.builtins.get(node.name) if module.name == 'builtins' else None
                if symbol is None:
                    symbol = StaticSymbol(node.name, 'class', StaticType('unknown'), qualifiedName=qualified,
                                          node=node, module=module, owner=owner, classId=self.nextId, stub=module.stub)
                    self.nextId += 1
                    instance = StaticType('object', node.name, symbol=symbol)
                    symbol.type = StaticType('type', node.name, (instance,), symbol)
                symbol.node = node
                symbol.module = module
                scope[node.name] = symbol
                self.classes[symbol.qualifiedName] = symbol
                self.symbolByNode[node] = symbol
                self.declareBlock(node.body, symbol.members, module, symbol)
            elif isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
                existing = self.symbolByNode.get(node)
                if existing is not None:
                    scope[node.name] = existing
                    continue
                enclosing = owner or (self.currentFunction if self.currentFunction is not None and self.currentFunction.module is module else None)
                qualified = (enclosing.qualifiedName if enclosing is not None else module.name) + '.' + node.name
                symbol = StaticSymbol(node.name, 'function', StaticType('unknown'), qualifiedName=qualified,
                                      node=node, module=module, owner=owner, stub=module.stub,
                                      parentFunction=self.currentFunction if self.currentFunction is not None and self.currentFunction.module is module else None)
                symbol.type = StaticType('function', node.name, symbol=symbol)
                decorators = [ast.unparse(item.func) if isinstance(item, ast.Call) else ast.unparse(item) for item in node.decorator_list]
                symbol.methodKind = 'static' if 'staticmethod' in decorators else 'class' if 'classmethod' in decorators else 'property' if 'property' in decorators else 'instance'
                previous = scope.get(node.name)
                if module.stub and previous is not None and previous.kind == 'function':
                    previous.overloads.append(symbol)
                else:
                    scope[node.name] = symbol
                self.functions.append(symbol)
                self.symbolByNode[node] = symbol
            elif isinstance(node, ast.AnnAssign) and isinstance(node.target, ast.Name):
                alias = ast.unparse(node.annotation).split('.')[-1] == 'TypeAlias'
                scope[node.target.id] = StaticSymbol(node.target.id, 'alias' if alias else 'variable', StaticType('unknown'),
                                                    node=node, module=module, owner=owner, declared=True,
                                                    aliasNode=node.value if alias else None)
            elif isinstance(node, ast.Assign):
                for target in node.targets:
                    for name in self.targetNames(target):
                        scope.setdefault(name, StaticSymbol(name, 'variable', StaticType('unknown'), node=node, module=module, owner=owner))
            elif isinstance(node, ast.If):
                self.declareBlock(node.body, scope, module, owner)
                self.declareBlock(node.orelse, scope, module, owner)

    def targetNames(self, node: ast.AST) -> list[str]:
        """代入先やアンパックの名前を列挙する。

        :param node: 代入先の構文。
        :return: 束縛する名前の一覧。
        """
        if isinstance(node, ast.Name):
            return [node.id]
        if isinstance(node, (ast.Tuple, ast.List)):
            return [name for item in node.elts for name in self.targetNames(item)]
        if isinstance(node, ast.Starred):
            return self.targetNames(node.value)
        return []

    def importStatement(self, node: ast.Import | ast.ImportFrom, scope: dict[str, StaticSymbol],
                        module: SourceModule, report: bool = True) -> None:
        """importした名前と別名を対象スコープへ登録する。

        :param node: 元のimport文。
        :param scope: 束縛する名前空間。
        :param module: import元のモジュール。
        :param report: 未解決の公開名を診断するかを示す。
        """
        if isinstance(node, ast.ImportFrom) and node.module == '__future__':
            return
        try:
            if isinstance(node, ast.Import):
                for alias in node.names:
                    imported = self.loadModule(alias.name, module)
                    if alias.asname:
                        scope[alias.asname] = imported
                    else:
                        parts = alias.name.split('.')
                        root = imported if len(parts) == 1 else self.loadModule(parts[0], module)
                        current = root
                        for index in range(1, len(parts)):
                            child = imported if index == len(parts) - 1 else self.loadModule('.'.join(parts[:index + 1]), module)
                            current.members[parts[index]] = child
                            current = child
                        scope[parts[0]] = root
            else:
                imported = self.loadModule(node.module or '', module, node.level)
                for alias in node.names:
                    if alias.name == '*':
                        scope.update({name: symbol for name, symbol in imported.members.items() if not name.startswith('_')})
                        continue
                    symbol = imported.members.get(alias.name)
                    if symbol is None and imported.module is not None and imported.module.path.stem == '__init__':
                        symbol = self.loadModule(imported.module.name + '.' + alias.name, module)
                        imported.members[alias.name] = symbol
                    if symbol is not None:
                        scope[alias.asname or alias.name] = symbol
                    elif report:
                        self.fail(node, 'import先に名前がありません: ' + (node.module or '') + '.' + alias.name, module)
        except (OSError, SyntaxError) as error:
            if report:
                self.fail(node, str(error), module)

    def lookup(self, name: str, scope: dict[str, StaticSymbol], node: ast.AST) -> StaticSymbol:
        """現在のスコープ・モジュール・組込みから名前を解決する。

        :param name: 参照する名前。
        :param scope: 局所の名前空間。
        :param node: 参照元の構文。
        :return: 解決した宣言。未定義の場合はerrorの宣言。
        """
        symbol = scope.get(name) or self.currentModule.symbols.get(name) or self.builtins.get(name)
        if symbol is None:
            self.fail(node, '未定義の名前です: ' + name)
            return StaticSymbol(name, 'error', StaticType('error'))
        if symbol.kind == 'alias' and symbol.aliasNode is not None:
            self.resolveAlias(symbol)
        if self.currentModule is self.root and isinstance(node, ast.Name):
            custom = self.root.syntax.pythonNodes.get(node)
            if isinstance(custom, RefVar):
                self.references[custom] = symbol
        return symbol

    def resolveAlias(self, symbol: StaticSymbol) -> None:
        """前方参照と循環を保持したまま型別名を解決する。

        :param symbol: 型別名の宣言。
        """
        if symbol in self.aliasStack or symbol.aliasNode is None:
            return
        self.aliasStack.add(symbol)
        previous = self.currentModule
        self.currentModule = symbol.module or self.root
        type = self.annotation(symbol.aliasNode, self.currentModule.symbols)
        self.mergeInto(symbol.type, type)
        self.currentModule = previous
        self.aliasStack.remove(symbol)

    def annotation(self, node: ast.AST | None, scope: dict[str, StaticSymbol]) -> StaticType:
        """Union・Literal・Callable・型変数・型引数を解決する。

        :param node: 元の型注釈。省略時はNone。
        :param scope: 注釈の名前を探すスコープ。
        :return: 解決した型。省略時は推論待ちの型。
        """
        if node is None:
            return StaticType('unknown')
        if isinstance(node, ast.Constant):
            if node.value is None:
                return StaticType('none')
            if node.value is Ellipsis:
                return StaticType('ellipsis')
            if isinstance(node.value, str):
                try:
                    return self.annotation(ast.parse(node.value, mode='eval').body, scope)
                except SyntaxError:
                    self.fail(node, '不正な前方参照です: ' + node.value)
                    return StaticType('error')
            return self.literalType(node.value)
        if isinstance(node, ast.BinOp) and isinstance(node.op, ast.BitOr):
            return unionType([self.annotation(node.left, scope), self.annotation(node.right, scope)])
        if isinstance(node, (ast.Tuple, ast.List)):
            return StaticType('parameters', arguments=tuple(self.annotation(item, scope) for item in node.elts))
        if isinstance(node, ast.Subscript):
            name = ast.unparse(node.value).split('.')[-1]
            nodes = node.slice.elts if isinstance(node.slice, ast.Tuple) else [node.slice]
            if name == 'Literal':
                return unionType([self.literalType(item.value) if isinstance(item, ast.Constant) else self.annotation(item, scope) for item in nodes])
            arguments = tuple(self.annotation(item, scope) for item in nodes)
            if name in {'Union', 'Optional'}:
                return unionType([*arguments, *([StaticType('none')] if name == 'Optional' else [])])
            if name in {'Annotated', 'ClassVar', 'Final'}:
                return arguments[0]
            if name == 'Callable':
                return StaticType('callable', arguments=arguments)
            names = {'List': 'list', 'Dict': 'dict', 'Set': 'set', 'Tuple': 'tuple', 'FrozenSet': 'frozenset',
                     'Sequence': 'Sequence', 'Mapping': 'Mapping', 'Iterator': 'Iterator', 'Iterable': 'Iterable',
                     'Generator': 'Iterator', 'AbstractSet': 'set'}
            if name in {'list', 'dict', 'set', 'tuple', 'frozenset', 'type', *names}:
                return StaticType('container' if name != 'type' else 'type', names.get(name, name), arguments)
            base = self.annotation(node.value, scope)
            return StaticType(base.kind, base.name, arguments, base.symbol)
        if isinstance(node, (ast.Name, ast.Attribute)):
            name = ast.unparse(node)
            short = name.split('.')[-1]
            if short in {'None', 'NoneType'}:
                return StaticType('none')
            if short in {'NoReturn', 'Never'}:
                return StaticType('never')
            if short == 'Any':
                return StaticType('object', 'object')
            if short in {'int', 'float', 'bool', 'str', 'bytes', 'object'}:
                return StaticType(short)
            if short in {'list', 'set', 'tuple', 'dict', 'Sequence', 'Mapping', 'Iterable', 'Iterator'}:
                arguments = (StaticType('unknown'), StaticType('unknown')) if short in {'dict', 'Mapping'} else (StaticType('unknown'),)
                return StaticType('container', short, arguments)
            symbol = self.lookup(node.id, scope, node) if isinstance(node, ast.Name) else self.attributeSymbol(node, scope)
            if symbol is None:
                self.fail(node, '型を解決できません: ' + name)
                return StaticType('error')
            if symbol.kind == 'class':
                return symbol.type.arguments[0]
            if symbol.kind in {'alias', 'typevar'}:
                return symbol.type
            if symbol.type.kind == 'type' and symbol.type.arguments:
                return symbol.type.arguments[0]
            return symbol.type
        self.fail(node, '未対応の型注釈です: ' + ast.unparse(node))
        return StaticType('error')

    def literalType(self, value: object) -> StaticType:
        """定数の値からリテラル型を作る。

        :param value: ソースの定数値。
        :return: リテラル型またはNone・Ellipsis型。
        """
        if value is None:
            return StaticType('none')
        if value is Ellipsis:
            return StaticType('ellipsis')
        name = 'bool' if isinstance(value, bool) else 'int' if isinstance(value, int) else 'float' if isinstance(value, float) else 'bytes' if isinstance(value, bytes) else 'str'
        return StaticType('literal', arguments=(StaticType(name),), value=value)

    def mergeInto(self, target: StaticType, value: StaticType) -> None:
        """未定の型セルに推論結果を反映する。

        :param target: 更新する型セル。
        :param value: 新たに分かった型。
        """
        if target is value or value.kind == 'unknown':
            return
        if target.kind in {'unknown', 'never'}:
            target.kind = value.kind
            target.name = value.name
            target.arguments = value.arguments
            target.symbol = value.symbol
            target.value = value.value
            target.inferred = value.inferred
        elif target.kind == value.kind == 'container' and target.name == value.name:
            for left, right in zip(target.arguments, value.arguments):
                self.mergeInto(left, right)

    def member(self, symbol: StaticSymbol, name: str, seen: set[StaticSymbol] | None = None) -> StaticSymbol | None:
        """継承元を含めてメンバーを検索する。

        :param symbol: 検索するクラスまたはモジュール。
        :param name: メンバー名。
        :param seen: 循環する継承を展開しないための既訪問集合。
        :return: 見つかった宣言。存在しない場合はNone。
        """
        seen = set() if seen is None else seen
        if symbol in seen:
            return None
        seen.add(symbol)
        if name in symbol.members:
            return symbol.members[name]
        for base in symbol.bases:
            result = self.member(base, name, seen)
            if result is not None:
                return result
        return None

    def substitute(self, type: StaticType, bindings: dict[str, StaticType]) -> StaticType:
        """呼出しで決まった型変数を戻り値やメンバー型へ反映する。

        :param type: 型変数を含む型。
        :param bindings: 型変数名と実際の型。
        :return: 型変数を置換した型。
        """
        if type.kind == 'typevar':
            return bindings.get(type.name, type.arguments[0] if type.arguments else StaticType('object', 'object'))
        return StaticType(type.kind, type.name, tuple(self.substitute(item, bindings) for item in type.arguments), type.symbol, type.value, type.inferred) if type.arguments else type

    def compatible(self, actual: StaticType, expected: StaticType, bindings: dict[str, StaticType] | None = None) -> bool:
        """部分型・Union・型変数・コンテナーの適合を判定する。

        :param actual: 実際の型。
        :param expected: 要求する型。
        :param bindings: 呼出しごとの型変数の対応。
        :return: 適合する場合はTrue。
        """
        bindings = {} if bindings is None else bindings
        if expected.kind == 'typevar':
            previous = bindings.get(expected.name)
            bindings[expected.name] = actual if previous is None or previous.kind == 'unknown' else unionType([previous, actual])
            return not expected.arguments or self.compatible(actual, expected.arguments[0], bindings)
        if actual.kind in {'unknown', 'error', 'never'} or expected.kind in {'unknown', 'error'}:
            return True
        if actual.kind == 'typevar':
            return not actual.arguments or self.compatible(actual.arguments[0], expected, bindings)
        if expected.kind == 'union':
            candidates = actual.arguments if actual.kind == 'union' else (actual,)
            return all(any(self.compatible(item, allowed, bindings) for allowed in expected.arguments) for item in candidates)
        if actual.kind == 'union':
            return all(self.compatible(item, expected, bindings) for item in actual.arguments)
        if expected.kind == 'literal':
            return actual.kind == 'literal' and actual.value == expected.value
        actual = plainType(actual)
        if expected.kind == 'object' and expected.symbol is None or expected.kind == 'object' and expected.name == 'object':
            return True
        if actual.kind == expected.kind and actual.kind in {'none', 'int', 'float', 'bool', 'str', 'bytes', 'ellipsis'}:
            return True
        if actual.kind in {'int', 'bool'} and expected.kind in {'int', 'float'}:
            return True
        if expected.kind == 'container' and expected.name in {'Iterable', 'Sequence'} and actual.kind in {'str', 'bytes'}:
            return not expected.arguments or self.compatible(self.elementType(actual), expected.arguments[0], bindings)
        if actual.kind == expected.kind == 'container':
            if expected.name in {'Iterable', 'Iterator', 'Sequence'}:
                return not expected.arguments or self.compatible(self.elementType(actual), expected.arguments[0], bindings)
            if expected.name == 'Mapping' and actual.name == 'dict':
                return all(self.compatible(a, b, bindings) for a, b in zip(actual.arguments, expected.arguments))
            if actual.name == expected.name == 'tuple':
                if len(expected.arguments) == 2 and expected.arguments[1].kind == 'ellipsis':
                    return all(self.compatible(item, expected.arguments[0], bindings) for item in actual.arguments if item.kind != 'ellipsis')
                if len(expected.arguments) == 1 and expected.arguments[0].kind == 'unknown':
                    return True
                if len(actual.arguments) != len(expected.arguments):
                    return False
            return actual.name == expected.name and all(self.compatible(a, b, bindings) for a, b in zip(actual.arguments, expected.arguments))
        if expected.kind == 'callable' and actual.kind in {'function', 'bound', 'callable'}:
            return True
        if actual.symbol is not None and expected.symbol is not None:
            pending = [actual.symbol]
            visited = set()
            while pending:
                symbol = pending.pop()
                if symbol is expected.symbol:
                    return True
                if symbol not in visited:
                    visited.add(symbol)
                    pending.extend(symbol.bases)
            if any(base.name == 'Protocol' for base in expected.symbol.bases):
                return all(self.member(actual.symbol, name) is not None for name in expected.symbol.members if not name.startswith('__'))
        return False

    def constrain(self, actual: StaticType, expected: StaticType) -> None:
        """利用先の制約から未定型と空のコンテナーの要素型を確定する。

        :param actual: 引数が保持する推論用の型セル。
        :param expected: 型変数を置換した仮引数の型。
        """
        if actual is expected or expected.kind in {'unknown', 'never', 'error', 'typevar'} or not self.compatible(actual, expected):
            return
        if actual.kind in {'unknown', 'never'}:
            self.mergeInto(actual, expected)
        elif actual.kind == 'union':
            for item in actual.arguments:
                if self.compatible(item, expected):
                    self.constrain(item, expected)
        elif expected.kind == 'union':
            candidates = [item for item in expected.arguments if self.compatible(actual, item)]
            if len(candidates) == 1:
                self.constrain(actual, candidates[0])
        elif actual.kind == expected.kind == 'container':
            if actual.name == expected.name == 'tuple' and len(expected.arguments) == 2 and expected.arguments[1].kind == 'ellipsis':
                for item in actual.arguments:
                    if item.kind != 'ellipsis':
                        self.constrain(item, expected.arguments[0])
            elif expected.name in {'Iterable', 'Iterator', 'Sequence'} and expected.arguments:
                if actual.name == 'tuple':
                    for item in actual.arguments:
                        if item.kind != 'ellipsis':
                            self.constrain(item, expected.arguments[0])
                elif actual.arguments:
                    self.constrain(actual.arguments[0], expected.arguments[0])
            else:
                for item, required in zip(actual.arguments, expected.arguments):
                    self.constrain(item, required)

    def elementType(self, type: StaticType) -> StaticType:
        """反復する値の要素型を求める。

        :param type: 列・辞書・反復可能オブジェクトの型。
        :return: 要素型。反復できない場合はunknown。
        """
        type = plainType(type)
        if type.kind == 'union':
            return unionType([self.elementType(item) for item in type.arguments])
        if type.kind == 'str':
            return StaticType('str')
        if type.kind == 'bytes':
            return StaticType('int')
        if type.kind == 'container' and type.name == 'tuple' and not type.arguments:
            return StaticType('never')
        if type.kind == 'container' and type.arguments:
            if type.name == 'tuple' and not any(item.kind == 'ellipsis' for item in type.arguments):
                return unionType(type.arguments)
            return type.arguments[0]
        if type.symbol is not None:
            iterator = self.member(type.symbol, '__iter__')
            if iterator is not None:
                return self.elementType(iterator.returns)
        return StaticType('unknown')

    def attributeSymbol(self, node: ast.Attribute, scope: dict[str, StaticSymbol]) -> StaticSymbol | None:
        """モジュール属性またはインスタンス属性の宣言を得る。

        :param node: 属性参照。
        :param scope: 現在の名前空間。
        :return: 見つかった属性の宣言。組込みの計算属性ではNone。
        """
        receiver = self.expression(node.value, scope)
        symbol = receiver.symbol
        if symbol is not None:
            return self.member(symbol, node.attr)
        return None

    def attributeType(self, receiver: StaticType, name: str, node: ast.AST) -> StaticType:
        """Unionと継承を考慮し、属性・メソッド・propertyの型を求める。

        :param receiver: 属性の対象となる値の型。
        :param name: 属性名。
        :param node: 診断の元ノード。
        :return: 属性または束縛済みメソッドの型。
        """
        receiver = plainType(receiver)
        if receiver.kind in {'never', 'error'}:
            return receiver
        if receiver.kind == 'unknown':
            return StaticType('unknown')
        if receiver.kind == 'typevar':
            return self.attributeType(receiver.arguments[0], name, node) if receiver.arguments else StaticType('object', 'object')
        if receiver.kind == 'union':
            results = [self.attributeType(item, name, node) for item in receiver.arguments]
            return unionType(results)
        if receiver.kind == 'module' and receiver.symbol is not None:
            member = receiver.symbol.members.get(name)
            if member is not None:
                if member.kind == 'alias':
                    self.resolveAlias(member)
                    return StaticType('type', arguments=(member.type,))
                return member.type
            self.fail(node, 'モジュールに名前がありません: ' + receiver.name + '.' + name)
            return StaticType('error')
        if receiver.symbol is not None:
            member = self.member(receiver.symbol, name)
            if member is not None:
                if member.kind == 'function':
                    if member.methodKind == 'property':
                        return member.returns
                    if member.methodKind == 'class':
                        return StaticType('bound', name, (receiver,), member)
                    if receiver.kind == 'type' or member.methodKind == 'static':
                        return member.type
                    return StaticType('bound', name, (receiver,), member)
                return member.type
        if receiver.kind in {'str', 'bytes', 'container'}:
            return StaticType('method', name, (receiver,))
        if name == '__class__':
            return StaticType('type', arguments=(receiver,), symbol=receiver.symbol)
        if receiver.kind == 'type' and name in {'__name__', '__module__', '__qualname__'}:
            return StaticType('str')
        self.fail(node, '属性を解決できません: ' + receiver.toString() + '.' + name)
        return StaticType('error')

    def expression(self, node: ast.AST | None, scope: dict[str, StaticSymbol],
                   expected: StaticType | None = None) -> StaticType:
        """Pythonの式を評価せず、参照と型を解析する。

        :param node: 解析する式。値がない場合はNone。
        :param scope: 現在の局所スコープ。
        :param expected: 代入・呼出し先が要求する型。省略時はNone。
        :return: 式の静的な型。
        """
        if node is None:
            return StaticType('none')
        path = self.referencePath(node)
        narrowed = scope.get(path) if path is not None else None
        if narrowed is not None and not isinstance(node, ast.Name):
            result = narrowed.type
            if self.currentModule is self.root:
                custom = self.root.syntax.pythonNodes.get(node)
                if isinstance(custom, Term):
                    self.types[custom] = result
            return result
        if isinstance(node, ast.Constant):
            result = self.literalType(node.value)
        elif isinstance(node, ast.Name):
            symbol = self.lookup(node.id, scope, node)
            result = StaticType('type', arguments=(symbol.type,)) if symbol.kind == 'alias' else symbol.type
        elif isinstance(node, ast.Attribute):
            narrowed = scope.get(self.referencePath(node))
            if narrowed is not None:
                result = narrowed.type
            else:
                receiver = self.expression(node.value, scope)
                result = self.attributeType(receiver, node.attr, node)
        elif isinstance(node, (ast.List, ast.Set, ast.Tuple)):
            name = 'list' if isinstance(node, ast.List) else 'set' if isinstance(node, ast.Set) else 'tuple'
            elements = []
            context = expected.arguments[0] if expected is not None and expected.kind == 'container' and expected.arguments else None
            for item in node.elts:
                type = self.expression(item.value if isinstance(item, ast.Starred) else item, scope, context)
                elements.append(self.elementType(type) if isinstance(item, ast.Starred) else type)
            if name == 'tuple':
                result = StaticType('container', name, tuple(elements))
            else:
                element = unionType(elements)
                result = StaticType('container', name, (element,), inferred=True)
            if expected is not None:
                self.compatible(result, expected)
        elif isinstance(node, ast.Dict):
            keys = []
            values = []
            keyContext = None
            valueContext = None
            if expected is not None and expected.kind == 'container' and len(expected.arguments) == 2:
                keyContext, valueContext = expected.arguments
            for key, value in zip(node.keys, node.values):
                if key is None:
                    other = self.expression(value, scope)
                    if other.kind == 'container' and len(other.arguments) == 2:
                        keys.append(other.arguments[0])
                        values.append(other.arguments[1])
                else:
                    keys.append(self.expression(key, scope, keyContext))
                    values.append(self.expression(value, scope, valueContext))
            result = StaticType('container', 'dict', (unionType(keys), unionType(values)), inferred=True)
            if expected is not None:
                self.compatible(result, expected)
        elif isinstance(node, (ast.ListComp, ast.SetComp, ast.DictComp, ast.GeneratorExp)):
            local = dict(scope)
            for generator in node.generators:
                iterable = self.expression(generator.iter, local)
                for name in self.targetNames(generator.target):
                    local.pop(name, None)
                self.assign(generator.target, self.elementType(iterable), local, trackLocal=False)
                for condition in generator.ifs:
                    self.expression(condition, local)
                    local = self.narrow(condition, local, True)
            if isinstance(node, ast.DictComp):
                result = StaticType('container', 'dict', (self.expression(node.key, local), self.expression(node.value, local)), inferred=True)
            else:
                name = 'list' if isinstance(node, ast.ListComp) else 'set' if isinstance(node, ast.SetComp) else 'Iterator'
                result = StaticType('container', name, (self.expression(node.elt, local),), inferred=True)
        elif isinstance(node, ast.IfExp):
            self.expression(node.test, scope)
            left = self.expression(node.body, self.narrow(node.test, scope, True), expected)
            right = self.expression(node.orelse, self.narrow(node.test, scope, False), expected)
            result = unionType([left, right])
        elif isinstance(node, ast.BoolOp):
            local = scope
            values = []
            for index, item in enumerate(node.values):
                value = self.expression(item, local, expected)
                if index != len(node.values) - 1:
                    candidates = value.arguments if value.kind == 'union' else (value,)
                    kept = [candidate for candidate in candidates if self.truthValue(candidate) is not (True if isinstance(node.op, ast.And) else False)]
                    values.extend(kept)
                    local = self.narrow(item, local, isinstance(node.op, ast.And))
                else:
                    values.append(value)
            result = unionType(values)
        elif isinstance(node, ast.UnaryOp):
            value = self.expression(node.operand, scope)
            result = StaticType('bool') if isinstance(node.op, ast.Not) else plainType(value)
        elif isinstance(node, ast.Compare):
            self.expression(node.left, scope)
            for item in node.comparators:
                self.expression(item, scope)
            result = StaticType('bool')
        elif isinstance(node, ast.BinOp):
            left = self.expression(node.left, scope)
            right = self.expression(node.right, scope)
            if isinstance(node.op, ast.BitOr) and left.kind == right.kind == 'type':
                result = StaticType('type', arguments=(unionType([left.arguments[0], right.arguments[0]]),))
            else:
                result = self.binaryType(left, right, node)
        elif isinstance(node, ast.Subscript):
            receiver = self.expression(node.value, scope)
            if receiver.kind == 'type':
                result = StaticType('type', arguments=(self.annotation(node, scope),))
            elif isinstance(node.slice, ast.Slice):
                for item in (node.slice.lower, node.slice.upper, node.slice.step):
                    if item is not None:
                        self.expression(item, scope)
                result = receiver
            else:
                self.expression(node.slice, scope)
                result = self.indexType(receiver, node.slice, node)
        elif isinstance(node, ast.Call):
            result = self.call(node, scope, expected)
        elif isinstance(node, ast.Lambda):
            symbol = self.symbolByNode.get(node)
            if symbol is None:
                symbol = StaticSymbol('<lambda>', 'function', StaticType('unknown'), node=node,
                                      module=self.currentModule, closure=dict(scope))
                symbol.type = StaticType('function', symbol=symbol)
                symbol.parameters = [StaticParameter(arg.arg, StaticType('unknown')) for arg in node.args.args]
                self.symbolByNode[node] = symbol
            result = symbol.type
        elif isinstance(node, ast.JoinedStr):
            for item in node.values:
                if isinstance(item, ast.FormattedValue):
                    self.expression(item.value, scope)
                    if item.format_spec is not None:
                        self.expression(item.format_spec, scope)
            result = StaticType('str')
        elif isinstance(node, ast.NamedExpr):
            result = self.expression(node.value, scope, expected)
            self.assign(node.target, result, scope)
        elif isinstance(node, (ast.Await, ast.Yield, ast.YieldFrom)):
            result = self.expression(node.value, scope)
        elif isinstance(node, ast.Starred):
            result = self.expression(node.value, scope, expected)
        else:
            self.fail(node, '未対応の式です: ' + node.__class__.__name__)
            result = StaticType('error')
        if self.currentModule is self.root:
            custom = self.root.syntax.pythonNodes.get(node)
            if isinstance(custom, Term):
                self.types[custom] = result
        return result

    def binaryType(self, left: StaticType, right: StaticType, node: ast.BinOp) -> StaticType:
        """演算子と左右の型から結果型を求める。

        :param left: 左辺の型。
        :param right: 右辺の型。
        :param node: 演算式の構文。
        :return: 演算結果の型。
        """
        left = plainType(left)
        right = plainType(right)
        if left.kind in {'error', 'never'}:
            return left
        if right.kind in {'error', 'never'}:
            return right
        if left.kind == 'union' or right.kind == 'union':
            return unionType([self.binaryType(a, b, node) for a in (left.arguments if left.kind == 'union' else (left,))
                              for b in (right.arguments if right.kind == 'union' else (right,))])
        if left.kind == 'unknown' or right.kind == 'unknown':
            return StaticType('unknown')
        if left.kind == right.kind == 'container' and left.name == right.name:
            return StaticType('container', left.name, tuple(unionType([a, b]) for a, b in zip(left.arguments, right.arguments)))
        if isinstance(node.op, ast.Mult) and left.kind == 'container' and right.kind in {'int', 'bool'}:
            return left
        if isinstance(node.op, ast.Mult) and left.kind in {'str', 'bytes'} and right.kind in {'int', 'bool'}:
            return left
        if isinstance(node.op, ast.Mult) and right.kind in {'str', 'bytes'} and left.kind in {'int', 'bool'}:
            return right
        if left.kind == right.kind and left.kind in {'str', 'bytes'}:
            return left
        if left.kind == 'str' and isinstance(node.op, ast.Mod):
            return StaticType('str')
        if isinstance(node.op, ast.Div) and left.kind in {'int', 'bool', 'float'} and right.kind in {'int', 'bool', 'float'}:
            return StaticType('float')
        if left.kind in {'int', 'bool', 'float'} and right.kind in {'int', 'bool', 'float'}:
            return StaticType('float' if 'float' in {left.kind, right.kind} else 'int')
        if left.symbol is not None:
            method = self.member(left.symbol, '__truediv__' if isinstance(node.op, ast.Div) else '__or__' if isinstance(node.op, ast.BitOr) else '__add__')
            if method is not None:
                return method.returns
        self.fail(node, '演算できない型です: ' + left.toString() + ' / ' + right.toString())
        return StaticType('error')

    def indexType(self, receiver: StaticType, index: ast.AST, node: ast.AST) -> StaticType:
        """辞書・列・文字列・__getitem__の要素型を求める。

        :param receiver: 添字の対象。
        :param index: 添字式。
        :param node: 診断の元ノード。
        :return: 要素型。
        """
        receiver = plainType(receiver)
        if receiver.kind in {'never', 'error'}:
            return receiver
        if receiver.kind == 'union':
            return unionType([self.indexType(item, index, node) for item in receiver.arguments])
        if receiver.kind in {'str', 'bytes'}:
            return StaticType('str' if receiver.kind == 'str' else 'int')
        if receiver.kind == 'container' and receiver.name == 'tuple' and not receiver.arguments:
            return StaticType('never')
        if receiver.kind == 'container' and receiver.arguments:
            if receiver.name in {'dict', 'Mapping'}:
                return receiver.arguments[-1]
            if receiver.name == 'tuple' and isinstance(index, ast.Constant) and isinstance(index.value, int):
                if any(item.kind == 'ellipsis' for item in receiver.arguments):
                    return receiver.arguments[0]
                if -len(receiver.arguments) <= index.value < len(receiver.arguments):
                    return receiver.arguments[index.value]
            return self.elementType(receiver)
        if receiver.symbol is not None:
            method = self.member(receiver.symbol, '__getitem__')
            if method is not None:
                return method.returns
        if receiver.kind != 'unknown':
            self.fail(node, '添字の対象を解決できません: ' + receiver.toString())
        return StaticType('unknown')

    def call(self, node: ast.Call, scope: dict[str, StaticSymbol], expected: StaticType | None) -> StaticType:
        """関数・クラス・組込みの呼出しを静的に解決する。

        :param node: 元の呼出し式。
        :param scope: 現在の名前空間。
        :param expected: 呼出し結果に要求する型。
        :return: 型変数を反映した戻り値型。
        """
        intrinsic = {'len', 'range', 'enumerate', 'zip', 'iter', 'next', 'sorted', 'reversed', 'all', 'any',
                     'isinstance', 'issubclass', 'getattr', 'hasattr', 'setattr', 'delattr', 'repr', 'id',
                     'min', 'max', 'sum', 'abs', 'round', 'super', 'type', 'int', 'float', 'bool', 'str',
                     'bytes', 'object', 'list', 'tuple', 'set', 'dict', 'frozenset', 'TypeVar', 'cast', 'field'}
        callee = self.expression(node.func, scope)
        if callee.kind in {'never', 'error'}:
            return callee
        symbol = callee.symbol
        if symbol is not None and symbol.name in intrinsic and symbol.module is not None and symbol.module.name in {'builtins', 'typing', 'dataclasses'}:
            return self.builtinCall(symbol.name, node, scope, expected)
        if callee.kind == 'method':
            return self.containerCall(callee.arguments[0], callee.name, node, scope)
        args = []
        for item in node.args:
            value = self.expression(item.value if isinstance(item, ast.Starred) else item, scope)
            if isinstance(item, ast.Starred):
                if value.kind == 'container' and value.name == 'tuple' and not any(item.kind == 'ellipsis' for item in value.arguments):
                    args.extend(value.arguments)
                else:
                    args.append(self.elementType(value))
            else:
                args.append(value)
        keywords = {item.arg: self.expression(item.value, scope) for item in node.keywords if item.arg is not None}
        if callee.kind == 'type':
            instance = callee.arguments[0] if callee.arguments else StaticType('object', symbol=callee.symbol)
            owner = callee.symbol or instance.symbol
            if owner is None:
                return instance
            constructor = self.member(owner, '__init__')
            if constructor is not None:
                self.applyCall(constructor, args, keywords, node, bound=True)
            elif owner.node is not None and isinstance(owner.node, ast.ClassDef) and any('dataclass' in ast.unparse(item) for item in owner.node.decorator_list):
                fields = self.dataclassFields(owner)
                parameters = [StaticParameter(item.name, item.type, default=self.fieldDefault(item)) for item in fields]
                temporary = StaticSymbol(owner.name, 'function', StaticType('unknown'), parameters=parameters, returns=instance)
                self.applyCall(temporary, args, keywords, node)
            elif args or keywords:
                pass
            return instance
        if callee.kind in {'function', 'bound'} and callee.symbol is not None:
            return self.applyCall(callee.symbol, args, keywords, node, bound=callee.kind == 'bound')
        if callee.kind == 'callable':
            return callee.arguments[-1] if callee.arguments else StaticType('unknown')
        if callee.kind == 'union':
            results = [self.applyCall(item.symbol, args, keywords, node, bound=item.kind == 'bound')
                       for item in callee.arguments if item.symbol is not None and item.kind in {'function', 'bound'}]
            results.extend(self.containerCall(item.arguments[0], item.name, node, scope) for item in callee.arguments if item.kind == 'method')
            results.extend(item.arguments[-1] for item in callee.arguments if item.kind == 'callable' and item.arguments)
            if results:
                return unionType(results)
        if callee.kind not in {'unknown', 'error'}:
            self.fail(node, '呼出し可能な型ではありません: ' + callee.toString())
        return StaticType('unknown')

    def fieldDefault(self, symbol: StaticSymbol) -> ast.expr | None:
        """データクラスのフィールドに既定値があるかを取得する。

        :param symbol: フィールドの宣言。
        :return: 既定値の構文。必須の場合はNone。
        """
        return symbol.node.value if isinstance(symbol.node, ast.AnnAssign) else None

    def dataclassFields(self, owner: StaticSymbol) -> list[StaticSymbol]:
        """継承順にデータクラスのフィールドを取得する。

        :param owner: 対象のクラス。
        :return: 基底のフィールドを先に並べた一覧。
        """
        result = []
        names = set()
        for base in owner.bases:
            for member in self.dataclassFields(base):
                result.append(member)
                names.add(member.name)
        for member in owner.members.values():
            if member.kind == 'variable' and member.name not in names:
                result.append(member)
        return result

    def applyCall(self, function: StaticSymbol, args: list[StaticType], keywords: dict[str, StaticType],
                  node: ast.AST, bound: bool = False) -> StaticType:
        """引数の位置・名前・型を照合し、型変数を推論する。

        :param function: 呼出し先の関数。
        :param args: 位置引数の型。
        :param keywords: キーワード引数の型。
        :param node: 診断の元ノード。
        :param bound: 先頭のself・clsが束縛済みかを示す。
        :return: 型変数を置換した戻り値型。
        """
        if function.overloads:
            candidates = [function, *function.overloads]
            function = next((candidate for candidate in candidates if self.acceptsCall(candidate, args, keywords, bound)), function)
        parameters = function.parameters[1:] if bound and function.methodKind != 'static' else function.parameters
        bindings = {}
        constraints: list[tuple[StaticType, StaticType]] = []
        assigned = set()
        position = 0
        variadic = next((item for item in parameters if item.kind == 'vararg'), None)
        keywordRest = next((item for item in parameters if item.kind == 'kwarg'), None)
        for actual in args:
            while position < len(parameters) and parameters[position].kind not in {'positional', 'posonly'}:
                if parameters[position].kind == 'vararg':
                    break
                position += 1
            parameter = parameters[position] if position < len(parameters) else variadic
            if parameter is None:
                self.fail(node, '位置引数が多すぎます: ' + function.qualifiedName)
                continue
            if parameter.kind != 'vararg':
                position += 1
                assigned.add(parameter.name)
            if not self.compatible(actual, parameter.type, bindings):
                self.fail(node, '引数の型が一致しません: ' + parameter.name + ': ' + actual.toString() + ' / ' + parameter.type.toString())
            constraints.append((actual, parameter.type))
            if parameter.type.kind == 'unknown':
                self.mergeInto(parameter.type, actual)
        for name, actual in keywords.items():
            parameter = next((item for item in parameters if item.name == name and item.kind != 'posonly'), keywordRest)
            if parameter is None:
                self.fail(node, '未知のキーワード引数です: ' + name)
                continue
            if name in assigned:
                self.fail(node, '引数が重複しています: ' + name)
            assigned.add(name)
            if not self.compatible(actual, parameter.type, bindings):
                self.fail(node, '引数の型が一致しません: ' + name + ': ' + actual.toString() + ' / ' + parameter.type.toString())
            constraints.append((actual, parameter.type))
            if parameter.type.kind == 'unknown':
                self.mergeInto(parameter.type, actual)
        for parameter in parameters:
            if parameter.name not in assigned and parameter.default is None and parameter.kind not in {'vararg', 'kwarg'}:
                self.fail(node, '必須引数がありません: ' + function.qualifiedName + '.' + parameter.name)
        for actual, required in constraints:
            self.constrain(actual, self.substitute(required, bindings))
        if isinstance(function.node, ast.Lambda):
            local = dict(function.closure)
            for parameter, actual in zip(parameters, args):
                local[parameter.name] = StaticSymbol(parameter.name, 'variable', actual)
            previous = self.currentModule
            self.currentModule = function.module or previous
            inferred = self.expression(function.node.body, local)
            self.mergeInto(function.returns, inferred)
            self.currentModule = previous
        return self.substitute(function.returns, bindings)

    def acceptsCall(self, function: StaticSymbol, args: list[StaticType], keywords: dict[str, StaticType],
                    bound: bool) -> bool:
        """診断を出さずにオーバーロード候補を照合する。

        :param function: 候補の宣言。
        :param args: 位置引数の型。
        :param keywords: キーワード引数の型。
        :param bound: self・clsが束縛済みかを示す。
        :return: この署名で呼び出せる場合はTrue。
        """
        parameters = function.parameters[1:] if bound and function.methodKind != 'static' else function.parameters
        positional = [item for item in parameters if item.kind in {'positional', 'posonly'}]
        variadic = next((item for item in parameters if item.kind == 'vararg'), None)
        rest = next((item for item in parameters if item.kind == 'kwarg'), None)
        if len(args) > len(positional) and variadic is None:
            return False
        assigned = set()
        for index, type in enumerate(args):
            parameter = positional[index] if index < len(positional) else variadic
            if parameter is None or not self.compatible(type, parameter.type):
                return False
            assigned.add(parameter.name)
        for name, type in keywords.items():
            parameter = next((item for item in parameters if item.name == name), rest)
            if parameter is None or not self.compatible(type, parameter.type):
                return False
            assigned.add(parameter.name)
        return all(item.name in assigned or item.default is not None or item.kind in {'vararg', 'kwarg'} for item in parameters)

    def builtinCall(self, name: str, node: ast.Call, scope: dict[str, StaticSymbol],
                    expected: StaticType | None) -> StaticType:
        """型に依存する組込み関数の規則を適用する。

        :param name: 組込み関数名。
        :param node: 呼出しの構文。
        :param scope: 現在の名前空間。
        :param expected: 代入先が要求する型。
        :return: 引数から求めた結果型。
        """
        args = [self.expression(item.value if isinstance(item, ast.Starred) else item, scope) for item in node.args]
        keywords = {item.arg: item.value for item in node.keywords if item.arg is not None}
        if name == 'TypeVar':
            variableName = node.args[0].value if node.args and isinstance(node.args[0], ast.Constant) else 'T'
            bound = self.annotation(keywords['bound'], scope) if 'bound' in keywords else None
            return StaticType('typevar', str(variableName), (bound,) if bound is not None else ())
        if name == 'cast' and len(node.args) == 2:
            return self.annotation(node.args[0], scope)
        if name == 'field':
            if 'default' in keywords:
                return self.expression(keywords['default'], scope, expected)
            if 'default_factory' in keywords:
                factory = self.expression(keywords['default_factory'], scope)
                if factory.kind == 'type' and factory.arguments:
                    return expected or factory.arguments[0]
                if factory.symbol is not None:
                    inferred = self.applyCall(factory.symbol, [], {}, node)
                    if expected is not None:
                        self.compatible(inferred, expected)
                    return expected or inferred
            return expected or StaticType('unknown')
        if name in {'isinstance', 'issubclass', 'hasattr', 'all', 'any'}:
            return StaticType('bool')
        if name in {'len', 'id'}:
            return StaticType('int')
        if name in {'repr', 'str'}:
            return StaticType('str')
        if name in {'int', 'float', 'bool', 'bytes', 'object'}:
            return StaticType(name)
        if name == 'type':
            return StaticType('type', arguments=(plainType(args[0]),), symbol=plainType(args[0]).symbol) if args else StaticType('type')
        if name == 'range':
            return StaticType('container', 'Sequence', (StaticType('int'),))
        if name in {'list', 'set', 'frozenset', 'tuple'}:
            element = self.elementType(args[0]) if args else StaticType('never')
            if name == 'tuple' and args and args[0].kind == 'container' and args[0].name == 'tuple':
                return args[0]
            result = StaticType('container', name, (element, StaticType('ellipsis')) if name == 'tuple' else (element,), inferred=True)
            if expected is not None:
                self.compatible(result, expected)
            return result
        if name == 'dict':
            if args and args[0].kind == 'container' and args[0].name in {'dict', 'Mapping'}:
                return args[0]
            if args:
                pair = self.elementType(args[0])
                if pair.kind == 'container' and len(pair.arguments) == 2:
                    return StaticType('container', 'dict', pair.arguments, inferred=True)
            result = StaticType('container', 'dict', (StaticType('str') if keywords else StaticType('never'),
                                                     unionType([self.expression(item, scope) for item in keywords.values()])), inferred=True)
            if expected is not None:
                self.compatible(result, expected)
            return result
        if name == 'enumerate':
            element = self.elementType(args[0]) if args else StaticType('unknown')
            return StaticType('container', 'Iterator', (StaticType('container', 'tuple', (StaticType('int'), element)),))
        if name == 'zip':
            return StaticType('container', 'Iterator', (StaticType('container', 'tuple', tuple(self.elementType(item) for item in args)),))
        if name in {'iter', 'reversed', 'sorted'}:
            element = self.elementType(args[0]) if args else StaticType('unknown')
            if 'key' in keywords:
                key = self.expression(keywords['key'], scope)
                if key.symbol is not None:
                    self.applyCall(key.symbol, [element], {}, node)
            return StaticType('container', 'list' if name == 'sorted' else 'Iterator', (element,))
        if name == 'next':
            element = self.elementType(args[0]) if args else StaticType('unknown')
            return unionType([element, args[1]]) if len(args) > 1 else element
        if name in {'sum', 'min', 'max'}:
            elements = [self.elementType(args[0])] if len(args) == 1 else args
            if 'default' in keywords:
                elements.append(self.expression(keywords['default'], scope))
            result = unionType([plainType(item) for item in elements])
            if 'key' in keywords:
                key = self.expression(keywords['key'], scope)
                if key.symbol is not None:
                    self.applyCall(key.symbol, [result], {}, node)
            return result
        if name in {'abs', 'round'}:
            return plainType(args[0]) if args else StaticType('int')
        if name == 'getattr':
            if len(node.args) >= 2 and isinstance(node.args[1], ast.Constant) and isinstance(node.args[1].value, str):
                receiver = args[0]
                variants = receiver.arguments if receiver.kind == 'union' else (receiver,)
                found = []
                missing = False
                for variant in variants:
                    variant = plainType(variant)
                    member = self.member(variant.symbol, node.args[1].value) if variant.symbol is not None else None
                    if member is not None:
                        found.append(member.type)
                    else:
                        missing = True
                if missing and len(args) > 2:
                    found.append(args[2])
                if found:
                    return unionType(found)
                return args[2] if len(args) > 2 else StaticType('object', 'object')
            return StaticType('object', 'object')
        if name in {'setattr', 'delattr'}:
            return StaticType('none')
        if name == 'super':
            owner = self.currentFunction.owner if self.currentFunction is not None else None
            if owner is not None and owner.bases:
                return owner.bases[0].type.arguments[0]
            return StaticType('object', 'object')
        return StaticType('unknown')

    def containerCall(self, receiver: StaticType, name: str, node: ast.Call,
                      scope: dict[str, StaticSymbol]) -> StaticType:
        """コンテナーと文字列のメソッドに型引数を反映する。

        :param receiver: 呼出し対象の型。
        :param name: メソッド名。
        :param node: 元の呼出し。
        :param scope: 現在の名前空間。
        :return: メソッドの戻り値型。
        """
        args = [self.expression(item.value if isinstance(item, ast.Starred) else item, scope) for item in node.args]
        if receiver.kind in {'str', 'bytes'}:
            if name in {'startswith', 'endswith', 'isspace', 'isidentifier', 'isdigit', 'isalpha', 'isalnum', 'islower', 'isupper'}:
                return StaticType('bool')
            if name in {'find', 'rfind', 'index', 'count'}:
                return StaticType('int')
            if name == 'encode':
                return StaticType('bytes')
            if name == 'decode':
                return StaticType('str')
            if name in {'split', 'rsplit', 'splitlines'}:
                return StaticType('container', 'list', (StaticType(receiver.kind),))
            if name in {'partition', 'rpartition'}:
                return StaticType('container', 'tuple', (StaticType(receiver.kind),) * 3)
            if name in {'join', 'replace', 'lower', 'upper', 'strip', 'lstrip', 'rstrip', 'format', 'removeprefix', 'removesuffix'}:
                return StaticType(receiver.kind)
        if receiver.kind == 'container':
            if receiver.name in {'dict', 'Mapping'} and len(receiver.arguments) == 2:
                key, value = receiver.arguments
                if name in {'get', 'setdefault'}:
                    default = args[1] if len(args) > 1 else StaticType('none')
                    if name == 'setdefault':
                        if args:
                            self.storeElement(receiver, 0, args[0], node)
                        self.storeElement(receiver, 1, default, node)
                        return receiver.arguments[1]
                    return unionType([value, default])
                if name == 'items':
                    return StaticType('container', 'Iterable', (StaticType('container', 'tuple', (key, value)),))
                if name in {'keys', 'values'}:
                    return StaticType('container', 'Iterable', (key if name == 'keys' else value,))
                if name == 'pop':
                    return unionType([value, args[1]]) if len(args) > 1 else value
                if name == 'update':
                    if args and args[0].kind == 'container' and len(args[0].arguments) == 2:
                        self.storeElement(receiver, 0, args[0].arguments[0], node)
                        self.storeElement(receiver, 1, args[0].arguments[1], node)
                    return StaticType('none')
            element = self.elementType(receiver)
            if name in {'append', 'add', 'insert'}:
                if args:
                    self.storeElement(receiver, 0, args[-1], node)
                return StaticType('none')
            if name in {'extend', 'update'}:
                if args:
                    self.storeElement(receiver, 0, self.elementType(args[0]), node)
                return StaticType('none')
            if name in {'pop', '__next__'}:
                return element
            if name in {'copy', 'union', 'intersection', 'difference'}:
                return receiver
            if name in {'clear', 'remove', 'discard', 'sort', 'reverse'}:
                return StaticType('none')
            if name in {'count', 'index'}:
                return StaticType('int')
        self.fail(node, 'メソッドがありません: ' + receiver.toString() + '.' + name)
        return StaticType('error')

    def referencePath(self, node: ast.AST) -> str | None:
        """名前・属性・定数キーの添字とgetを同じ参照へ対応付ける。

        :param node: 型を絞り込む参照の構文。
        :return: 同じ値の参照を区別する文字列。対象外の場合はNone。
        """
        if isinstance(node, ast.Name):
            return node.id
        if isinstance(node, ast.Attribute):
            parent = self.referencePath(node.value)
            return parent + '.' + node.attr if parent is not None else None
        if isinstance(node, ast.Subscript) and isinstance(node.slice, ast.Constant):
            parent = self.referencePath(node.value)
            return parent + '[' + repr(node.slice.value) + ']' if parent is not None else None
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute) and node.func.attr == 'get' and len(node.args) == 1 and isinstance(node.args[0], ast.Constant):
            parent = self.referencePath(node.func.value)
            return parent + '[' + repr(node.args[0].value) + ']' if parent is not None else None
        return None

    def truthValue(self, type: StaticType) -> bool | None:
        """定数だけから真偽が確定するかを調べる。

        :param type: 判定する値の型。
        :return: 確定した真偽値。値によって変わる場合はNone。
        """
        if type.kind == 'none':
            return False
        if type.kind == 'literal':
            return bool(type.value)
        return None

    def isSubtype(self, actual: StaticType, expected: StaticType) -> bool:
        """型セルを変更せず、絞込みに使う部分型関係を調べる。

        :param actual: 絞込み前の型。
        :param expected: 条件が要求する型。
        :return: actualの全要素がexpectedに含まれる場合はTrue。
        """
        if actual.kind == 'never':
            return True
        if expected.kind == 'unknown':
            return True
        if expected.kind == 'union':
            variants = actual.arguments if actual.kind == 'union' else (actual,)
            return all(any(self.isSubtype(item, allowed) for allowed in expected.arguments) for item in variants)
        if actual.kind == 'union':
            return all(self.isSubtype(item, expected) for item in actual.arguments)
        if expected.kind == 'literal':
            return actual.kind == 'literal' and actual.value == expected.value and plainType(actual).kind == plainType(expected).kind
        actual = plainType(actual)
        if expected.kind == 'object' and expected.symbol is None:
            return actual.kind not in {'unknown', 'error'}
        if actual.kind == expected.kind and actual.kind in {'none', 'int', 'float', 'bool', 'str', 'bytes', 'ellipsis'}:
            return True
        if actual.kind == 'bool' and expected.kind == 'int':
            return True
        if actual.kind == expected.kind == 'container':
            if expected.name in {'Iterable', 'Sequence'} and actual.name in {'list', 'tuple', 'Sequence', 'Iterable'}:
                return not expected.arguments or self.isSubtype(self.elementType(actual), expected.arguments[0])
            if actual.name != expected.name and not (expected.name == 'Mapping' and actual.name == 'dict'):
                return False
            if expected.name == 'tuple' and len(expected.arguments) == 1 and expected.arguments[0].kind == 'unknown':
                return True
            if expected.name == 'tuple' and len(expected.arguments) == 2 and expected.arguments[1].kind == 'ellipsis':
                return all(self.isSubtype(item, expected.arguments[0]) for item in actual.arguments if item.kind != 'ellipsis')
            return len(actual.arguments) == len(expected.arguments) and all(self.isSubtype(item, allowed) for item, allowed in zip(actual.arguments, expected.arguments))
        if actual.symbol is not None:
            pending = [actual.symbol]
            seen = set()
            while pending:
                symbol = pending.pop()
                if symbol is expected.symbol or symbol.qualifiedName == 'builtins.' + expected.kind:
                    return True
                if symbol not in seen:
                    seen.add(symbol)
                    pending.extend(symbol.bases)
        return False

    def narrow(self, condition: ast.AST, scope: dict[str, StaticSymbol], positive: bool) -> dict[str, StaticSymbol]:
        """短絡評価・isinstance・type・有限集合との比較で型を絞り込む。

        :param condition: 条件式。
        :param scope: 分岐前の名前空間。
        :param positive: 条件が成立する側かを示す。
        :return: この分岐だけに適用する型情報を持つ名前空間。
        """
        result = dict(scope)
        if isinstance(condition, ast.Name):
            symbol = scope.get(condition.id)
            if symbol is not None and symbol.predicate is not None:
                return self.narrow(symbol.predicate, scope, positive)
        if isinstance(condition, ast.UnaryOp) and isinstance(condition.op, ast.Not):
            return self.narrow(condition.operand, result, not positive)
        if isinstance(condition, ast.Compare) and len(condition.ops) > 1:
            comparisons = [ast.Compare(left=left, ops=[operator], comparators=[right])
                           for left, operator, right in zip([condition.left, *condition.comparators[:-1]], condition.ops, condition.comparators)]
            if positive and all(isinstance(operator, ast.Eq) for operator in condition.ops):
                for comparison in reversed(comparisons):
                    result = self.narrow(comparison, result, True)
                return result
            return self.narrow(ast.BoolOp(op=ast.And(), values=comparisons), scope, positive)
        if isinstance(condition, ast.BoolOp):
            if isinstance(condition.op, ast.And) and positive or isinstance(condition.op, ast.Or) and not positive:
                for item in condition.values:
                    result = self.narrow(item, result, positive)
                return result
            alternatives = []
            prefix = scope
            for item in condition.values:
                alternatives.append(self.narrow(item, prefix, positive))
                prefix = self.narrow(item, prefix, not positive)
            result = alternatives[0]
            for alternative in alternatives[1:]:
                result = self.mergeScopes(result, alternative)
            return result
        target = None
        allowed = None
        truthiness = False
        if isinstance(condition, ast.Call) and ast.unparse(condition.func) in {'isinstance', 'builtins.isinstance'} and len(condition.args) == 2:
            target = condition.args[0]
            nodes = condition.args[1].elts if isinstance(condition.args[1], ast.Tuple) else [condition.args[1]]
            allowed = [self.annotation(item, scope) for item in nodes]
        elif isinstance(condition, ast.Compare) and len(condition.ops) == 1:
            operator = condition.ops[0]
            right = condition.comparators[0]
            left = condition.left
            if isinstance(left, ast.Call) and ast.unparse(left.func) in {'type', 'builtins.type'} and len(left.args) == 1 and isinstance(operator, (ast.Is, ast.IsNot, ast.Eq, ast.NotEq)):
                target = left.args[0]
                allowed = [self.annotation(right, scope)]
            elif isinstance(right, ast.Constant) and isinstance(operator, (ast.Is, ast.IsNot, ast.Eq, ast.NotEq)):
                target = condition.left
                allowed = [self.literalType(right.value)]
            elif isinstance(operator, (ast.In, ast.NotIn)) and isinstance(right, (ast.Set, ast.Tuple, ast.List)) and all(isinstance(item, ast.Constant) for item in right.elts):
                target = left
                allowed = [self.expression(item, scope) for item in right.elts]
            elif isinstance(operator, (ast.Eq, ast.NotEq)):
                rightType = self.expression(right, scope)
                candidates = rightType.arguments if rightType.kind == 'union' else (rightType,)
                if candidates and all(item.kind == 'literal' for item in candidates):
                    target = left
                    allowed = list(candidates)
            if isinstance(operator, (ast.IsNot, ast.NotEq, ast.NotIn)):
                positive = not positive
        elif isinstance(condition, (ast.Name, ast.Attribute, ast.Subscript, ast.Call)):
            target = condition
            truthiness = True
        if target is None:
            return result
        actual = self.expression(target, scope)
        variants = actual.arguments if actual.kind == 'union' else (actual,)
        selected = []
        for variant in variants:
            if truthiness:
                truth = self.truthValue(variant)
                if truth is None or truth == positive:
                    selected.append(variant)
                continue
            matches = any(self.isSubtype(variant, type) for type in allowed)
            if positive:
                if matches:
                    selected.append(variant)
                else:
                    selected.extend(type for type in allowed if variant.kind == 'unknown' or self.isSubtype(type, variant))
            elif not matches:
                selected.append(variant)
        path = self.referencePath(target)
        if path is not None:
            original = scope.get(path)
            result[path] = replace(original, type=unionType(selected)) if original is not None else StaticSymbol(path, 'variable', unionType(selected))
        if isinstance(target, ast.Attribute) and allowed is not None:
            receiverPath = self.referencePath(target.value)
            receiver = self.expression(target.value, scope)
            candidates = receiver.arguments if receiver.kind == 'union' else (receiver,)
            kept = []
            for candidate in candidates:
                member = self.member(candidate.symbol, target.attr) if candidate.symbol is not None else None
                if member is None:
                    continue
                memberType = member.returns if member.methodKind == 'property' else member.type
                choices = memberType.arguments if memberType.kind == 'union' else (memberType,)
                covered = all(any(self.isSubtype(item, type) for type in allowed) for item in choices)
                possible = any(self.isSubtype(item, type) or self.isSubtype(type, item) for item in choices for type in allowed)
                if positive and possible or not positive and not covered:
                    kept.append(candidate)
            if receiverPath is not None:
                original = scope.get(receiverPath)
                result[receiverPath] = replace(original, type=unionType(kept)) if original is not None else StaticSymbol(receiverPath, 'variable', unionType(kept))
        return result

    def assign(self, target: ast.AST, value: StaticType, scope: dict[str, StaticSymbol],
               annotation: StaticType | None = None, trackLocal: bool = True) -> None:
        """代入時点の型を置き換え、宣言の制約と局所変数の集計を保持する。

        :param target: 代入先。
        :param value: 右辺の型。
        :param scope: 現在の名前空間。
        :param annotation: 明示型注釈。省略時はNone。
        :param trackLocal: 関数の局所変数表へ記録するか。内包表記の束縛ではFalse。
        """
        if isinstance(target, ast.Name):
            previous = scope.get(target.id)
            constraint = annotation or (previous.annotationType if previous is not None else None)
            if constraint is not None and not self.compatible(value, constraint):
                self.fail(target, '代入の型が一致しません: ' + target.id + ': ' + value.toString() + ' / ' + constraint.toString())
            assigned = constraint if constraint is not None and constraint.kind == 'container' else value
            symbol = StaticSymbol(target.id, 'typevar' if value.kind == 'typevar' else 'variable', assigned,
                                  node=target, module=self.currentModule, declared=constraint is not None,
                                  annotationType=constraint)
            for path in list(scope):
                dependent = scope[path]
                if dependent.predicate is not None and any(isinstance(item, ast.Name) and item.id == target.id for item in ast.walk(dependent.predicate)):
                    scope[path] = replace(dependent, predicate=None)
                if path.startswith(target.id + '.') or path.startswith(target.id + '['):
                    del scope[path]
            scope[target.id] = symbol
            if trackLocal and self.currentFunction is not None:
                canonical = self.currentFunction.locals.get(target.id)
                if canonical is None:
                    self.currentFunction.locals[target.id] = replace(symbol)
                elif not canonical.declared:
                    summary = symbol.type if canonical.type.kind == 'unknown' else unionType([canonical.type, symbol.type])
                    self.currentFunction.locals[target.id] = replace(canonical, type=summary)
        elif isinstance(target, (ast.Tuple, ast.List)):
            elements = value.arguments if value.kind == 'container' and value.name == 'tuple' and not any(item.kind == 'ellipsis' for item in value.arguments) else ()
            if value.kind == 'union' and all(item.kind == 'container' and item.name == 'tuple' for item in value.arguments):
                elements = tuple(unionType([item.arguments[index] for item in value.arguments if index < len(item.arguments)])
                                 for index in range(len(target.elts)))
            for index, item in enumerate(target.elts):
                if isinstance(item, ast.Starred):
                    self.assign(item.value, StaticType('container', 'list', (self.elementType(value),), inferred=True), scope, trackLocal=trackLocal)
                else:
                    self.assign(item, elements[index] if index < len(elements) else self.elementType(value), scope, trackLocal=trackLocal)
        elif isinstance(target, ast.Attribute):
            receiver = self.expression(target.value, scope)
            if receiver.symbol is not None:
                member = self.member(receiver.symbol, target.attr)
                if member is None:
                    member = StaticSymbol(target.attr, 'variable', annotation or plainType(value), node=target,
                                          module=self.currentModule, owner=receiver.symbol, declared=annotation is not None)
                    receiver.symbol.members[target.attr] = member
                elif member.declared:
                    if not self.compatible(value, member.type):
                        self.fail(target, '属性への代入型が一致しません: ' + target.attr + ': ' + value.toString() + ' / ' + member.type.toString())
                else:
                    self.mergeInto(member.type, value)
            path = self.referencePath(target)
            if path is not None:
                constraint = member.type if receiver.symbol is not None and member is not None and member.declared else annotation
                scope[path] = StaticSymbol(path, 'variable', constraint if constraint is not None and constraint.kind == 'container' else value,
                                           annotationType=constraint)
        elif isinstance(target, ast.Subscript):
            receiver = self.expression(target.value, scope)
            if receiver.kind == 'container' and receiver.arguments:
                if receiver.name in {'dict', 'Mapping'} and len(receiver.arguments) == 2:
                    self.storeElement(receiver, 0, self.expression(target.slice, scope), target)
                    self.storeElement(receiver, 1, value, target)
                else:
                    self.storeElement(receiver, 0, value, target)
            path = self.referencePath(target)
            if path is not None:
                scope[path] = StaticSymbol(path, 'variable', value)
        elif isinstance(target, ast.Starred):
            self.assign(target.value, value, scope, annotation, trackLocal)

    def storeElement(self, receiver: StaticType, index: int, value: StaticType, node: ast.AST) -> None:
        """推論中の要素型を統合し、注釈された要素型への書込みを検査する。

        :param receiver: 書込み先のコンテナー。
        :param index: 更新する型引数の位置。
        :param value: 書き込む値の型。
        :param node: 診断元の構文。
        """
        element = receiver.arguments[index]
        if receiver.inferred and element.kind == 'container' and value.kind == 'container':
            self.mergeInto(element, value)
        if element.kind in {'unknown', 'never'}:
            self.mergeInto(element, value)
        elif receiver.inferred and not self.isSubtype(value, element):
            arguments = list(receiver.arguments)
            arguments[index] = unionType([element, value])
            receiver.arguments = tuple(arguments)
        elif not self.compatible(value, element):
            self.fail(node, 'コンテナーへ書き込む要素の型が一致しません: ' + value.toString() + ' / ' + element.toString())
        else:
            self.constrain(value, element)

    def initializeFunction(self, symbol: StaticSymbol) -> None:
        """関数の型注釈とself・cls・可変長引数を準備する。

        :param symbol: 初期化する関数宣言。
        """
        node = symbol.node
        if not isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)) or symbol.module is None:
            return
        previous = self.currentModule
        self.currentModule = symbol.module
        scope = {**symbol.module.symbols, **symbol.closure}
        positional = [*node.args.posonlyargs, *node.args.args]
        defaults = [None] * (len(positional) - len(node.args.defaults)) + list(node.args.defaults)
        declarations = [(argument, default, 'posonly' if index < len(node.args.posonlyargs) else 'positional')
                        for index, (argument, default) in enumerate(zip(positional, defaults))]
        declarations.extend((argument, default, 'keywordOnly') for argument, default in zip(node.args.kwonlyargs, node.args.kw_defaults))
        if node.args.vararg is not None:
            declarations.append((node.args.vararg, None, 'vararg'))
        if node.args.kwarg is not None:
            declarations.append((node.args.kwarg, None, 'kwarg'))
        old = {parameter.name: parameter for parameter in symbol.parameters}
        parameters = []
        for index, (argument, default, kind) in enumerate(declarations):
            type = self.annotation(argument.annotation, scope)
            if symbol.owner is not None and index == 0 and symbol.methodKind != 'static' and argument.annotation is None:
                type = symbol.owner.type if symbol.methodKind == 'class' else symbol.owner.type.arguments[0]
            previousParameter = old.get(argument.arg)
            if argument.annotation is None and type.kind == 'unknown' and previousParameter is not None:
                type = previousParameter.type
            parameter = StaticParameter(argument.arg, type, kind, default)
            parameters.append(parameter)
            localType = StaticType('container', 'tuple', (type, StaticType('ellipsis'))) if kind == 'vararg' else StaticType('container', 'dict', (StaticType('str'), type)) if kind == 'kwarg' else type
            symbol.locals[argument.arg] = StaticSymbol(argument.arg, 'variable', localType, node=argument,
                                                       module=symbol.module, declared=argument.annotation is not None,
                                                       annotationType=localType if argument.annotation is not None else None)
        symbol.parameters = parameters
        if node.returns is not None:
            symbol.returns = self.annotation(node.returns, scope)
        self.currentModule = previous

    def initializeDeclarations(self) -> None:
        """全モジュールのimport・型別名・クラスフィールド・署名を解決する。"""
        self.currentFunction = None
        for module in list(self.modules.values()):
            self.currentModule = module
            for node in self.moduleImports(module):
                self.importStatement(node, module.symbols, module)
            for symbol in module.symbols.values():
                if symbol.kind == 'alias':
                    self.resolveAlias(symbol)
            self.moduleStatements(module, declarationsOnly=True)
        for symbol in list(self.classes.values()):
            if not isinstance(symbol.node, ast.ClassDef) or symbol.module is None:
                continue
            self.currentModule = symbol.module
            scope = {**symbol.module.symbols, **symbol.members}
            bases = []
            for node in symbol.node.bases:
                base = self.annotation(node, scope)
                if base.symbol is not None and base.symbol is not symbol:
                    bases.append(base.symbol)
            symbol.bases = bases
            for member in symbol.members.values():
                if isinstance(member.node, ast.AnnAssign) and member.kind != 'alias':
                    member.type = self.annotation(member.node.annotation, scope)
                    member.annotationType = member.type
                elif isinstance(member.node, ast.Assign):
                    if any(base.name in {'IntEnum', 'Enum'} for base in symbol.bases):
                        member.type = symbol.type.arguments[0]
                    else:
                        self.mergeInto(member.type, self.expression(member.node.value, scope))
        for function in self.functions:
            self.initializeFunction(function)
        self.currentModule = self.root

    def moduleStatements(self, module: SourceModule, declarationsOnly: bool = False) -> None:
        """分岐後の大域束縛を、import先が共有する公開表へ反映する。

        :param module: 文列と公開表を持つモジュール。
        :param declarationsOnly: 宣言の初期化だけを行うかを示す。
        """
        after = self.statements(module.tree.body, module.symbols, declarationsOnly)
        if after is not None:
            module.symbols.update(after)

    def returnValue(self, node: ast.AST, value: StaticType) -> None:
        """戻り値の注釈を検査し、未注釈なら推論結果を反映する。

        :param node: returnまたは関数末尾の構文。
        :param value: 戻り値の型。
        """
        function = self.currentFunction
        if function is None:
            return
        declared = isinstance(function.node, (ast.FunctionDef, ast.AsyncFunctionDef)) and function.node.returns is not None
        if declared:
            if not self.compatible(value, function.returns):
                self.fail(node, '戻り値の型が一致しません: ' + value.toString() + ' / ' + function.returns.toString())
        elif function.returns.kind == 'unknown':
            self.mergeInto(function.returns, value)
        elif not self.compatible(value, function.returns):
            function.returns = unionType([function.returns, plainType(value)])

    def statements(self, body: list[ast.stmt], scope: dict[str, StaticSymbol],
                   declarationsOnly: bool = False) -> dict[str, StaticSymbol] | None:
        """文列を静的に走査し、分岐・例外・反復のスコープを解析する。

        :param body: 解析する文列。
        :param scope: 入り口の局所スコープ。
        :param declarationsOnly: モジュールの宣言初期化だけを行うかを示す。
        :return: 次の文へ到達するスコープ。必ずreturn・raiseする場合はNone。
        """
        current = scope
        if any(symbol.type.kind == 'never' for symbol in current.values()):
            return None
        for node in body:
            if isinstance(node, (ast.Import, ast.ImportFrom)):
                self.importStatement(node, current, self.currentModule)
            elif isinstance(node, ast.ClassDef):
                continue
            elif isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
                if self.currentModule.stub:
                    continue
                if node not in self.symbolByNode:
                    self.declareBlock([node], current, self.currentModule, None)
                symbol = self.symbolByNode.get(node)
                if symbol is not None:
                    current[node.name] = symbol
                if symbol is not None and self.currentFunction is not None:
                    symbol.closure = current
                    self.initializeFunction(symbol)
            elif isinstance(node, ast.AnnAssign):
                symbol = current.get(node.target.id) if isinstance(node.target, ast.Name) else None
                if symbol is not None and symbol.kind == 'alias':
                    self.resolveAlias(symbol)
                    continue
                annotation = self.annotation(node.annotation, current)
                if node.value is not None:
                    value = self.expression(node.value, current, annotation)
                    self.assign(node.target, value, current, annotation)
                else:
                    self.assign(node.target, annotation, current, annotation)
            elif isinstance(node, ast.Assign):
                expected = None
                if len(node.targets) == 1:
                    target = node.targets[0]
                    if isinstance(target, ast.Name) and target.id in current and current[target.id].declared:
                        expected = current[target.id].annotationType
                    elif isinstance(target, ast.Attribute):
                        member = self.attributeSymbol(target, current)
                        expected = member.type if member is not None and member.declared else None
                value = self.expression(node.value, current, expected)
                for target in node.targets:
                    self.assign(target, value, current)
                    if isinstance(target, ast.Name) and isinstance(node.value, ast.Call) and ast.unparse(node.value.func) in {'isinstance', 'builtins.isinstance'} and not any(isinstance(item, ast.Name) and item.id == target.id for item in ast.walk(node.value)):
                        current[target.id].predicate = node.value
            elif isinstance(node, ast.AugAssign):
                left = self.expression(node.target, current)
                right = self.expression(node.value, current)
                synthetic = ast.BinOp(left=node.target, op=node.op, right=node.value)
                ast.copy_location(synthetic, node)
                self.assign(node.target, self.binaryType(left, right, synthetic), current)
            elif isinstance(node, ast.If):
                self.expression(node.test, current)
                left = self.statements(node.body, self.narrow(node.test, current, True), declarationsOnly)
                right = self.statements(node.orelse, self.narrow(node.test, current, False), declarationsOnly)
                if left is None and right is None:
                    return None
                if left is None:
                    current = right
                elif right is None:
                    current = left
                else:
                    current = self.mergeScopes(left, right)
            elif declarationsOnly:
                continue
            elif isinstance(node, (ast.For, ast.AsyncFor)):
                value = self.expression(node.iter, current)
                local = dict(current)
                self.assign(node.target, self.elementType(value), local)
                after = self.statements(node.body, local)
                current = self.mergeScopes(current, after or local)
                current = self.statements(node.orelse, current) or current
            elif isinstance(node, ast.While):
                self.expression(node.test, current)
                local = self.narrow(node.test, current, True)
                after = self.statements(node.body, local)
                current = self.mergeScopes(current, after or local)
                current = self.statements(node.orelse, current) or current
                if isinstance(node.test, ast.Constant) and node.test.value is True and not self.breaksLoop(node.body):
                    return None
            elif isinstance(node, (ast.With, ast.AsyncWith)):
                for item in node.items:
                    contextType = self.expression(item.context_expr, current)
                    enter = self.member(contextType.symbol, '__enter__') if contextType.symbol is not None else None
                    if item.optional_vars is not None:
                        self.assign(item.optional_vars, enter.returns if enter is not None else contextType, current)
                current = self.statements(node.body, current) or current
            elif isinstance(node, ast.Try):
                paths = []
                success = self.statements(node.body, dict(current))
                if success is not None:
                    paths.append(self.statements(node.orelse, success) or success)
                for handler in node.handlers:
                    local = dict(current)
                    if isinstance(handler.type, ast.Tuple):
                        exceptionType = unionType([self.annotation(item, local) for item in handler.type.elts])
                    else:
                        exceptionType = self.annotation(handler.type, local) if handler.type is not None else self.builtins['BaseException'].type.arguments[0]
                    if handler.name:
                        local[handler.name] = StaticSymbol(handler.name, 'variable', exceptionType, node=handler, module=self.currentModule)
                    result = self.statements(handler.body, local)
                    if result is not None:
                        paths.append(result)
                if not paths:
                    self.statements(node.finalbody, dict(current))
                    return None
                current = paths[0]
                for path in paths[1:]:
                    current = self.mergeScopes(current, path)
                current = self.statements(node.finalbody, current)
                if current is None:
                    return None
            elif isinstance(node, ast.Return):
                expected = self.currentFunction.returns if self.currentFunction is not None else None
                self.returnValue(node, self.expression(node.value, current, expected))
                return None
            elif isinstance(node, ast.Raise):
                if node.exc is not None:
                    self.expression(node.exc, current)
                if node.cause is not None:
                    self.expression(node.cause, current)
                return None
            elif isinstance(node, ast.Assert):
                self.expression(node.test, current)
                if node.msg is not None:
                    self.expression(node.msg, current)
                current = self.narrow(node.test, current, True)
            elif isinstance(node, ast.Expr):
                if self.expression(node.value, current).kind == 'never':
                    return None
            elif isinstance(node, ast.Delete):
                for target in node.targets:
                    self.expression(target, current)
            elif isinstance(node, (ast.Global, ast.Nonlocal)):
                for name in node.names:
                    symbol = self.currentModule.symbols.get(name)
                    if symbol is not None:
                        current[name] = symbol
            elif isinstance(node, (ast.Break, ast.Continue)):
                return None
            elif isinstance(node, ast.Pass):
                continue
            else:
                self.fail(node, '未対応の文です: ' + type(node).__name__)
        return current

    def breaksLoop(self, body: list[ast.stmt]) -> bool:
        """入れ子のループ・関数を除き、現在のループを抜けるbreakを探す。

        :param body: ループ本体の文列。
        :return: 現在のループに属するbreakがある場合はTrue。
        """
        pending: list[ast.AST] = list(body)
        while pending:
            node = pending.pop()
            if isinstance(node, ast.Break):
                return True
            if not isinstance(node, (ast.For, ast.AsyncFor, ast.While, ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
                pending.extend(ast.iter_child_nodes(node))
        return False

    def mergeScopes(self, left: dict[str, StaticSymbol], right: dict[str, StaticSymbol]) -> dict[str, StaticSymbol]:
        """分岐の型を統合し、分岐固有の絞込みを外へ漏らさない。

        :param left: 一方の分岐の名前空間。
        :param right: 他方の分岐の名前空間。
        :return: 両方の結果を反映した名前空間。
        """
        result = dict(left)
        for name in list(result):
            if name not in right and ('.' in name or '[' in name):
                del result[name]
        for name, symbol in right.items():
            previous = result.get(name)
            if previous is None:
                if '.' not in name and '[' not in name:
                    result[name] = symbol
            elif previous is not symbol and previous.kind == symbol.kind == 'variable':
                result[name] = replace(previous, type=unionType([previous.type, symbol.type]))
        return result

    def inferFunction(self, function: StaticSymbol) -> None:
        """関数本体を宣言元のスコープで解析する。

        :param function: 解析する関数。
        """
        if function.stub or function.module is None or not isinstance(function.node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            return
        previousModule = self.currentModule
        previousFunction = self.currentFunction
        self.currentModule = function.module
        self.currentFunction = function
        function.locals = {parameter.name: function.locals[parameter.name] for parameter in function.parameters}
        declarations = {}
        self.declareBlock(function.node.body, declarations, function.module, None)
        scope = {**function.closure, **declarations,
                 **{parameter.name: function.locals[parameter.name] for parameter in function.parameters}}
        after = self.statements(function.node.body, scope)
        if after is not None:
            self.returnValue(function.node, StaticType('none'))
        captured = {**scope, **function.locals}
        for nested in self.functions:
            if nested.parentFunction is function:
                nested.closure = captured
        self.currentModule = previousModule
        self.currentFunction = previousFunction

    def fingerprint(self) -> tuple[object, ...]:
        """型推論の収束を宣言と局所変数の型で判定する。

        :return: 現在の型情報を表す比較可能な値。
        """
        symbols = [symbol for module in self.modules.values() for symbol in module.symbols.values()]
        symbols.extend(member for owner in self.classes.values() for member in owner.members.values())
        return (len(self.modules), tuple((symbol.qualifiedName or symbol.name, typeKey(symbol.type)) for symbol in symbols),
                tuple((function.qualifiedName, typeKey(function.returns),
                       tuple((name, typeKey(symbol.type)) for name, symbol in function.locals.items())) for function in self.functions))

    def resolve(self) -> PythonAnalysis:
        """全モジュールを収束させ、既存API形式の解析結果へ変換する。

        :return: 参照・型・関数・変数・診断を持つPythonAnalysis。
        """
        for iteration in range(64):
            previous = self.fingerprint()
            self.initializeDeclarations()
            for module in list(self.modules.values()):
                self.currentModule = module
                self.currentFunction = None
                if not module.stub:
                    self.moduleStatements(module)
            for function in self.functions:
                self.inferFunction(function)
            if previous == self.fingerprint():
                break
        else:
            self.checking = True
            self.fail(self.root.tree, '型推論が収束しませんでした', self.root)
        self.checking = True
        self.initializeDeclarations()
        for module in list(self.modules.values()):
            self.currentModule = module
            self.currentFunction = None
            if not module.stub:
                self.moduleStatements(module)
        for function in self.functions:
            self.inferFunction(function)
        self.currentModule = self.root
        self.currentFunction = None
        return self.result()

    def result(self) -> PythonAnalysis:
        """構造型の結果を既存のPythonAnalysisへ詰め替える。

        :return: 元の構文木・位置と対応する解析結果。
        """
        from .kernel import PythonKernelAnalysis
        from .semantic import PythonAnalysis, PythonDiagnostic, PythonFunction, PythonVariable, _PythonBindingSource

        globals = {}
        functions = {}
        for name, symbol in self.root.symbols.items():
            if symbol.kind in {'variable', 'typevar', 'alias'}:
                declaration = self.root.syntax.pythonNodes.get(symbol.node, self.root.syntax)
                globals[name] = PythonVariable(name=name, scope='global', slot=-1,
                                               declaration=declaration, type=symbol.type)
                if hasUnknown(symbol.type) and symbol.node is not None:
                    self.fail(symbol.node, '変数の型を推論できません: ' + name, self.root)
        for symbol in self.functions:
            if symbol.module is not self.root:
                continue
            node = self.root.syntax.pythonNodes.get(symbol.node)
            if not isinstance(node, Fn):
                continue
            assert symbol.node is not None, '関数の対応表には元の構文が必要です'
            variables = {}
            for name, local in symbol.locals.items():
                if '.' in name:
                    continue
                declaration = self.root.syntax.pythonNodes.get(local.node, node)
                variables[name] = PythonVariable(name=name, scope='local', slot=-1,
                                                 declaration=declaration, type=local.type)
                if hasUnknown(local.type) and local.node is not None:
                    self.fail(local.node, '変数の型を推論できません: ' + symbol.qualifiedName + '.' + name, self.root)
            functions[symbol.qualifiedName] = PythonFunction(name=symbol.qualifiedName, node=node,
                parameters=[variables[item.name] for item in symbol.parameters if item.name in variables],
                variables=variables, globalNames=set(), type=symbol.returns)
            if hasUnknown(symbol.returns):
                self.fail(symbol.node, '戻り値型を推論できません: ' + symbol.qualifiedName, self.root)
        diagnostics = []
        for module, node, message in self.diagnostics:
            custom = module.syntax.pythonNodes.get(node)
            if custom is None:
                custom = RefVar('<diagnostic>')
                lines = (module.syntax.source or '').splitlines(keepends=True)
                row = getattr(node, 'lineno', 1)
                column = getattr(node, 'col_offset', 0)
                prefix = ''.join(lines[:row - 1])
                line = lines[row - 1].encode('utf-8')[:column].decode('utf-8') if row <= len(lines) else ''
                custom.charPos = len((prefix + line).encode('utf-16-le')) // 2
            diagnostics.append(PythonDiagnostic(charPos=custom.charPos, message=message, node=custom, sourcePath=module.path))
        diagnostics.sort(key=lambda item: (str(item.sourcePath or ''), item.charPos))
        return PythonAnalysis(target=self.options.target or 'cpu', module=self.root.syntax, api=self.api,
            kernelAnalysis=PythonKernelAnalysis(kernels={}, helpers={}, types={}, locals={}, calls={}),
            kernelLaunches={}, numpyCalls={}, arrayOperations={}, moduleCalls={}, diagnostics=diagnostics,
            globals=globals, functions=functions,
            references={node: _PythonBindingSource(kind='source', definition=symbol) for node, symbol in self.references.items()},
            types={node: type for node, type in self.types.items() if not hasUnknown(type)}, calls={}, fields={})
