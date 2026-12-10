"""自作Python専用のtoken宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

FSTRING_START: int
FSTRING_MIDDLE: int
FSTRING_END: int

