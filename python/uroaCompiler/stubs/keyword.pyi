"""自作Python専用のkeyword宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

def iskeyword(name: str) -> bool:
    """iskeywordの入出力を宣言する。

    :param name: nameとして渡す値。
    :return: 宣言されたbool型の結果。
    """
    ...

