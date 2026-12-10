"""自作Python専用のenum宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

class Enum:
    """Enumの属性と継承関係を表す解析専用の宣言。"""
class IntEnum(int, Enum):
    """IntEnumの属性と継承関係を表す解析専用の宣言。"""

