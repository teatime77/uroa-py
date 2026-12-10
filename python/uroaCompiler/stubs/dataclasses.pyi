"""自作Python専用のdataclasses宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import TypeVar, Callable
T = TypeVar("T")
def dataclass(cls: T = ..., *, init: bool = True, repr: bool = True, eq: bool = True, order: bool = False, unsafe_hash: bool = False, frozen: bool = False, kw_only: bool = False) -> T:
    """dataclassの入出力を宣言する。

    :param cls: データクラスとして扱うクラス。
    :param init: initとして渡す値。
    :param repr: reprとして渡す値。
    :param eq: eqとして渡す値。
    :param order: orderとして渡す値。
    :param unsafe_hash: unsafe_hashとして渡す値。
    :param frozen: frozenとして渡す値。
    :param kw_only: kw_onlyとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def field(*, default: T = ..., default_factory: Callable[[], T] = ..., init: bool = True, repr: bool = True, compare: bool = True) -> T:
    """fieldの入出力を宣言する。

    :param default: defaultとして渡す値。
    :param default_factory: default_factoryとして渡す値。
    :param init: initとして渡す値。
    :param repr: reprとして渡す値。
    :param compare: compareとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def replace(obj: T, **changes: object) -> T:
    """replaceの入出力を宣言する。

    :param obj: objとして渡す値。
    :param changes: changesとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...

