"""自作Python専用のbuiltins宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import TypeVar, Callable, Iterable, Iterator
T = TypeVar("T")
K = TypeVar("K")
V = TypeVar("V")
class object:
    """objectの属性と継承関係を表す解析専用の宣言。"""
    def __init__(self) -> None:
        """object.__init__の入出力を宣言する。
        """
        ...
    def __str__(self) -> str:
        """object.__str__の入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...
    def __repr__(self) -> str:
        """object.__repr__の入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...
class int(object):
    """intの属性と継承関係を表す解析専用の宣言。"""
class float(object):
    """floatの属性と継承関係を表す解析専用の宣言。"""
class bool(int):
    """boolの属性と継承関係を表す解析専用の宣言。"""
class str(object):
    """strの属性と継承関係を表す解析専用の宣言。"""
    def split(self, sep: str | None = None, maxsplit: int = -1) -> list[str]:
        """str.splitの入出力を宣言する。

        :param sep: sepとして渡す値。
        :param maxsplit: maxsplitとして渡す値。
        :return: 宣言されたlist[str]型の結果。
        """
        ...
    def splitlines(self, keepends: bool = False) -> list[str]:
        """str.splitlinesの入出力を宣言する。

        :param keepends: keependsとして渡す値。
        :return: 宣言されたlist[str]型の結果。
        """
        ...
    def join(self, values: Iterable[str]) -> str:
        """str.joinの入出力を宣言する。

        :param values: valuesとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def replace(self, old: str, new: str, count: int = -1) -> str:
        """str.replaceの入出力を宣言する。

        :param old: oldとして渡す値。
        :param new: newとして渡す値。
        :param count: countとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def startswith(self, prefix: str | tuple[str, ...], start: int = 0, end: int | None = None) -> bool:
        """str.startswithの入出力を宣言する。

        :param prefix: prefixとして渡す値。
        :param start: startとして渡す値。
        :param end: endとして渡す値。
        :return: 宣言されたbool型の結果。
        """
        ...
    def endswith(self, suffix: str | tuple[str, ...], start: int = 0, end: int | None = None) -> bool:
        """str.endswithの入出力を宣言する。

        :param suffix: suffixとして渡す値。
        :param start: startとして渡す値。
        :param end: endとして渡す値。
        :return: 宣言されたbool型の結果。
        """
        ...
    def strip(self, chars: str | None = None) -> str:
        """str.stripの入出力を宣言する。

        :param chars: charsとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def lstrip(self, chars: str | None = None) -> str:
        """str.lstripの入出力を宣言する。

        :param chars: charsとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def rstrip(self, chars: str | None = None) -> str:
        """str.rstripの入出力を宣言する。

        :param chars: charsとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def encode(self, encoding: str = 'utf-8', errors: str = 'strict') -> bytes:
        """str.encodeの入出力を宣言する。

        :param encoding: encodingとして渡す値。
        :param errors: errorsとして渡す値。
        :return: 宣言されたbytes型の結果。
        """
        ...
    def isidentifier(self) -> bool:
        """str.isidentifierの入出力を宣言する。

        :return: 宣言されたbool型の結果。
        """
        ...
    def isdigit(self) -> bool:
        """str.isdigitの入出力を宣言する。

        :return: 宣言されたbool型の結果。
        """
        ...
    def isascii(self) -> bool:
        """str.isasciiの入出力を宣言する。

        :return: 宣言されたbool型の結果。
        """
        ...
    def lower(self) -> str:
        """str.lowerの入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...
    def upper(self) -> str:
        """str.upperの入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...
    def find(self, sub: str, start: int = 0, end: int | None = None) -> int:
        """str.findの入出力を宣言する。

        :param sub: subとして渡す値。
        :param start: startとして渡す値。
        :param end: endとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def rfind(self, sub: str, start: int = 0, end: int | None = None) -> int:
        """str.rfindの入出力を宣言する。

        :param sub: subとして渡す値。
        :param start: startとして渡す値。
        :param end: endとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def format(self, *args: object, **kwargs: object) -> str:
        """str.formatの入出力を宣言する。

        :param args: argsとして渡す値。
        :param kwargs: kwargsとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def isalnum(self) -> bool:
        """文字列が英数字だけで構成されるかを宣言する。

        :return: 空でなく全ての文字が英数字ならTrue。
        """
        ...
    def index(self, sub: str, start: int = 0, end: int | None = None) -> int:
        """指定範囲内の部分文字列の先頭位置を宣言する。

        :param sub: 探す部分文字列。
        :param start: 検索を始める位置。
        :param end: 検索を終える位置。Noneなら末尾まで。
        :return: 最初に一致した位置。
        :raises ValueError: 部分文字列が見つからない場合。
        """
        ...

class bytes(object):
    """bytesの属性と継承関係を表す解析専用の宣言。"""
    def decode(self, encoding: str = 'utf-8', errors: str = 'strict') -> str:
        """bytes.decodeの入出力を宣言する。

        :param encoding: encodingとして渡す値。
        :param errors: errorsとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
