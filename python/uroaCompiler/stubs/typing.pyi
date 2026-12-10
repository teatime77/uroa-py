"""自作Python専用のtyping宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

T = TypeVar("T")
TYPE_CHECKING: bool
TypeAlias: object
Any: object
NoReturn: object
Never: object
class Protocol:
    """Protocolの属性と継承関係を表す解析専用の宣言。"""
class Generic:
    """Genericの属性と継承関係を表す解析専用の宣言。"""
class Literal:
    """Literalの属性と継承関係を表す解析専用の宣言。"""
class Callable:
    """Callableの属性と継承関係を表す解析専用の宣言。"""
class Mapping:
    """Mappingの属性と継承関係を表す解析専用の宣言。"""
class Sequence:
    """Sequenceの属性と継承関係を表す解析専用の宣言。"""
class Iterable:
    """Iterableの属性と継承関係を表す解析専用の宣言。"""
class Iterator:
    """Iteratorの属性と継承関係を表す解析専用の宣言。"""
class ClassVar:
    """ClassVarの属性と継承関係を表す解析専用の宣言。"""
class Final:
    """Finalの属性と継承関係を表す解析専用の宣言。"""
class Annotated:
    """Annotatedの属性と継承関係を表す解析専用の宣言。"""
def TypeVar(name: str, *, bound: object = ...) -> object:
    """TypeVarの入出力を宣言する。

    :param name: nameとして渡す値。
    :param bound: boundとして渡す値。
    :return: 宣言されたobject型の結果。
    """
    ...
def cast(type: object, value: object) -> object:
    """castの入出力を宣言する。

    :param type: typeとして渡す値。
    :param value: valueとして渡す値。
    :return: 宣言されたobject型の結果。
    """
    ...
def overload(function: T) -> T:
    """overloadの入出力を宣言する。

    :param function: functionとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...

