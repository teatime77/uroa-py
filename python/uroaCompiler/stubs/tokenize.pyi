"""自作Python専用のtokenize宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import Callable, Iterator
ENCODING: int
ENDMARKER: int
NL: int
NEWLINE: int
COMMENT: int
NAME: int
NUMBER: int
STRING: int
INDENT: int
DEDENT: int
OP: int
ERRORTOKEN: int
class TokenInfo:
    """TokenInfoの属性と継承関係を表す解析専用の宣言。"""
    type: int
    string: str
    start: tuple[int, int]
    end: tuple[int, int]
    line: str
class TokenError(Exception):
    """TokenErrorの属性と継承関係を表す解析専用の宣言。"""
    args: tuple[str, tuple[int, int]]
def generate_tokens(readline: Callable[[], str]) -> Iterator[TokenInfo]:
    """generate_tokensの入出力を宣言する。

    :param readline: readlineとして渡す値。
    :return: 宣言されたIterator[TokenInfo]型の結果。
    """
    ...

