"""自作Python専用のpathlib宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import Iterator
class Path:
    """Pathの属性と継承関係を表す解析専用の宣言。"""
    name: str
    stem: str
    suffix: str
    parent: Path
    parents: tuple[Path, ...]
    parts: tuple[str, ...]
    def __init__(self, *parts: str | Path) -> None:
        """__init__の入出力を宣言する。

        :param parts: partsとして渡す値。
        """
        ...
    @classmethod
    def cwd(cls) -> Path:
        """cwdの入出力を宣言する。

        :return: 宣言されたPath型の結果。
        """
        ...
    def resolve(self) -> Path:
        """resolveの入出力を宣言する。

        :return: 宣言されたPath型の結果。
        """
        ...
    def read_text(self, encoding: str = 'utf-8') -> str:
        """read_textの入出力を宣言する。

        :param encoding: encodingとして渡す値。
        :return: 宣言されたstr型の結果。
        """
        ...
    def write_text(self, text: str, encoding: str = 'utf-8') -> int:
        """write_textの入出力を宣言する。

        :param text: textとして渡す値。
        :param encoding: encodingとして渡す値。
        :return: 宣言されたint型の結果。
        """
        ...
    def is_file(self) -> bool:
        """is_fileの入出力を宣言する。

        :return: 宣言されたbool型の結果。
        """
        ...
    def is_dir(self) -> bool:
        """is_dirの入出力を宣言する。

        :return: 宣言されたbool型の結果。
        """
        ...
    def joinpath(self, *parts: str | Path) -> Path:
        """joinpathの入出力を宣言する。

        :param parts: partsとして渡す値。
        :return: 宣言されたPath型の結果。
        """
        ...
    def with_suffix(self, suffix: str) -> Path:
        """with_suffixの入出力を宣言する。

        :param suffix: suffixとして渡す値。
        :return: 宣言されたPath型の結果。
        """
        ...
    def glob(self, pattern: str) -> Iterator[Path]:
        """globの入出力を宣言する。

        :param pattern: patternとして渡す値。
        :return: 宣言されたIterator[Path]型の結果。
        """
        ...
    def rglob(self, pattern: str) -> Iterator[Path]:
        """rglobの入出力を宣言する。

        :param pattern: patternとして渡す値。
        :return: 宣言されたIterator[Path]型の結果。
        """
        ...
    def __truediv__(self, part: str | Path) -> Path:
        """__truediv__の入出力を宣言する。

        :param part: partとして渡す値。
        :return: 宣言されたPath型の結果。
        """
        ...

