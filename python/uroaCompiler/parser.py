"""位置付きトークン列をPythonサブセットの構文木へ変換する。

構文木の名前はTypeScript版を維持する。型注釈・import・.pyiの省略本体も読む。
構文解析はモジュールを読み込まず、コードも実行しない。意味解析はsemantic.pyが担当する。
"""

from __future__ import annotations

import builtins
from collections.abc import Callable
from typing import NoReturn, TypeVar

from .lex import Token, TokenType, TokenSubType, lexicalAnalysis
from .syntax import (AbstractSyntaxNode, App, BlockStatement, CallStatement, ClassDefinition, Fn, ForStatement,
    GlobalStatement, IfStatement, KeywordArgument, Module, PythonLanguageProfile, RefVar,
    ReturnStatement, Statement, Str, ConstNum, Term, TypeExpression, TypedDeclarationStatement,
    Variable, WhileStatement, _StatementImportsItem, indexOpr, isAssignmentToken)

T = TypeVar("T", bound=AbstractSyntaxNode)


class PythonParseOptions:
    """構文解析の指定。省略時は既存教材のstandardを維持する。"""
    profile: PythonLanguageProfile | None = None  # formalの指定は追加構文を読むためのもので、実行APIを有効にしない。

    def __init__(self, profile: PythonLanguageProfile | None = None) -> None:
        """構文解析の言語プロファイルを保持する。

        :param profile: 指定するプロファイル。省略時はstandard。
        """
        self.profile = profile


