"""自作Pythonがsysの利用箇所を解析するための宣言。

CPythonからimportせず、ModuleLoaderだけが読む。実行用のsysを置き換えない。
ここにない機能は未宣言として診断する。ネイティブ呼出しの接続は後続のコード生成で扱う。
"""

class _TextIO:
    """標準入出力の型を表す宣言専用の補助型。"""

    def write(self, text: str) -> int:
        """文字列を書き込む。

        :param text: 出力する文字列。
        :return: 書き込んだ文字数。
        """
        ...

    def flush(self) -> None:
        """出力を反映する。"""
        ...

    def readline(self) -> str:
        """入力から一行読む。

        :return: 改行を含む入力行。末尾では空文字列。
        """
        ...

argv: list[str]
path: list[str]
platform: str
version: str
maxsize: int
stdin: _TextIO
stdout: _TextIO
stderr: _TextIO

def exit(status: int = 0) -> None:
    """整数の終了コードで実行を終了する。

    :param status: 終了コード。この宣言は整数の場合だけを扱う。
    """
    ...