class list(object):
    """listの属性と継承関係を表す解析専用の宣言。"""
    def append(self: list[T], value: T) -> None:
        """list.appendの入出力を宣言する。

        :param value: valueとして渡す値。
        """
        ...
    def extend(self: list[T], values: Iterable[T]) -> None:
        """list.extendの入出力を宣言する。

        :param values: valuesとして渡す値。
        """
        ...
    def pop(self: list[T], index: int = -1) -> T:
        """list.popの入出力を宣言する。

        :param index: indexとして渡す値。
        :return: 宣言されたT型の結果。
        """
        ...
    def insert(self: list[T], index: int, value: T) -> None:
        """list.insertの入出力を宣言する。

        :param index: indexとして渡す値。
        :param value: valueとして渡す値。
        """
        ...
    def clear(self: list[T]) -> None:
        """list.clearの入出力を宣言する。
        """
        ...
    def copy(self: list[T]) -> list[T]:
        """list.copyの入出力を宣言する。

        :return: 宣言されたlist[T]型の結果。
        """
        ...
    def index(self: list[T], value: T) -> int:
        """list.indexの入出力を宣言する。

        :param value: valueとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def count(self: list[T], value: T) -> int:
        """list.countの入出力を宣言する。

        :param value: valueとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def remove(self: list[T], value: T) -> None:
        """list.removeの入出力を宣言する。

        :param value: valueとして渡す値。
        """
        ...
    def reverse(self: list[T]) -> None:
        """list.reverseの入出力を宣言する。
        """
        ...
    def sort(self: list[T], *, key: Callable[[T], object] | None = None, reverse: bool = False) -> None:
        """list.sortの入出力を宣言する。

        :param key: keyとして渡す値。
        :param reverse: reverseとして渡す値。
        """
        ...
class tuple(object):
    """tupleの属性と継承関係を表す解析専用の宣言。"""
    def index(self: tuple[T, ...], value: T) -> int:
        """tuple.indexの入出力を宣言する。

        :param value: valueとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def count(self: tuple[T, ...], value: T) -> int:
        """tuple.countの入出力を宣言する。

        :param value: valueとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
class dict(object):
    """dictの属性と継承関係を表す解析専用の宣言。"""
    def get(self: dict[K, V], key: K, default: V | None = None) -> V | None:
        """dict.getの入出力を宣言する。

        :param key: keyとして渡す値。
        :param default: defaultとして渡す値。
        :return: 宣言されたV | None型の結果。
        """
        ...
    def items(self: dict[K, V]) -> Iterator[tuple[K, V]]:
        """dict.itemsの入出力を宣言する。

        :return: 宣言されたIterator[tuple[K, V]]型の結果。
        """
        ...
    def keys(self: dict[K, V]) -> Iterator[K]:
        """dict.keysの入出力を宣言する。

        :return: 宣言されたIterator[K]型の結果。
        """
        ...
    def values(self: dict[K, V]) -> Iterator[V]:
        """dict.valuesの入出力を宣言する。

        :return: 宣言されたIterator[V]型の結果。
        """
        ...
    def setdefault(self: dict[K, V], key: K, default: V | None = None) -> V | None:
        """dict.setdefaultの入出力を宣言する。

        :param key: keyとして渡す値。
        :param default: defaultとして渡す値。
        :return: 宣言されたV | None型の結果。
        """
        ...
    def update(self: dict[K, V], other: dict[K, V]) -> None:
        """dict.updateの入出力を宣言する。

        :param other: otherとして渡す値。
        """
        ...
    def pop(self: dict[K, V], key: K, default: V = ...) -> V:
        """dict.popの入出力を宣言する。

        :param key: keyとして渡す値。
        :param default: defaultとして渡す値。
        :return: 宣言されたV型の結果。
        """
        ...
    def clear(self: dict[K, V]) -> None:
        """dict.clearの入出力を宣言する。
        """
        ...
    def copy(self: dict[K, V]) -> dict[K, V]:
        """dict.copyの入出力を宣言する。

        :return: 宣言されたdict[K, V]型の結果。
        """
        ...
class set(object):
    """setの属性と継承関係を表す解析専用の宣言。"""
    def add(self: set[T], value: T) -> None:
        """set.addの入出力を宣言する。

        :param value: valueとして渡す値。
        """
        ...
    def update(self: set[T], values: Iterable[T]) -> None:
        """set.updateの入出力を宣言する。

        :param values: valuesとして渡す値。
        """
        ...
    def discard(self: set[T], value: T) -> None:
        """set.discardの入出力を宣言する。

        :param value: valueとして渡す値。
        """
        ...
    def remove(self: set[T], value: T) -> None:
        """set.removeの入出力を宣言する。

        :param value: valueとして渡す値。
        """
        ...
    def clear(self: set[T]) -> None:
        """set.clearの入出力を宣言する。
        """
        ...
    def union(self: set[T], values: Iterable[T]) -> set[T]:
        """set.unionの入出力を宣言する。

        :param values: valuesとして渡す値。
        :return: 宣言されたset[T]型の結果。
        """
        ...
    def difference(self: set[T], values: Iterable[T]) -> set[T]:
        """set.differenceの入出力を宣言する。

        :param values: valuesとして渡す値。
        :return: 宣言されたset[T]型の結果。
        """
        ...
class frozenset(object):
    """変更できない集合を表す解析専用の宣言。"""
    def union(self: frozenset[T], values: Iterable[T]) -> frozenset[T]:
        """frozenset.unionの入出力を宣言する。

        :param values: valuesとして渡す値。
        :return: 宣言されたfrozenset[T]型の結果。
        """
        ...
    def difference(self: frozenset[T], values: Iterable[T]) -> frozenset[T]:
        """frozenset.differenceの入出力を宣言する。

        :param values: valuesとして渡す値。
        :return: 宣言されたfrozenset[T]型の結果。
        """
        ...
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

