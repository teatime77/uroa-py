"""CPythonのtokenizeでソースを読み、TypeScript版と同名のToken列へ変換する。

INDENT・DEDENT・論理改行とUTF-16位置を保持する。CPython 3.12以降を対象とする。
"""

from __future__ import annotations

import builtins
import io
import keyword
import re
import token
import tokenize
from enum import IntEnum


class TokenType(IntEnum):
    """TypeScript版と同じ名前・数値を持つトークン種別。"""
    unknown = 0
    identifier = 1
    Class = 2
    Number = 3
    symbol = 4
    reservedWord = 5
    path = 6
    eot = 7
    any = 8
    lineComment = 9
    blockComment = 10
    newLine = 11
    String = 12
    format = 13
    character = 14
    illegal = 15


class TokenSubType(IntEnum):
    """数値トークンの整数・単精度・倍精度等の補助分類。"""
    unknown = 0
    integer = 1
    float = 2
    double = 3


class Token:
    """元ソースの位置と原文を保持する字句。"""
    typeTkn: TokenType  # 識別子・記号・改行・文字列等のトークン種別。
    subType: TokenSubType  # 数値等の補助的なトークン分類。
    text: str  # 部品に表示する文字列。
    charPos: int  # 元のPythonソース内のUTF-16位置。自動生成命令では-1を使う。
    rawText: str  # 引用符等を含む字句の原文。構文木のソース再生成に使う。
    sourceText: str | None  # 完全な構文解析に渡す元ソースへの共有参照。

    def __init__(self, type: TokenType, subType: TokenSubType, text: str, charPos: int) -> None:
        """
        トークンの種別・原文・元位置を受け取る。
        :param type: 処理する型。
        :param subType: トークンの補助分類。
        :param text: 処理する元の文字列。
        :param charPos: 元ソースのUTF-16位置。
        """
        self.typeTkn = type
        self.subType = subType
        self.text = text
        self.charPos = charPos
        self.rawText = text
        self.sourceText = None


def lexicalAnalysis(text: str) -> builtins.list[Token]:
    """
    Pythonソースを位置・インデント・論理改行付きのトークン列へ分割する。
    :param text: 処理する元の文字列。
    :return: eotを含まない位置付きトークン列。
    """
    lines = text.splitlines(keepends=True)
    offsets = [0]
    for line in lines:
        offsets.append(offsets[-1] + len(line.encode("utf-16-le")) // 2)

    def position(point: tuple[int, int]) -> int:
        """tokenizeの行・文字列内位置をUTF-16位置へ変換する。

        :param point: 1始まりの行と0始まりの文字位置。
        :return: 元ソースのUTF-16位置。
        """
        row, column = point
        if row > len(lines):
            return offsets[-1]
        return offsets[row - 1] + len(lines[row - 1][:column].encode("utf-16-le")) // 2

    result = []
    formats = []
    try:
        for item in tokenize.generate_tokens(io.StringIO(text).readline):
            kind = item.type
            raw = item.string
            pos = position(item.start)
            subtype = TokenSubType.unknown
            if kind in {tokenize.ENDMARKER, tokenize.NL, tokenize.COMMENT, tokenize.ENCODING}:
                continue
            if kind == tokenize.NAME:
                tokenType = TokenType.reservedWord if keyword.iskeyword(raw) else TokenType.identifier
                value = raw
            elif kind == tokenize.NUMBER:
                if raw.lower().endswith("j"):
                    raise SyntaxError(f"複素数は未対応です (charPos={pos})")
                tokenType = TokenType.Number
                subtype = TokenSubType.float if any(c in raw.lower() for c in ".e") and not raw.lower().startswith(("0x", "0b", "0o")) else TokenSubType.integer
                value = raw
            elif kind == tokenize.STRING:
                match = re.match(r"(?i)([rub]*)(\"{3}|'{3}|'|\")", raw)
                if match is None or "b" in match[1].lower():
                    raise SyntaxError(f"bytes文字列は未対応です (charPos={pos})")
                quote = match[2]
                tokenType = TokenType.String
                value = raw[match.end():-len(quote)]
            elif kind == token.FSTRING_START:
                if len(raw) != 2:
                    raise SyntaxError(f"三重引用符のf文字列は未対応です (charPos={pos})")
                tokenType = TokenType.symbol
                value = raw
                formats.append(False)
            elif kind == token.FSTRING_MIDDLE:
                tokenType = TokenType.format if formats[-1] else TokenType.String
                value = raw
            elif kind == token.FSTRING_END:
                tokenType = TokenType.symbol
                value = raw
                formats.pop()
            elif kind == tokenize.INDENT:
                tokenType = TokenType.symbol
                value = "INDENT"
            elif kind == tokenize.DEDENT:
                tokenType = TokenType.symbol
                value = "DEDENT"
            elif kind == tokenize.NEWLINE:
                tokenType = TokenType.newLine
                value = "\n"
            elif kind == tokenize.OP:
                tokenType = TokenType.symbol
                value = raw
                if formats and raw == ":":
                    formats[-1] = True
                elif formats and raw == "}":
                    if formats[-1] and result and result[-1].text == ":":
                        result.append(Token(TokenType.format, TokenSubType.unknown, "", pos))
                    formats[-1] = False
            elif kind == tokenize.ERRORTOKEN and raw.isspace():
                continue
            else:
                raise SyntaxError(f"不正な文字です: {raw!r} (charPos={pos})")
            current = Token(tokenType, subtype, value, pos)
            current.rawText = raw
            current.sourceText = text
            result.append(current)
    except (tokenize.TokenError, IndentationError) as error:
        point = error.args[1] if isinstance(error, tokenize.TokenError) else (error.lineno or 1, max(0, (error.offset or 1) - 1))
        raise SyntaxError(f"{error.args[0]} (charPos={position(point)})") from error
    return result
