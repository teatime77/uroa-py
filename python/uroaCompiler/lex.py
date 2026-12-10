"""lex.tsと同じ文字走査で、位置付きのToken列を生成する。

INDENT・DEDENT・論理改行・f文字列の分割を行い、charPosはUTF-16単位で保持する。
文字列のエスケープは解釈せず、引用符・接頭辞を含む原文もTokenへ保存する。
"""

from __future__ import annotations

import builtins
import keyword
import re
from enum import IntEnum
from typing import NoReturn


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


class _FString:
    """lex.tsのf文字列に関する状態を保持する。"""

    def __init__(self, quote: str, start: int) -> None:
        """引用符と開始位置を保持し、本文の読取りから開始する。

        :param quote: f文字列を閉じる引用符。
        :param start: 元文字列内の開始位置。
        """
        self.quote = quote
        self.start = start
        self.bracketDepth = 0
        self.inExpression = False


def lexicalAnalysis(text: str) -> builtins.list[Token]:
    """lex.tsの文字走査を使い、位置・インデント・論理改行を保持する。

    トークン名と数値はTypeScript版に合わせる。eotは付けない。
    三重引用符・raw文字列・基数付き数値は、既存Pythonソースの読取りに使う。
    bytes・複素数・三重引用符のf文字列は従来どおり未対応とする。

    :param text: 処理する元の文字列。
    :return: eotを含まない位置付きトークン列。
    :raises SyntaxError: 字句・インデント・括弧・文字列が不正な場合。
    """
    tokens: builtins.list[Token] = []
    indents: builtins.list[int] = [0]
    brackets: builtins.list[str] = []
    fStrings: builtins.list[_FString] = []
    offsets = [0]
    for ch in text:
        offsets.append(offsets[-1] + (2 if ord(ch) > 65535 else 1))

    identifierPattern = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
    numberPattern = re.compile(r"(?:0[xX](?:_?[0-9a-fA-F])+|0[bB](?:_?[01])+|0[oO](?:_?[0-7])+|(?:[0-9](?:_?[0-9])*(?:\.(?:[0-9](?:_?[0-9])*)?)?|\.[0-9](?:_?[0-9])*)(?:[eE][+-]?[0-9](?:_?[0-9])*)?)")
    symbols = [
        "...", "**=", "//=", "<<=", ">>=", "**", "//", "<<", ">>",
        "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "@=",
        "->", ":=", "+", "-", "*", "/", "%", "&", "|", "^", "~", "<", ">", "=",
        "(", ")", "[", "]", "{", "}", ":", ",", ".", ";", "@", "!",
    ]
    pos = 0
    atLineStart = True
    hasCode = False

    def fail(message: str, position: int) -> NoReturn:
        """元のUTF-16位置を付けた字句エラーで停止する。

        :param message: 問題の説明。
        :param position: 元文字列内の位置。
        :raises SyntaxError: 指定位置の字句エラー。
        """
        raise SyntaxError(message + " (charPos=" + str(offsets[position]) + ")")

    def add(type: TokenType, word: str, position: int, end: int,
            subType: TokenSubType = TokenSubType.unknown) -> None:
        """指定した字句の原文と位置を保存する。

        :param type: トークンの種別。
        :param word: 引用符等を除いたトークンの内容。
        :param position: 元文字列内の開始位置。
        :param end: 元文字列内の終了位置。
        :param subType: 数値等の補助分類。
        """
        current = Token(type, subType, word, offsets[position])
        current.rawText = text[position:end]
        current.sourceText = text
        tokens.append(current)

    def newlineLength(position: int) -> int:
        """指定位置のLF・CRLF・CRの長さを返す。

        :param position: 元文字列内の位置。
        :return: 改行の長さ。改行でなければ0。
        """
        if position >= len(text):
            return 0
        if text[position] == "\r":
            return 2 if position + 1 < len(text) and text[position + 1] == "\n" else 1
        return 1 if text[position] == "\n" else 0

    while pos < len(text):
        fString = fStrings[-1] if fStrings else None
        if fString is not None and not fString.inExpression:
            contentStart = pos
            while pos < len(text) and text[pos] != fString.quote:
                if newlineLength(pos) != 0:
                    fail("f文字列が改行前に閉じられていません", fString.start)
                if text[pos] == "{" or text[pos] == "}":
                    if pos + 1 < len(text) and text[pos + 1] == text[pos]:
                        pos += 2
                        continue
                    if text[pos] == "}":
                        fail("f文字列内の単独の閉じ波括弧は使用できません", pos)
                    break
                if text[pos] == "\\":
                    pos += 1
                    if pos < len(text) and text[pos] != "{" and text[pos] != "}":
                        pos += newlineLength(pos) or 1
                else:
                    pos += 1
            if pos > contentStart:
                add(TokenType.String, text[contentStart:pos], contentStart, pos)
            if pos >= len(text):
                fail("f文字列が閉じられていません", fString.start)
            add(TokenType.symbol, text[pos], pos, pos + 1)
            if text[pos] == fString.quote:
                fStrings.pop()
            else:
                brackets.append("{")
                fString.bracketDepth = len(brackets)
                fString.inExpression = True
            pos += 1
            continue

        if atLineStart:
            width = 0
            while pos < len(text) and (text[pos] == " " or text[pos] == "\t"):
                width += 8 - width % 8 if text[pos] == "\t" else 1
                pos += 1
            atLineStart = False
            if pos < len(text) and text[pos] != "#" and newlineLength(pos) == 0 and not brackets:
                if width > indents[-1]:
                    indents.append(width)
                    add(TokenType.symbol, "INDENT", pos, pos)
                else:
                    while width < indents[-1]:
                        indents.pop()
                        add(TokenType.symbol, "DEDENT", pos, pos)
                    if width != indents[-1]:
                        fail("インデントが以前の段に一致しません", pos)

        if pos >= len(text):
            break
        start = pos
        ch = text[pos]
        lineLength = newlineLength(pos)
        if fString is not None and fString.inExpression and len(brackets) == fString.bracketDepth:
            if ch == "}":
                add(TokenType.symbol, ch, pos, pos + 1)
                brackets.pop()
                fString.inExpression = False
                pos += 1
                continue
            if ch == ":":
                add(TokenType.symbol, ch, pos, pos + 1)
                pos += 1
                formatStart = pos
                while pos < len(text) and text[pos] != "}" and text[pos] != fString.quote and newlineLength(pos) == 0:
                    pos += 1
                format = text[formatStart:pos]
                if re.fullmatch(r"[0-9]*(?:\.[0-9]+)?[bcdeEfFgGnosxX%]?", format) is None:
                    fail("書式は桁・精度・型のみ対応しています", formatStart)
                if pos >= len(text) or text[pos] != "}":
                    fail("f文字列の置換フィールドが閉じられていません", start)
                add(TokenType.format, format, formatStart, pos)
                continue

        if ch == " " or ch == "\t" or ch == "\f":
            pos += 1
            continue
        if ch == "#":
            while pos < len(text) and newlineLength(pos) == 0:
                pos += 1
            continue
        if lineLength != 0:
            if not brackets and hasCode:
                add(TokenType.newLine, "\n", start, start + lineLength)
                hasCode = False
            pos += lineLength
            atLineStart = True
            continue
        if ch == "\\":
            length = newlineLength(pos + 1)
            if length == 0 or pos + 1 + length == len(text):
                fail("行継続のバックスラッシュが不正です", pos)
            pos += 1 + length
            continue

        prefix = ""
        quoteStart = pos
        wordMatch = None
        if ch != "'" and ch != '"':
            wordMatch = identifierPattern.match(text, pos)
            if wordMatch is not None:
                word = wordMatch.group()
                after = pos + len(word)
                if word.lower() in ("r", "u", "b", "f", "br", "rb", "fr", "rf") and after < len(text) and text[after] in ("'", '"'):
                    prefix = word.lower()
                    quoteStart = after
        if ch in ("'", '"') or prefix:
            if "b" in prefix:
                fail("bytes文字列は未対応です", start)
            quote = text[quoteStart]
            triple = text.startswith(quote * 3, quoteStart)
            if "f" in prefix:
                if triple:
                    fail("三重引用符のf文字列は未対応です", start)
                if "r" in prefix:
                    fail("rawのf文字列は未対応です", start)
                add(TokenType.symbol, text[start:quoteStart + 1], start, quoteStart + 1)
                fStrings.append(_FString(quote, start))
                pos = quoteStart + 1
            else:
                delimiter = quote * 3 if triple else quote
                pos = quoteStart + len(delimiter)
                contentStart = pos
                while pos < len(text) and not text.startswith(delimiter, pos):
                    if not triple and newlineLength(pos) != 0:
                        fail("文字列が改行前に閉じられていません", start)
                    if text[pos] == "\\":
                        pos += 1
                        if pos < len(text):
                            pos += newlineLength(pos) or 1
                    else:
                        pos += 1
                if pos >= len(text):
                    fail("文字列が閉じられていません", start)
                content = text[contentStart:pos]
                pos += len(delimiter)
                add(TokenType.String, content, start, pos)
        elif wordMatch is not None:
            word = wordMatch.group()
            pos += len(word)
            add(TokenType.reservedWord if keyword.iskeyword(word) else TokenType.identifier, word, start, pos)
        elif "0" <= ch <= "9" or ch == "." and pos + 1 < len(text) and "0" <= text[pos + 1] <= "9":
            match = numberPattern.match(text, pos)
            if match is None:
                fail("不正な数値リテラルです", start)
            word = match.group()
            pos += len(word)
            clean = word.replace("_", "")
            based = clean.lower().startswith(("0x", "0b", "0o"))
            isFloat = not based and ("." in clean or "e" in clean.lower())
            if pos < len(text) and (text[pos].isalnum() or text[pos] == "_"):
                fail("不正または未対応の数値リテラルです", start)
            if not based and not isFloat and len(clean) > 1 and clean[0] == "0" and int(clean) != 0:
                fail("先頭に0を付けた10進整数は使用できません", start)
            add(TokenType.Number, word, start, pos, TokenSubType.float if isFloat else TokenSubType.integer)
        else:
            symbol = ""
            for candidate in symbols:
                if text.startswith(candidate, pos):
                    symbol = candidate
                    break
            if not symbol or symbol == "!" and fString is None:
                fail("未対応の文字です: " + ch, start)
            if symbol in ("(", "[", "{"):
                brackets.append(symbol)
            elif symbol in (")", "]", "}"):
                expected = "([{"[")]}".index(symbol)]
                if not brackets or brackets.pop() != expected:
                    fail("閉じ括弧が対応していません", start)
            add(TokenType.symbol, symbol, start, start + len(symbol))
            pos += len(symbol)
        hasCode = True

    if fStrings:
        fail("f文字列が閉じられていません", fStrings[-1].start)
    if brackets:
        fail("括弧が閉じられていません", len(text))
    if hasCode:
        add(TokenType.newLine, "\n", len(text), len(text))
    while len(indents) > 1:
        indents.pop()
        add(TokenType.symbol, "DEDENT", len(text), len(text))
    return tokens
