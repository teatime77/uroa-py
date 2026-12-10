"""自作Python専用のcollections/abc宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import TypeVar
T = TypeVar("T")
class Callable:
    """Callableの属性と継承関係を表す解析専用の宣言。"""
class Iterable:
    """Iterableの属性と継承関係を表す解析専用の宣言。"""
class Iterator:
    """Iteratorの属性と継承関係を表す解析専用の宣言。"""
class Sequence:
    """Sequenceの属性と継承関係を表す解析専用の宣言。"""
class Mapping:
    """Mappingの属性と継承関係を表す解析専用の宣言。"""
class Set:
    """Setの属性と継承関係を表す解析専用の宣言。"""

