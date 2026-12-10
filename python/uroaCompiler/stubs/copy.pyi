"""自作Python専用のcopy宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import TypeVar
T = TypeVar("T")
def copy(value: T) -> T:
    """copyの入出力を宣言する。

    :param value: valueとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...
def deepcopy(value: T) -> T:
    """deepcopyの入出力を宣言する。

    :param value: valueとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...

