"""自作Python専用のbuiltins宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import TypeVar, Callable, Iterable, Iterator
T = TypeVar("T")
class object:
    """objectの属性と継承関係を表す解析専用の宣言。"""
class int(object):
    """intの属性と継承関係を表す解析専用の宣言。"""
class float(object):
    """floatの属性と継承関係を表す解析専用の宣言。"""
class bool(int):
    """boolの属性と継承関係を表す解析専用の宣言。"""
class str(object):
    """strの属性と継承関係を表す解析専用の宣言。"""
class bytes(object):
    """bytesの属性と継承関係を表す解析専用の宣言。"""
class list(object):
    """listの属性と継承関係を表す解析専用の宣言。"""
class tuple(object):
    """tupleの属性と継承関係を表す解析専用の宣言。"""
class dict(object):
    """dictの属性と継承関係を表す解析専用の宣言。"""
class set(object):
    """setの属性と継承関係を表す解析専用の宣言。"""
class frozenset(object):
    """変更できない集合を表す解析専用の宣言。"""
class type(object):
    """typeの属性と継承関係を表す解析専用の宣言。"""
class BaseException(object):
    """BaseExceptionの属性と継承関係を表す解析専用の宣言。"""
    args: tuple[object, ...]
    def __init__(self, *args: object) -> None:
        """__init__の入出力を宣言する。

        :param args: argsとして渡す値。
        """
        ...
class Exception(BaseException):
    """Exceptionの属性と継承関係を表す解析専用の宣言。"""
class ValueError(Exception):
    """ValueErrorの属性と継承関係を表す解析専用の宣言。"""
class TypeError(Exception):
    """TypeErrorの属性と継承関係を表す解析専用の宣言。"""
class RuntimeError(Exception):
    """RuntimeErrorの属性と継承関係を表す解析専用の宣言。"""
class NotImplementedError(RuntimeError):
    """NotImplementedErrorの属性と継承関係を表す解析専用の宣言。"""
class OSError(Exception):
    """OSErrorの属性と継承関係を表す解析専用の宣言。"""
class FileNotFoundError(OSError):
    """FileNotFoundErrorの属性と継承関係を表す解析専用の宣言。"""
class SyntaxError(Exception):
    """SyntaxErrorの属性と継承関係を表す解析専用の宣言。"""
    lineno: int | None
    offset: int | None
    msg: str
class IndentationError(SyntaxError):
    """IndentationErrorの属性と継承関係を表す解析専用の宣言。"""
def len(value: object) -> int:
    """lenの入出力を宣言する。

    :param value: valueとして渡す値。
    :return: 宣言されたint型の結果。
    """
    ...
def range(*args: int) -> Iterable[int]:
    """rangeの入出力を宣言する。

    :param args: argsとして渡す値。
    :return: 宣言されたIterable[int]型の結果。
    """
    ...
def enumerate(values: Iterable[T], start: int = 0) -> Iterator[tuple[int, T]]:
    """enumerateの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param start: startとして渡す値。
    :return: 宣言されたIterator[tuple[int, T]]型の結果。
    """
    ...
def zip(*values: Iterable[object]) -> Iterator[tuple[object, ...]]:
    """zipの入出力を宣言する。

    :param values: valuesとして渡す値。
    :return: 宣言されたIterator[tuple[object, ...]]型の結果。
    """
    ...
def iter(values: Iterable[T]) -> Iterator[T]:
    """iterの入出力を宣言する。

    :param values: valuesとして渡す値。
    :return: 宣言されたIterator[T]型の結果。
    """
    ...
def next(values: Iterator[T], default: T = ...) -> T:
    """nextの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param default: defaultとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def sorted(values: Iterable[T], *, key: Callable[[T], object] = ..., reverse: bool = False) -> list[T]:
    """sortedの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param key: keyとして渡す値。
    :param reverse: reverseとして渡す値。
    :return: 宣言されたlist[T]型の結果。
    """
    ...
