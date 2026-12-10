"""自作Python専用のio宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

class StringIO:
    """StringIOの属性と継承関係を表す解析専用の宣言。"""
    def __init__(self, text: str = '') -> None:
        """__init__の入出力を宣言する。

        :param text: textとして渡す値。
        """
        ...
    def readline(self) -> str:
        """readlineの入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...
    def read(self) -> str:
        """readの入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...
    def getvalue(self) -> str:
        """getvalueの入出力を宣言する。

        :return: 宣言されたstr型の結果。
        """
        ...

