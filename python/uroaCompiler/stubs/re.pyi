"""自作Python専用のre宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

class Match:
    """Matchの属性と継承関係を表す解析専用の宣言。"""
    def __getitem__(self, group: int | str) -> str:
        """__getitem__の入出力を宣言する。

        :param group: groupとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def group(self, group: int | str = 0) -> str:
        """groupの入出力を宣言する。

        :param group: groupとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def groups(self) -> tuple[str, ...]:
        """groupsの入出力を宣言する。

        :return: 宣言されたtuple[str, ...]型の結果。
        """
        ...
    def start(self, group: int = 0) -> int:
        """startの入出力を宣言する。

        :param group: groupとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def end(self, group: int = 0) -> int:
        """endの入出力を宣言する。

        :param group: groupとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
class Pattern:
    """Patternの属性と継承関係を表す解析専用の宣言。"""
    def match(self, text: str, pos: int = 0) -> Match | None:
        """matchの入出力を宣言する。

        :param text: textとして渡す値。
        :param pos: 照合を開始する文字位置。
        :return: 宣言されたMatch | None型の結果。
        """
        ...
    def fullmatch(self, text: str) -> Match | None:
        """fullmatchの入出力を宣言する。

        :param text: textとして渡す値。
        :return: 宣言されたMatch | None型の結果。
        """
        ...
    def search(self, text: str) -> Match | None:
        """searchの入出力を宣言する。

        :param text: textとして渡す値。
        :return: 宣言されたMatch | None型の結果。
        """
        ...
def match(pattern: str, text: str, flags: int = 0) -> Match | None:
    """matchの入出力を宣言する。

    :param pattern: patternとして渡す値。
    :param text: textとして渡す値。
    :param flags: flagsとして渡す値。
    :return: 宣言されたMatch | None型の結果。
    """
    ...
def fullmatch(pattern: str, text: str, flags: int = 0) -> Match | None:
    """fullmatchの入出力を宣言する。

    :param pattern: patternとして渡す値。
    :param text: textとして渡す値。
    :param flags: flagsとして渡す値。
    :return: 宣言されたMatch | None型の結果。
    """
    ...
def search(pattern: str, text: str, flags: int = 0) -> Match | None:
    """searchの入出力を宣言する。

    :param pattern: patternとして渡す値。
    :param text: textとして渡す値。
    :param flags: flagsとして渡す値。
    :return: 宣言されたMatch | None型の結果。
    """
    ...
def compile(pattern: str, flags: int = 0) -> Pattern:
    """compileの入出力を宣言する。

    :param pattern: patternとして渡す値。
    :param flags: flagsとして渡す値。
    :return: 宣言されたPattern型の結果。
    """
    ...
def sub(pattern: str, replacement: str, text: str) -> str:
    """subの入出力を宣言する。

    :param pattern: patternとして渡す値。
    :param replacement: replacementとして渡す値。
    :param text: textとして渡す値。
    :return: 宣言されたstr型の結果。
    """
    ...

