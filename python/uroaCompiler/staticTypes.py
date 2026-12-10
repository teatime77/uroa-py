"""CPythonで記述したソースを静的に解析する型と宣言の情報。

unknownは推論待ちの型であり、任意の操作を許可するAnyではない。
空のコレクションの要素型はneverから始め、書込みと呼出し先の制約で確定する。
コンテナーの未定要素型と関数の未定戻り値は、同じ型セルを参照して収束させる。
"""
from __future__ import annotations

import ast
from dataclasses import dataclass, field
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from .sourceSemantic import SourceModule


@dataclass(eq=False)
class StaticType:
    """値・クラス・関数・型変数・Union・ジェネリックの静的な型。"""
    kind: str
    name: str = ''
    arguments: tuple[StaticType, ...] = ()
    symbol: StaticSymbol | None = None
    value: object = None
    inferred: bool = False  # 注釈を持たないコンテナー。書込みで要素型を統合する。

    @property
    def classId(self) -> int:
        """既存の解析結果から参照できるクラスIDを返す。

        :return: インスタンス型のクラスID。クラスがない場合は予約値0。
        """
        return self.symbol.classId if self.kind == 'object' and self.symbol is not None else 0

    def toString(self, depth: int = 0) -> str:
        """引数を含む型の表示名を返す。

        :param depth: 循環するコンテナー型の表示を打ち切るための深さ。
        :return: Union・コンテナー・型変数を区別した型名。
        """
        if depth > 12:
            return self.name or self.kind
        if self.kind == 'union':
            return ' | '.join(item.toString(depth + 1) for item in self.arguments)
        if self.kind == 'literal':
            return 'Literal[' + repr(self.value) + ']'
        if self.kind == 'object' and self.symbol is not None:
            name = self.symbol.qualifiedName
        else:
            name = self.name or self.kind
        return name + ('[' + ', '.join(item.toString(depth + 1) for item in self.arguments) + ']' if self.arguments else '')


@dataclass(eq=False)
class StaticParameter:
    """型・既定値・位置指定の制約を持つ仮引数。"""
    name: str
    type: StaticType
    kind: str = 'positional'
    default: ast.expr | None = None


@dataclass(eq=False)
class StaticSymbol:
    """ソース内の名前と、その宣言・型・所属スコープ。"""
    name: str
    kind: str
    type: StaticType
    qualifiedName: str = ''
    node: ast.AST | None = None
    members: dict[str, StaticSymbol] = field(default_factory=dict)
    parameters: list[StaticParameter] = field(default_factory=list)
    returns: StaticType = field(default_factory=lambda: StaticType('unknown'))
    bases: list[StaticSymbol] = field(default_factory=list)
    locals: dict[str, StaticSymbol] = field(default_factory=dict)
    closure: dict[str, StaticSymbol] = field(default_factory=dict)
    module: SourceModule | None = None
    owner: StaticSymbol | None = None
    parentFunction: StaticSymbol | None = None  # 入れ子関数の字句上の親。クラスの所有者とは区別する。
    declared: bool = False
    annotationType: StaticType | None = None  # 代入を制約する宣言型。typeは現在の経路での値の型。
    predicate: ast.expr | None = None  # bool変数に保存した型判定。参照先の再代入時に無効にする。
    classId: int = 0
    methodKind: str = 'instance'
    stub: bool = False
    aliasNode: ast.expr | None = None
    overloads: list[StaticSymbol] = field(default_factory=list)


def typeKey(type: StaticType, depth: int = 0) -> tuple[object, ...]:
    """循環する宣言を展開せずに型を比較するキーを作る。

    :param type: 比較する型。
    :param depth: コンテナーの展開深さ。
    :return: 型の種類・宣言・引数に対応する比較キー。
    """
    if depth > 12:
        return (type.kind, type.name)
    symbol = type.symbol.qualifiedName if type.symbol is not None else ''
    literal = repr(type.value) if type.kind == 'literal' else ''
    return (type.kind, type.name, symbol, literal, tuple(typeKey(item, depth + 1) for item in type.arguments))


def unionType(types: list[StaticType] | tuple[StaticType, ...]) -> StaticType:
    """重複とneverを除き、分岐結果のUnionを作る。

    :param types: 統合する型の一覧。
    :return: 空ならnever、単一ならその型、それ以外はUnion。
    """
    items = []
    seen = set()
    for type in types:
        candidates = type.arguments if type.kind == 'union' else (type,)
        for candidate in candidates:
            key = typeKey(candidate)
            if candidate.kind != 'never' and key not in seen:
                seen.add(key)
                items.append(candidate)
    if not items:
        return StaticType('never')
    return items[0] if len(items) == 1 else StaticType('union', arguments=tuple(items))


def plainType(type: StaticType) -> StaticType:
    """値のリテラルを通常の値型へ広げる。

    :param type: リテラルまたは通常の型。
    :return: リテラルの場合は基底型、それ以外は元の型。
    """
    return type.arguments[0] if type.kind == 'literal' else type


def hasUnknown(type: StaticType, seen: set[int] | None = None) -> bool:
    """循環を展開せず、型引数に残った未定型も調べる。

    :param type: 確定状態を調べる型。
    :param seen: 既に調べた型セルの識別子。
    :return: この型または型引数にunknownが残る場合はTrue。
    """
    seen = set() if seen is None else seen
    if id(type) in seen:
        return False
    seen.add(id(type))
    return type.kind == 'unknown' or any(hasUnknown(item, seen) for item in type.arguments)
