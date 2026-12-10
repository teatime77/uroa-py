"""自作Python専用のjson宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

def loads(text: str) -> object:
    """loadsの入出力を宣言する。

    :param text: textとして渡す値。
    :return: 宣言されたobject型の結果。
    """
    ...
def dumps(value: object, *, ensure_ascii: bool = True, indent: int | None = None) -> str:
    """dumpsの入出力を宣言する。

    :param value: valueとして渡す値。
    :param ensure_ascii: ensure_asciiとして渡す値。
    :param indent: indentとして渡す値。
    :return: 宣言されたstr型の結果。
    """
    ...