class Parser:
    """改行を保持し、Pythonサブセットを再帰下降で解析する。"""
    loopDepth: int  # break/continueを許可する繰返し本体の入れ子の深さ。
    functionDepth: int  # returnを許可する関数本体の入れ子の深さ。
    classDepth: int  # クラス本体の入れ子を防ぐための解析状態。
    endToken: Token  # 入力トークンの末尾で使用する安全なeotトークン。
    profile: PythonLanguageProfile  # 型引数・型付き宣言を受理する言語プロファイル。
    tokens: builtins.list[Token]  # 字句解析で得た元位置付きのトークン列。
    tokenPos: int  # 次に解析するトークンの添字。next()が更新する。

    def __init__(
        self,
        tokens: builtins.list[Token],
        tokenPos: int = 0,
        options: PythonParseOptions | None = None,
    ) -> None:
        """
        入力トークン列・読取り位置・構文プロファイルを受け取る。
        :param tokens: 位置付きの入力トークン列。
        :param tokenPos: 次に読むトークンの添字。
        :param options: 解析条件。NoneはTypeScript版の省略時の条件を指定する。
        """
        self.tokens = tokens
        self.tokenPos = tokenPos
        self.profile = options.profile if options is not None and options.profile is not None else "standard"
        self.loopDepth = 0
        self.functionDepth = 0
        self.classDepth = 0
        end = tokens[-1].charPos + len(tokens[-1].rawText.encode("utf-16-le")) // 2 if tokens else 0
        self.endToken = Token(TokenType.eot, TokenSubType.unknown, "", end)

    def token(self) -> Token:
        """
        現在位置のトークンを返す。入力末尾ではeotを返す。
        :return: 現在のトークン。入力末尾ではeot。
        """
        return self.tokens[self.tokenPos] if self.tokenPos < len(self.tokens) else self.endToken

    def current(self) -> str:
        """
        現在位置のトークンの原文を返す。
        :return: 取得・生成した文字列。
        """
        return self.token().text

    def next(self) -> None:
        """
        eotを越えない範囲でトークン位置を一つ進める。
        """
        self.tokenPos += int(not self.isEoT())

    def isEoT(self) -> bool:
        """
        現在位置が入力トークン列の終端かを調べる。
        :return: 条件を満たすかを示す判定結果。
        """
        return self.token().typeTkn == TokenType.eot

    def fail(self, message: str) -> NoReturn:
        """
        現在トークンの元位置を含むSyntaxErrorを投げる。
        :param message: 報告する診断メッセージ。
        """
        raise SyntaxError(f"{message} (charPos={self.token().charPos})")

    def at(self, node: T, position: int) -> T:
        """
        作成したノードに元ソースのUTF-16位置を設定して返す。
        :param node: 対象の構文木ノード。
        :param position: 元ソースのUTF-16位置。
        :return: 元位置を設定した、受け取ったものと同じノード。
        """
        node.charPos = position
        return node

    def tokenIs(self, token: Token | None, word: str) -> bool:
        """
        指定したトークンが記号または予約語であり、指定した綴りと一致するか調べる。
        :param token: 照合するトークン。存在しない場合はNone。
        :param word: 照合する記号または予約語。
        :return: 条件を満たすかを示す判定結果。
        """
        return token is not None and token.typeTkn in {TokenType.symbol, TokenType.reservedWord} and token.text == word

    def isToken(self, word: str) -> bool:
        """
        現在の記号・予約語トークンが指定した綴りと一致するかを調べる。
        :param word: 照合する記号または予約語。
        :return: 条件を満たすかを示す判定結果。
        """
        return self.tokenIs(self.token(), word)

    def match(self, word: str) -> bool:
        """
        現在トークンが指定した記号・予約語なら消費してTrueを返す。
        :param word: 照合する記号または予約語。
        :return: 条件を満たすかを示す判定結果。
        """
        if not self.isToken(word):
            return False
        self.next()
        return True

    def nextToken(self, word: str) -> None:
        """
        指定した記号・予約語を要求して消費する。不一致なら構文エラーにする。
        :param word: 照合する記号または予約語。
        """
        if not self.match(word):
            self.fail(word + "が必要です")

    def readText(self) -> str:
        """
        現在のトークン原文を返し、解析位置を一つ進める。
        :return: 消費したトークンの原文。
        """
        text = self.current()
        self.next()
        return text

    def readName(self) -> str:
        """
        識別子トークンを要求し、その名前を読んで先へ進める。
        :return: 読み取った識別子名。
        """
        if self.token().typeTkn != TokenType.identifier:
            self.fail("識別子が必要です")
        return self.readText()

    def skipNewLine(self) -> None:
        """
        連続する論理改行トークンを消費する。
        """
        while self.token().typeTkn == TokenType.newLine:
            self.next()

    def isLineEnd(self) -> bool:
        """
        現在位置が論理改行または入力終端かを調べる。
        :return: 条件を満たすかを示す判定結果。
        """
        return self.token().typeTkn == TokenType.newLine or self.isEoT()

    def application(self, operator: str, args: builtins.list[Term], position: int) -> App:
        """
        演算子参照と引数から、元位置を持つAppノードを作る。
        :param operator: 生成する演算の名前。
        :param args: ソース順の引数一覧。
        :param position: 元ソースのUTF-16位置。
        :return: Appとして得られた結果。
        """
        return self.at(App(self.at(RefVar(operator), position), args), position)

    def parseSource(self) -> Module:
        """
        教材の構文を先に読み、範囲外ならCPythonのASTで完全なPython構文を読む。

        CPython ASTを持つモジュールはソースの静的解析専用として意味解析へ渡す。
        各ノードの元のcharPosとparentを設定し、対象ソースは実行しない。
        :return: 入力全体を保持するModule。
        """
        source = self.tokens[0].sourceText if self.tokens else None
        if self.tokenPos == 0 and source is not None:
            try:
                return self.parseSubsetSource()
            except SyntaxError:
                from .sourceParser import PythonSourceParser
                result = PythonSourceParser(source, self.profile).parseSource()
                self.tokenPos = len(self.tokens)
                return result
        return self.parseSubsetSource()

    def parseSubsetSource(self) -> Module:
        """既存教材の構文を従来のクラスへ解析する。

        :return: 既存のVM用解析器にも渡せる構文木。
        :raises SyntaxError: 従来の構文範囲で解析できない場合。
        """
        statements = []
        self.skipNewLine()
        while not self.isEoT():
            statements.append(self.parseStatement())
            self.skipNewLine()
        module = Module(BlockStatement(statements), self.profile)
        module.setParent()
        return module

    def parseStatement(self) -> Statement:
        """
        if・while・for・class・def・デコレーター付きdefまたは単純文を読み、文末の改行も検査する。
        :return: 読み取った文の構文木。
        """
        if self.isToken("@"):
            decorators = []
            while self.match("@"):
                position = self.token().charPos
                decorators.append(self.at(RefVar(self.readName()), position))
                if not self.isLineEnd():
                    self.fail("デコレーターは引数なしの単純名だけに対応しています")
                self.skipNewLine()
            fn = self.readFn()
            fn.decorators = decorators
            return fn
        readers = {"class": self.readClass, "if": self.parseIf, "while": self.parseWhile, "for": self.parseFor, "def": self.readFn, "async": self.readFn}
        if self.current() in readers:
            return readers[self.current()]()
        statement = self.readSimpleStatement()
        if not self.isLineEnd():
            self.fail("文の後に改行が必要です")
        self.skipNewLine()
        return statement

    def readSimpleStatement(self) -> Statement:
        """
        global・return・制御キーワード・importまたは式文を読む。

global文はGlobalStatementに識別子ごとの元位置を保持する。宣言の適用範囲・順序検査は
global-scope.tsでsemantic.tsが検査し、bytecode.tsはその解析結果を使う。global文自体に実行時命令はない。
        :return: 元位置付きの単純文の構文木。
        """
        position = self.token().charPos
        if self.match("global"):
            names = []
            while True:
                namePosition = self.token().charPos
                names.append(self.at(Variable(self.readName()), namePosition))
                if not self.match(","):
                    break
            return self.at(GlobalStatement(names), position)
        if self.match("return"):
            if self.functionDepth == 0:
                self.fail("returnは関数内でのみ使えます")
            value = None if self.isLineEnd() else self.LogicalExpression()
            return self.at(ReturnStatement(value), position)
        for keyword in ("pass", "break", "continue"):
            if self.match(keyword):
                if keyword != "pass" and self.loopDepth == 0:
                    self.fail(keyword + "はループ内でのみ使えます")
                return self.at(Statement(keyword), position)
        if self.match("..."):
            return self.at(Statement("pass"), position)
        if self.isToken("import") or self.isToken("from"):
            return self.readImport()
        following = self.tokens[self.tokenPos + 1] if self.tokenPos + 1 < len(self.tokens) else None
        if self.token().typeTkn == TokenType.identifier and self.tokenIs(following, ":"):
            return self.readTypedDeclaration()
        return self.at(CallStatement(self.parseAssignment()), position)

    def readTypedDeclaration(self) -> TypedDeclarationStatement:
        """
        名前・型・任意の初期値を読み、初期値がない場合はNoneとして保持する。
        :return: 名前・型注釈・任意の初期値を保持する宣言。
        """
        position = self.token().charPos
        name = self.readName()
        self.nextToken(":")
        annotation = self.readAnnotation()
        value = self.LogicalExpression() if self.match("=") else None
        return self.at(TypedDeclarationStatement(name, annotation, value), position)

    def parseBlock(self) -> BlockStatement:
        """
        コロンの後の単一の単純文、または改行とINDENTで始まる文列。
        :return: BlockStatementとして得られた結果。
        """
        position = self.token().charPos
        self.nextToken(":")
        if self.token().typeTkn != TokenType.newLine:
            statement = self.readSimpleStatement()
            if not self.isLineEnd():
                self.fail("文の後に改行が必要です")
            self.skipNewLine()
            return self.at(BlockStatement([statement]), position)
        self.skipNewLine()
        self.nextToken("INDENT")
        statements = []
        while not self.isToken("DEDENT") and not self.isEoT():
            statements.append(self.parseStatement())
            self.skipNewLine()
        if not statements:
            self.fail("ブロックには文またはpassが必要です")
        self.nextToken("DEDENT")
        return self.at(BlockStatement(statements), position)

    def parseIf(self) -> IfStatement:
        """
        条件とif本体を読み、続くelif・elseを同じ分岐ノードへまとめる。
        :return: IfStatementとして得られた結果。
        """
        position = self.token().charPos
        if not self.match("if"):
            self.nextToken("elif")
        condition = self.LogicalExpression()
        block = self.parseBlock()
        elseIf = self.parseIf() if self.isToken("elif") else None
        elseBlock = self.parseBlock() if self.match("else") else None
        return self.at(IfStatement(condition, block, elseIf, elseBlock), position)

    def readLoopBlock(self) -> BlockStatement:
        """
        繰返し深さを一時的に増やして本体を読み、終了時に深さを戻す。
        :return: BlockStatementとして得られた結果。
        """
        self.loopDepth += 1
        try:
            return self.parseBlock()
        finally:
            self.loopDepth -= 1

    def parseWhile(self) -> WhileStatement:
        """
        whileの条件と本体を解析して位置付きの文ノードを返す。
        :return: WhileStatementとして得られた結果。
        """
        position = self.token().charPos
        self.nextToken("while")
        condition = self.LogicalExpression()
        return self.at(WhileStatement(condition, self.readLoopBlock()), position)

    def parseFor(self) -> ForStatement:
        """
        forの変数名・反復対象式・本体を構文木として読む。生成対応の判定は後段で行う。
        :return: ForStatementとして得られた結果。
        """
        position = self.token().charPos
        self.nextToken("for")
        targetPosition = self.token().charPos
        target = self.at(Variable(self.readName()), targetPosition)
        self.nextToken("in")
        sequence = self.LogicalExpression()
        return self.at(ForStatement(target, sequence, self.readLoopBlock()), position)

    def readClass(self) -> ClassDefinition:
        """
        クラス名と本体を読む。Remote指定だけを保持し、通常の継承・入れ子は拒否する。
        :return: クラス名・本体・元位置を保持したクラス宣言。
        """
        if self.functionDepth or self.classDepth:
            self.fail("クラス定義はモジュール直下に置いてください")
        position = self.token().charPos
        self.nextToken("class")
        name = self.readName()
        remote = False
        if self.match("(") and not self.match(")"):
            if not self.match("Remote"):
                self.fail("継承はRemote指定だけに対応しています")
            self.nextToken(")")
            remote = True
        previousLoopDepth = self.loopDepth
        self.loopDepth = 0
        self.classDepth += 1
        try:
            definition = self.at(ClassDefinition(name, self.parseBlock()), position)
            definition.remote = remote
            return definition
        finally:
            self.classDepth -= 1
            self.loopDepth = previousLoopDepth

    def readFn(self) -> Fn:
        """
        関数名・仮引数・注釈・本体を読む。asyncは宣言へ保持し、Remote限定の検査は意味解析で行う。
        :return: Fnとして得られた結果。
        """
        if self.functionDepth:
            self.fail("入れ子の関数定義は未対応です")
        position = self.token().charPos
        asynchronous = self.match("async")
        self.nextToken("def")
        name = self.readName()
        self.nextToken("(")
        args = []
        keywordOnly = False
        optionalSeen = False
        while not self.isToken(")"):
            if self.match("*"):
                keywordOnly = True
                self.nextToken(",")
                continue
            argumentPosition = self.token().charPos
            argument = self.readName()
            if any(arg.name == argument for arg in args):
                self.fail("仮引数が重複しています: " + argument)
            parameter = self.at(Variable(argument), argumentPosition)
            parameter.parameterKind = "keywordOnly" if keywordOnly else "positional"
            if self.match(":"):
                parameter.annotation = self.readAnnotation()
            if self.match("="):
                parameter.defaultValue = self.LogicalExpression()
                optionalSeen = True
            elif optionalSeen and not keywordOnly:
                self.fail("既定値付き引数の後に必須の位置引数は置けません")
            args.append(parameter)
            if not self.match(","):
                break
        self.nextToken(")")
        annotation = self.readAnnotation() if self.match("->") else None
        previousLoopDepth = self.loopDepth
        self.loopDepth = 0
        self.functionDepth += 1
        try:
            fn = self.at(Fn(name, args, self.parseBlock()), position)
            fn.asynchronous = asynchronous
            fn.returnAnnotation = annotation
            return fn
        finally:
            self.functionDepth -= 1
            self.loopDepth = previousLoopDepth

    def readAnnotation(self) -> TypeExpression:
        """
        型名・型引数・ドットで連なる名前・Union注釈を読む。値の添字Appは作らない。
standardは従来の単純名だけを受理する。未知の型名と引数個数は意味解析で診断する。
        :return: 単純名または入れ子の型引数を保持する型注釈。
        """
        position = self.token().charPos
        name = self.readText() if self.isToken("None") else self.readModuleName()
        arguments = []
        if self.match("["):
            while True:
                arguments.append(self.readAnnotation())
                if not self.match(","):
                    break
            self.nextToken("]")
        annotation = self.at(TypeExpression(name, arguments), position)
        if self.match("|"):
            annotation = self.at(TypeExpression("Union", [annotation, self.readAnnotation()]), position)
        return annotation

    def readModuleName(self) -> str:
        """
        ドットで連なるimport用のモジュール名を読む。
        :return: 取得・生成した文字列。
        """
        name = self.readName()
        while self.match("."):
            name += "." + self.readName()
        return name

    def readImport(self) -> Statement:
        """
        import/fromの対象名と別名を構文木に保持する。実際のモジュールは読み込まない。
        :return: Statementとして得られた結果。
        """
        statement = self.at(Statement("import"), self.token().charPos)
        if self.match("from"):
            while self.match("."):
                statement.importLevel += 1
            if self.match("..."):
                statement.importLevel += 3
            statement.moduleName = "" if self.isToken("import") else self.readModuleName()
        self.nextToken("import")
        parenthesized = statement.moduleName is not None and self.match("(")
        while True:
            name = self.readModuleName() if statement.moduleName is None else self.readName()
            alias = self.readName() if self.match("as") else None
            statement.imports.append(_StatementImportsItem(name=name, alias=alias))
            if not self.match(",") or (parenthesized and self.isToken(")")):
                break
        if parenthesized:
            self.nextToken(")")
        return statement

    def parseAssignment(self) -> Term:
        """
        左辺の変数・属性・添字を検査し、単純代入または複合代入の式を読む。
        :return: Termとして得られた結果。
        """
        left = self.LogicalExpression()
        if not isAssignmentToken(self.current()):
            return left
        operator = self.readText()
        if not (isinstance(left, RefVar) and left.name not in {"True", "False", "None"} or isinstance(left, App) and left.fncName() in {".", indexOpr}):
            self.fail("代入先には変数・属性・添字が必要です")
        return self.application(operator, [left, self.LogicalExpression()], left.charPos)

    def readComma(self, start: str, end: str) -> builtins.list[Term]:
        """
        通常の位置引数・リスト要素。末尾のカンマも許可する。
        :param start: 開始記号。
        :param end: 終了記号。
        :return: 読み取り・検査した要素一覧。
        """
        self.nextToken(start)
        terms = []
        while not self.isToken(end):
            terms.append(self.LogicalExpression())
            if not self.match(","):
                break
        self.nextToken(end)
        return terms

    def readCallArguments(self) -> builtins.list[Term]:
        """
        呼出し引数を評価順に保持する。名前と値をKeywordArgumentで区別する。
        :return: 位置引数とキーワード引数をソース順に保持した一覧。
        """
        self.nextToken("(")
        args = []
        names = set()
        keywordSeen = False
        while not self.isToken(")"):
            following = self.tokens[self.tokenPos + 1] if self.tokenPos + 1 < len(self.tokens) else None
            if self.token().typeTkn == TokenType.identifier and self.tokenIs(following, "="):
                position = self.token().charPos
                name = self.readText()
                if name in names:
                    self.fail("キーワード引数が重複しています: " + name)
                names.add(name)
                self.nextToken("=")
                args.append(self.at(KeywordArgument(name, self.LogicalExpression()), position))
                keywordSeen = True
            else:
                if keywordSeen:
                    self.fail("キーワード引数の後に位置引数は置けません")
                value = self.LogicalExpression()
                args.append(self.readGenerator(value) if self.isToken("for") else value)
            if not self.match(","):
                break
        self.nextToken(")")
        return args

    def readGenerator(self, value: Term) -> App:
        """
        単一のforを持つ生成式を保持する。数式解析のsum専用で、通常VMでは実行しない。
        :param value: 対象の値または式。
        :return: 値の式・束縛名・反復対象を保持する生成式のApp。
        """
        self.nextToken("for")
        position = self.token().charPos
        target = self.at(RefVar(self.readName()), position)
        self.nextToken("in")
        return self.application("<generator>", [value, target, self.LogicalExpression()], value.charPos)

    def readFString(self) -> App:
        """
        f文字列を、文字列部分・置換式・@format呼出しを引数とするAppへ変換する。
        :return: Appとして得られた結果。
        """
        position = self.token().charPos
        quote = self.readText()[-1]
        args = []
        while not self.isToken(quote):
            if self.token().typeTkn == TokenType.String:
                partPosition = self.token().charPos
                args.append(self.at(Str(self.readText()), partPosition))
            elif self.match("{"):
                term = self.LogicalExpression()
                if self.match(":"):
                    if self.token().typeTkn != TokenType.format:
                        self.fail("書式指定が必要です")
                    term = self.application("@format", [term, Str(self.readText())], term.charPos)
                self.nextToken("}")
                args.append(term)
            else:
                self.fail("f文字列の文字列部分・置換式・終了引用符が必要です")
        self.nextToken(quote)
        return self.application('f"', args, position)

    def PrimaryExpression(self) -> Term:
        """
        リテラル・名前・括弧式を読み、呼出し・属性・添字の後置式を連結する。
        :return: 後置式を含む、元位置付きの式の構文木。
        """
        position = self.token().charPos
        if self.token().typeTkn == TokenType.Number:
            term = self.at(ConstNum(self.readText()), position)
        elif self.token().typeTkn == TokenType.String:
            original = self.token().rawText
            term = self.at(Str(self.readText()), position)
            term.literalText = original
        elif self.current() in {'f"', "f'", 'F"', "F'"}:
            term = self.readFString()
        elif self.token().typeTkn == TokenType.identifier or self.current() in {"True", "False", "None"}:
            term = self.at(RefVar(self.readText()), position)
        elif self.match("..."):
            term = self.at(RefVar("Ellipsis"), position)
        elif self.isToken("["):
            term = self.application("[]", self.readComma("[", "]"), position)
        elif self.match("("):
            if self.match(")"):
                term = self.application(",", [], position)
            else:
                first = self.LogicalExpression()
                if self.isToken("for"):
                    term = self.readGenerator(first)
                elif self.match(","):
                    items = [first]
                    while not self.isToken(")"):
                        items.append(self.LogicalExpression())
                        if not self.match(","):
                            break
                    term = self.application(",", items, position)
                else:
                    term = first
                self.nextToken(")")
        else:
            self.fail("式が必要です（未対応の構文を含む可能性があります）")
        while True:
            if self.isToken("("):
                args = self.readCallArguments()
                term = self.at(App(term, args), position) if isinstance(term, RefVar) else self.application("()", [term, *args], position)
            elif self.isToken("["):
                indices = self.readComma("[", "]")
                if not indices:
                    self.fail("添字を指定してください")
                term = self.application(indexOpr, [term, *indices], position)
            elif self.match("."):
                memberPosition = self.token().charPos
                member = self.at(RefVar(self.readName()), memberPosition)
                term = self.application(".", [term, member], position)
            else:
                return term

    def PowerExpression(self) -> Term:
        """
        単項式との結合順を保ちながら、累乗の右結合を解析する。
        :return: Termとして得られた結果。
        """
        left = self.PrimaryExpression()
        return self.application("**", [left, self.UnaryExpression()], left.charPos) if self.match("**") else left

    def UnaryExpression(self) -> Term:
        """
        単項の正負・ビット反転を再帰的に読み取る。
        :return: Termとして得られた結果。
        """
        if self.current() in {"+", "-", "~"}:
            position = self.token().charPos
            operator = self.readText()
            return self.application(operator, [self.UnaryExpression()], position)
        return self.PowerExpression()

    def readBinary(self, operand: Callable[[], Term], operators: builtins.list[str]) -> Term:
        """
        一段強い式を順に読み、指定した二項演算子を左結合でまとめる。
        :param operand: 次に強く結合する式を読む関数。
        :param operators: この段階で扱う演算子の一覧。
        :return: Termとして得られた結果。
        """
        left = operand()
        while self.current() in operators:
            operator = self.readText()
            left = self.application(operator, [left, operand()], left.charPos)
        return left

    def MultiplicativeExpression(self) -> Term:
        """
        乗算・除算・整数除算・剰余の優先順位の式を読む。
        :return: Termとして得られた結果。
        """
        return self.readBinary(self.UnaryExpression, ["*", "/", "//", "%"])

    def AdditiveExpression(self) -> Term:
        """
        加算・減算の優先順位の式を読む。
        :return: Termとして得られた結果。
        """
        return self.readBinary(self.MultiplicativeExpression, ["+", "-"])

    def ShiftExpression(self) -> Term:
        """
        左右ビットシフトの優先順位の式を読む。
        :return: Termとして得られた結果。
        """
        return self.readBinary(self.AdditiveExpression, ["<<", ">>"])

    def ArithmeticExpression(self) -> Term:
        """
        ビットAND・XOR・ORを含む比較より強い式を読む。
        :return: Termとして得られた結果。
        """
        def bitAnd() -> Term:
            """ビットANDの優先順位の式を読む。

            :return: ビットANDまでを含む式。
            """
            return self.readBinary(self.ShiftExpression, ["&"])

        def bitXor() -> Term:
            """ビットXORの優先順位の式を読む。

            :return: ビットXORまでを含む式。
            """
            return self.readBinary(bitAnd, ["^"])

        return self.readBinary(bitXor, ["|"])

    def RelationalExpression(self) -> Term:
        """
        比較演算子と連鎖する左右の式を比較ノードへまとめる。
        :return: Termとして得られた結果。
        """
        terms = [self.ArithmeticExpression()]
        operators = []
        while True:
            if self.current() in {"==", "!=", "<", ">", "<=", ">=", "in", "is"}:
                operator = self.readText()
                if operator == "is" and self.match("not"):
                    operator = "is not"
            elif self.isToken("not") and self.tokenPos + 1 < len(self.tokens) and self.tokenIs(self.tokens[self.tokenPos + 1], "in"):
                self.next()
                self.next()
                operator = "not in"
            else:
                break
            operators.append(operator)
            terms.append(self.ArithmeticExpression())
        if not operators:
            return terms[0]
        result = self.application("<compare>", terms, terms[0].charPos)
        result.comparisonOperators = operators
        return result

    def NotExpression(self) -> Term:
        """
        比較より弱く結合するnotの単項式を読む。
        :return: Termとして得られた結果。
        """
        position = self.token().charPos
        return self.application("not", [self.NotExpression()], position) if self.match("not") else self.RelationalExpression()

    def AndExpression(self) -> Term:
        """
        not式をandで連ねた論理式を読む。
        :return: Termとして得られた結果。
        """
        return self.readBinary(self.NotExpression, ["and"])

    def OrExpression(self) -> Term:
        """
        and式をorで連ねた論理式を読む。
        :return: Termとして得られた結果。
        """
        return self.readBinary(self.AndExpression, ["or"])

    def LogicalExpression(self) -> Term:
        """
        この構文解析器が対応する最も外側の論理式を読む。
        :return: Termとして得られた結果。
        """
        return self.OrExpression()


def parsePython(text: str, options: PythonParseOptions | None = None) -> Module:
    """
    元ソース・元位置・親参照を保持するPython構文木を生成する。
    :param text: 処理する元の文字列。
    :param options: 解析条件。NoneはTypeScript版の省略時の条件を指定する。
    :return: 元ソースと指定プロファイルを保持するModule。
    """
    module = Parser(lexicalAnalysis(text), options=options).parseSource()
    module.source = text
    return module
