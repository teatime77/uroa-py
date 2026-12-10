"""自作Python専用のabc宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import TypeVar
T = TypeVar("T")
class ABC:
    """ABCの属性と継承関係を表す解析専用の宣言。"""
def abstractmethod(function: T) -> T:
    """abstractmethodの入出力を宣言する。

    :param function: functionとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...