def reversed(values: Iterable[T]) -> Iterator[T]:
    """reversedの入出力を宣言する。

    :param values: valuesとして渡す値。
    :return: 宣言されたIterator[T]型の結果。
    """
    ...
def all(values: Iterable[object]) -> bool:
    """allの入出力を宣言する。

    :param values: valuesとして渡す値。
    :return: 宣言されたbool型の結果。
    """
    ...
def any(values: Iterable[object]) -> bool:
    """anyの入出力を宣言する。

    :param values: valuesとして渡す値。
    :return: 宣言されたbool型の結果。
    """
    ...
def isinstance(value: object, types: object) -> bool:
    """isinstanceの入出力を宣言する。

    :param value: valueとして渡す値。
    :param types: typesとして渡す値。
    :return: 宣言されたbool型の結果。
    """
    ...
def issubclass(value: object, types: object) -> bool:
    """issubclassの入出力を宣言する。

    :param value: valueとして渡す値。
    :param types: typesとして渡す値。
    :return: 宣言されたbool型の結果。
    """
    ...
def getattr(value: object, name: str, default: object = ...) -> object:
    """getattrの入出力を宣言する。

    :param value: valueとして渡す値。
    :param name: nameとして渡す値。
    :param default: defaultとして渡す値。
    :return: 宣言されたobject型の結果。
    """
    ...
def hasattr(value: object, name: str) -> bool:
    """hasattrの入出力を宣言する。

    :param value: valueとして渡す値。
    :param name: nameとして渡す値。
    :return: 宣言されたbool型の結果。
    """
    ...
def setattr(value: object, name: str, data: object) -> None:
    """setattrの入出力を宣言する。

    :param value: valueとして渡す値。
    :param name: nameとして渡す値。
    :param data: dataとして渡す値。
    """
    ...
def delattr(value: object, name: str) -> None:
    """delattrの入出力を宣言する。

    :param value: valueとして渡す値。
    :param name: nameとして渡す値。
    """
    ...
def repr(value: object) -> str:
    """reprの入出力を宣言する。

    :param value: valueとして渡す値。
    :return: 宣言されたstr型の結果。
    """
    ...
def id(value: object) -> int:
    """idの入出力を宣言する。

    :param value: valueとして渡す値。
    :return: 宣言されたint型の結果。
    """
    ...
def min(*values: T, default: T = ..., key: Callable[[T], object] = ...) -> T:
    """minの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param default: defaultとして渡す値。
    :param key: keyとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def max(*values: T, default: T = ..., key: Callable[[T], object] = ...) -> T:
    """maxの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param default: defaultとして渡す値。
    :param key: keyとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def sum(values: Iterable[T], start: int = 0) -> T:
    """sumの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param start: startとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def abs(value: T) -> T:
    """absの入出力を宣言する。

    :param value: valueとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def round(value: float, digits: int = 0) -> float:
    """roundの入出力を宣言する。

    :param value: valueとして渡す値。
    :param digits: digitsとして渡す値。
    :return: 宣言されたfloat型の結果。
    """
    ...
def super() -> object:
    """superの入出力を宣言する。

    :return: 宣言されたobject型の結果。
    """
    ...
def print(*values: object, sep: str = ' ', end: str = '\n') -> None:
    """printの入出力を宣言する。

    :param values: valuesとして渡す値。
    :param sep: sepとして渡す値。
    :param end: endとして渡す値。
    """
    ...
def staticmethod(function: T) -> T:
    """staticmethodの入出力を宣言する。

    :param function: functionとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def classmethod(function: T) -> T:
    """classmethodの入出力を宣言する。

    :param function: functionとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def property(function: T) -> T:
    """propertyの入出力を宣言する。

    :param function: functionとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...

def ord(value: str) -> int:
    """1文字のUnicodeコードポイントを取得する。

    :param value: 1文字の文字列。
    :return: Unicodeコードポイントの整数値。
    """
    ...

