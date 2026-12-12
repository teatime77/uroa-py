"""Pythonサブセットの式・文・宣言の構文木とソース表現を扱う。

charPosはUTF-16単位。parentは構築完了後に設定する。
import元・相対指定・仮引数の既定値は未評価の構文情報として保持する。
"""

from __future__ import annotations

import builtins
from pathlib import Path
from typing import Literal, TypeAlias

indexOpr: str = "t[i]"

binaryPrecedence = {"or": 1, "and": 2, "==": 4, "!=": 4, "<": 4, ">": 4, "<=": 4, ">=": 4, "in": 4, "is": 4, "not in": 4, "is not": 4, "|": 5, "^": 6, "&": 7, "<<": 8, ">>": 8, "+": 9, "-": 9, "*": 10, "/": 10, "//": 10, "%": 10, "**": 12}

class _StatementImportsItem:
    """TypeScriptの無名レコード（StatementImportsItem）に対応する型宣言。"""
    name: str  # 宣言または解決する名前。
    alias: str | None  # aliasに対応する値。

    def __init__(self, name: str, alias: str | None) -> None:
        """importする名前と別名を保持する。

        :param name: importする名前。
        :param alias: 明示的な別名。省略時はNone。
        """
        self.name = name
        self.alias = alias


# 構文と制約を選ぶ言語プロファイル。機器やCPU等の実行先とは区別する。
PythonLanguageProfile: TypeAlias = Literal["standard", "formal"]


def isAssignmentToken(text: str) -> bool:
    """
    単純代入または複合代入の記号であるかを調べる。
    :param text: 処理する元の文字列。
    :return: 条件を満たすかを示す判定結果。
    """
    return text in {"=", "+=", "-=", "*=", "/=", "//=", "%=", "**=", "&=", "|=", "^=", "<<=", ">>="}


def formatOperand(term: Term, precedence: int, wrapEqual: bool = False) -> str:
    """
    子の結合の強さに応じて必要な括弧を付け、式をソース化する。
    :param term: 解析または整形する式。
    :param precedence: 親側で要求する演算子の結合の強さ。
    :param wrapEqual: 結合の強さが等しい場合も括弧を付ける指定。
    :return: 取得・生成した文字列。
    """
    source = term.toString()
    childPrecedence = term.precedence()
    return "(" + source + ")" if childPrecedence < precedence or (wrapEqual and childPrecedence == precedence) else source


def formatSuite(block: BlockStatement) -> str:
    """
    文列をソース化し、使用位置に合わせて1段字下げする。
    :param block: 対象の文列。
    :return: 取得・生成した文字列。
    """
    source = block.toString() or "pass"
    return "\n".join("    " + line for line in source.split("\n"))


class AbstractSyntaxNode:
    """Python用構文木の基底。charPosは元ソース中のUTF-16位置。"""
    charPos: int  # 元のPythonソース内のUTF-16位置。
    parent: AbstractSyntaxNode | None  # 構文木の親ノード。setParent()が全体の構築後に設定する。
    _str: str | None  # このノードを単独でソース化した結果のキャッシュ。親の括弧や字下げは含めない。

    def __init__(self) -> None:
        """元位置・親参照・ソース表現のキャッシュを初期化する。"""
        self.charPos = 0
        self.parent = None
        self._str = None

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        raise NotImplementedError("派生クラスでソース表現を実装してください。")

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return []

    def setParent(self, parent: AbstractSyntaxNode | None = None) -> None:
        """
        このノードと全子孫へ親ノードの参照を再帰的に設定する。
        :param parent: 設定する親ノード。最外側はNone。
        """
        self.parent = parent
        for child in self.children():
            child.setParent(self)

    def getAll(self, alls: builtins.list[AbstractSyntaxNode]) -> None:
        """
        このノードから深さ優先で全子孫を渡された一覧へ追加する。
        :param alls: 走査したノードを追加する一覧。
        """
        alls.append(self)
        for child in self.children():
            child.getAll(alls)

    def ancestors(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノード自身から親をたどった祖先の一覧を返す。
        :return: 自身から親へたどったノード一覧。
        """
        result = []
        node = self
        while node is not None:
            result.append(node)
            node = node.parent
        return result

    def ancestorBlocks(self) -> builtins.list[BlockStatement]:
        """
        自身と祖先のうち、BlockStatementに該当するものだけを返す。
        :return: 自身と祖先のBlockStatement一覧。
        """
        return [node for node in self.ancestors() if isinstance(node, BlockStatement)]


class TypeExpression(AbstractSyntaxNode):
    """型名と型引数を保持する構文木。型名の解決は意味解析が担当する。"""
    name: str  # 宣言または解決する名前。
    typeArguments: builtins.list[TypeExpression]  # 型引数の一覧。Noneは空の一覧を指定する。

    def __init__(self, name: str, typeArguments: builtins.list[TypeExpression] | None = None) -> None:
        """
        型名と型引数を保持する。型名はここでは解決しない。
        :param name: 宣言または解決する名前。
        :param typeArguments: 型引数の一覧。Noneは空の一覧を指定する。
        """
        super().__init__()
        self.name = name
        self.typeArguments = [] if typeArguments is None else typeArguments

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        型引数を親参照の設定と木の走査へ含める。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return self.typeArguments

    def toString(self) -> str:
        """
        単純名またはName[T1, T2]を生成し、値の添字式へは変換しない。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        if self.name == "":
            return "[" + ", ".join(item.toString() for item in self.typeArguments) + "]"
        return self.name + ("[" + ", ".join(item.toString() for item in self.typeArguments) + "]" if self.typeArguments else "")


class Term(AbstractSyntaxNode):
    """値・変数参照・演算・呼出しの基底。"""

    def precedence(self) -> int:
        """
        原子式は最も強く結合する。
        :return: 式の結合の強さ。
        """
        return 14

    def isApp(self, fncName: str) -> bool:
        """
        指定した関数名または演算子名のAppであるかを調べる。
        :param fncName: 照合する関数名または演算子名。
        :return: 条件を満たすかを示す判定結果。
        """
        return isinstance(self, App) and self.fncName() == fncName

    def isAssignmentApp(self) -> bool:
        """
        単純代入または複合代入を表すAppであるかを調べる。
        :return: 条件を満たすかを示す判定結果。
        """
        return isinstance(self, App) and isAssignmentToken(self.fncName())


class ConstNum(Term):
    """数値リテラル。負号は単項演算のAppとして保持する。"""
    value: int | float  # 数値リテラルの原文をNumberで変換した値。
    text: str  # 符号を含めずに保持する数値リテラルの原文。

    def __init__(self, text: str) -> None:
        """
        ConstNumの値と親参照を初期化する。
        :param text: 処理する元の文字列。
        """
        super().__init__()
        self.text = text
        clean = text.replace("_", "")
        self.value = float(clean) if any(c in clean.lower() for c in ".e") and not clean.lower().startswith(("0x", "0b", "0o")) else int(clean, 0) if clean.lower().startswith(("0x", "0b", "0o")) else int(clean)

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.text


class Str(Term):
    """通常文字列。textは引用符を除いた原文で、エスケープは未解釈。"""
    text: str  # 引用符を除き、エスケープを解釈せず保持する文字列の原文。
    literalText: str | None  # 引用符・接頭辞を含む原文。f文字列の断片ではNone。

    def __init__(self, text: str) -> None:
        """
        Strの値と親参照を初期化する。
        :param text: 処理する元の文字列。
        """
        super().__init__()
        self.text = text
        self.literalText = None

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.literalText if self.literalText is not None else repr(self.text)


class RefVar(Term):
    """名前参照。True・False・Noneも予約された名前として保持する。"""
    name: str  # 表示・保存・名前解決に使用する名前。

    def __init__(self, name: str) -> None:
        """
        RefVarの値と親参照を初期化する。
        :param name: 宣言または解決する名前。
        """
        super().__init__()
        self.name = name

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.name


class KeywordArgument(Term):
    """呼出しのキーワード引数。名前は変数参照ではなく、子ノードは値の式だけとする。"""
    name: str  # キーワードの識別名。
    value: Term  # 引数の値となる式。

    def __init__(self, name: str, value: Term) -> None:
        """
        引数名と未評価の値の式を保持する。
        :param name: 宣言または解決する名前。
        :param value: 対象の値または式。
        """
        super().__init__()
        self.name = name
        self.value = value

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        値の式だけをスコープ走査へ渡す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.value]

    def toString(self) -> str:
        """
        元の引数名と値を再文字列化する。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.name + "=" + self.value.toString()


class App(Term):
    """演算・呼出し・属性・複数添字・リスト・タプルを共通の形で保持する。"""
    comparisonOperators: builtins.list[str]  # comparisonOperatorsに対応する値。
    fnc: RefVar  # 演算子または呼出し名を保持する名前参照。
    args: builtins.list[Term]  # 関数の引数または演算の項を宣言・出現順で保持する一覧。

    def __init__(self, fnc: RefVar, args: builtins.list[Term]) -> None:
        """
        Appの値と親参照を初期化する。
        :param fnc: 関数名または演算子名を保持する参照。
        :param args: ソース順の引数一覧。
        """
        super().__init__()
        self.fnc = fnc
        self.args = args
        self.comparisonOperators = []

    def fncName(self) -> str:
        """
        演算子または呼出し先の識別名を返す。
        :return: 参照が保持する関数名または演算子名。
        """
        return self.fnc.name

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.fnc, *self.args]

    def precedence(self) -> int:
        """
        括弧を補う判定に使用する、この式の結合の強さを返す。
        :return: 式の結合の強さ。
        """
        name = self.fncName()
        if isAssignmentToken(name):
            return 0
        if name in {"<conditional>", "<lambda>"}:
            return 1
        if name == "not":
            return 3
        if name == "<compare>":
            return 4
        if len(self.args) == 1 and name in {"+", "-", "~"}:
            return 11
        if name in {"[]", ",", "{}", "<set>"}:
            return 14
        return binaryPrecedence.get(name, 13)

    def source(self) -> str:
        """
        演算子の結合順と子の優先順位を保って、Appの原文表現を組み立てる。
        :return: この呼出し・演算式のソース表現。
        """
        name = self.fncName()
        args = self.args
        if name in {"[]", "{}", "<set>"}:
            opening = "[" if name == "[]" else "{"
            closing = "]" if name == "[]" else "}"
            if len(args) == 1 and isinstance(args[0], App) and args[0].fncName() == "<generator>":
                contents = args[0].toString()[1:-1]
            else:
                contents = ", ".join(arg.toString() for arg in args)
            return opening + contents + closing
        if name == ":":
            return args[0].toString() + ": " + args[1].toString()
        if name == "<slice>":
            parts = ["" if isinstance(arg, RefVar) and arg.name == "None" else arg.toString() for arg in args]
            return ":".join(parts[:2] if parts[2] == "" else parts)
        if name == "<conditional>":
            return formatOperand(args[0], 2) + " if " + args[1].toString() + " else " + args[2].toString()
        if name == "<lambda>":
            assert isinstance(args[0], App), "lambdaの仮引数は一覧で保持します"
            return "lambda " + ", ".join(arg.toString() for arg in args[0].args) + ": " + args[1].toString()
        if len(args) == 1 and name in {"*", "**"}:
            return name + formatOperand(args[0], 2)
        if name == ",":
            return "(" + ", ".join(arg.toString() for arg in args) + ("," if len(args) == 1 else "") + ")"
        if name == "()":
            return formatOperand(args[0], 13) + "(" + ", ".join(arg.toString() for arg in args[1:]) + ")"
        if name == "<generator>":
            text = args[0].toString() + " for " + args[1].toString() + " in " + args[2].toString()
            for clause in args[3:]:
                assert isinstance(clause, App), "生成式の後続節はAppで保持します"
                if clause.fncName() == "<filter>":
                    text += " if " + clause.args[0].toString()
                else:
                    text += " for " + clause.args[0].toString() + " in " + clause.args[1].toString()
            return "(" + text + ")"
        if name == ".":
            base = "(" + args[0].toString() + ")" if isinstance(args[0], ConstNum) else formatOperand(args[0], 13)
            return base + "." + args[1].toString()
        if name == indexOpr:
            return formatOperand(args[0], 13) + "[" + ", ".join(arg.toString() for arg in args[1:]) + "]"
        if name == "<compare>":
            return formatOperand(args[0], 4, True) + "".join(" " + op + " " + formatOperand(arg, 4, True) for op, arg in zip(self.comparisonOperators, args[1:]))
        if name == "not":
            return "not " + formatOperand(args[0], 3)
        if name == "**":
            return formatOperand(args[0], 12, True) + " ** " + formatOperand(args[1], 11)
        if len(args) == 1 and name in {"+", "-", "~"}:
            return name + formatOperand(args[0], 11)
        if isAssignmentToken(name):
            return args[0].toString() + " " + name + " " + args[1].toString()
        if name in binaryPrecedence:
            p = self.precedence()
            return formatOperand(args[0], p, p == 4) + " " + name + " " + formatOperand(args[1], p, True)
        if name == 'f"':
            parts = []
            for arg in args:
                if isinstance(arg, Str):
                    parts.append(arg.text)
                elif isinstance(arg, App) and arg.fncName() == "@format":
                    formatText = arg.args[1]
                    if not isinstance(formatText, Str):
                        raise TypeError("書式指定には文字列ノードが必要です")
                    parts.append("{" + arg.args[0].toString() + ":" + formatText.text + "}")
                else:
                    parts.append("{" + arg.toString() + "}")
            return 'f"' + "".join(parts) + '"'
        return self.fnc.toString() + "(" + ", ".join(arg.toString() for arg in args) + ")"

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.source()


class Statement(AbstractSyntaxNode):
    """文の基底。import・例外処理等の式・本体・後続節も保持する。"""
    moduleName: str | None  # from/import文が参照するモジュール名。通常の文では未指定。
    imports: builtins.list[_StatementImportsItem]  # importする対象名と任意の別名を保持する一覧。
    importLevel: int  # 相対importの先頭のドット数。絶対importは0。
    keyword: str  # 文の種類。

    def __init__(self, keyword: str = "") -> None:
        """
        Statementの値と親参照を初期化する。
        :param keyword: 文を区別するキーワード。
        """
        super().__init__()
        self.keyword = keyword
        self.moduleName = None
        self.imports = []
        self.importLevel = 0
        self.terms: builtins.list[Term] = []
        self.blocks: builtins.list[BlockStatement] = []
        self.clauses: builtins.list[Statement] = []
        self.bindingName: str | None = None

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """文が保持する式・本体・後続節を返す。

        :return: 元の順序に対応する子ノード。
        """
        return [*self.terms, *self.blocks, *self.clauses]

    def isAssignmentCall(self) -> bool:
        """
        この式文が代入のAppを持つかを調べる。
        :return: 条件を満たすかを示す判定結果。
        """
        return isinstance(self, CallStatement) and self.app.isAssignmentApp()

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        if self.keyword != "import":
            text = self.keyword
            if self.terms:
                separator = " from " if self.keyword == "raise" else ", "
                text += " " + separator.join(term.toString() for term in self.terms)
            if self.bindingName is not None:
                text += " as " + self.bindingName
            if self.blocks:
                text += ":\n" + formatSuite(self.blocks[0])
            for clause in self.clauses:
                text += "\n" + clause.toString()
            return text
        names = ", ".join(item.name + (" as " + item.alias if item.alias else "") for item in self.imports)
        prefix = "from " + "." * self.importLevel + (self.moduleName or "") + " " if self.moduleName is not None or self.importLevel else ""
        return prefix + "import " + names


class TypedDeclarationStatement(Statement):
    """formalのname: Typeまたはname: Type = value。局所変数・大域変数・フィールドの宣言を表す。"""
    name: str  # 宣言または解決する名前。
    annotation: TypeExpression  # 宣言に付いた型注釈。
    value: Term | None  # 省略できる初期値。

    def __init__(self, name: str, annotation: TypeExpression, value: Term | None = None) -> None:
        """
        名前・注釈・任意の初期値を保持する。初期値を省略しても初期化済みにはしない。
        :param name: 宣言または解決する名前。
        :param annotation: 宣言に付いた型注釈。
        :param value: 対象の値または式。
        """
        super().__init__()
        self.name = name
        self.annotation = annotation
        self.value = value
        self.target: Term | None = None

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        型注釈と任意の初期値を、元の順に返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return ([self.target] if self.target is not None else []) + [self.annotation] + ([self.value] if self.value is not None else [])

    def toString(self) -> str:
        """
        型引数と初期値の有無を保って宣言を再生成する。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        name = self.target.toString() if self.target is not None else self.name
        return name + ": " + self.annotation.toString() + (" = " + self.value.toString() if self.value is not None else "")


class CallStatement(Statement):
    """Pythonの式文・代入文。appは呼出し以外の式も保持できる。"""
    app: Term  # 式文または代入文の本体となる式。

    def __init__(self, app: Term) -> None:
        """
        CallStatementの値と親参照を初期化する。
        :param app: 対象の呼出し式または演算式。
        """
        super().__init__()
        self.app = app

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.app]

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.app.toString()


class GlobalStatement(Statement):
    """global文の名前と元位置を保持する。束縛・宣言順の共通契約はglobal-scope.tsを参照する。"""
    names: builtins.list[Variable]  # global文で宣言した名前と、それぞれの元位置。

    def __init__(self, names: builtins.list[Variable]) -> None:
        """
        GlobalStatementの値と親参照を初期化する。
        :param names: 宣言された名前の一覧。
        """
        super().__init__()
        self.names = names

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return builtins.list(self.names)

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return "global " + ", ".join(item.name for item in self.names)


class ReturnStatement(Statement):
    """値を返す、または暗黙のNoneを返すreturn文。"""
    value: Term | None  # returnに明示された式。値なしreturnではundefined。

    def __init__(self, value: Term | None) -> None:
        """
        ReturnStatementの値と親参照を初期化する。
        :param value: 対象の値または式。
        """
        super().__init__()
        self.value = value

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.value] if self.value is not None else []

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return "return" + (" " + self.value.toString() if self.value is not None else "")


class BlockStatement(Statement):
    """ソース順の文列。Pythonではブロックごとの変数スコープは作らない。"""
    statements: builtins.list[Statement]  # ブロック内に出現した順の文一覧。

    def __init__(self, statements: builtins.list[Statement]) -> None:
        """
        BlockStatementの値と親参照を初期化する。
        :param statements: ソース順の文一覧。
        """
        super().__init__()
        self.statements = statements

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return builtins.list(self.statements)

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return "\n".join(statement.toString() for statement in self.statements)


class IfStatement(Statement):
    """条件式とif・elif・elseの文列を持つ分岐文。"""
    condition: Term  # 分岐または繰返しで評価する条件式。
    ifBlock: BlockStatement  # if条件が真のときに実行する文列。
    elseIf: IfStatement | None  # 後続のelifを表す入れ子の分岐ノード。
    elseBlock: BlockStatement | None  # 全条件が偽のときの文列。elseがなければundefined。

    def __init__(
        self,
        condition: Term,
        ifBlock: BlockStatement,
        elseIf: IfStatement | None = None,
        elseBlock: BlockStatement | None = None,
    ) -> None:
        """
        IfStatementの値と親参照を初期化する。
        :param condition: 分岐または繰返しの条件式。
        :param ifBlock: 条件成立時の文列。
        :param elseIf: 続くelif。存在しない場合はNone。
        :param elseBlock: elseの文列。存在しない場合はNone。
        """
        super().__init__()
        self.condition = condition
        self.ifBlock = ifBlock
        self.elseIf = elseIf
        self.elseBlock = elseBlock

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.condition, self.ifBlock] + ([self.elseIf] if self.elseIf is not None else []) + ([self.elseBlock] if self.elseBlock is not None else [])

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        source = "if " + self.condition.toString() + ":\n" + formatSuite(self.ifBlock)
        if self.elseIf is not None:
            source += "\nel" + self.elseIf.toString()
        if self.elseBlock is not None:
            source += "\nelse:\n" + formatSuite(self.elseBlock)
        return source


class WhileStatement(Statement):
    """条件式と本体の文列を持つwhile文。"""
    condition: Term  # 分岐または繰返しで評価する条件式。
    block: BlockStatement  # このスコープまたは制御文が所有する本体の文列。

    def __init__(self, condition: Term, block: BlockStatement) -> None:
        """
        WhileStatementの値と親参照を初期化する。
        :param condition: 分岐または繰返しの条件式。
        :param block: 対象の文列。
        """
        super().__init__()
        self.condition = condition
        self.block = block

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.condition, self.block, *self.clauses]

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        text = "while " + self.condition.toString() + ":\n" + formatSuite(self.block)
        for clause in self.clauses:
            text += "\n" + clause.toString()
        return text


class Variable(AbstractSyntaxNode):
    """関数の仮引数とforの束縛先。型注釈は評価せず、名前と位置を保持する。"""
    annotation: TypeExpression | None  # 仮引数の型注釈。単純名と型引数を同じASTで扱い、実行時の名前参照にはしない。
    defaultValue: Term | None  # 宣言された既定値の式。未評価で保持する。
    parameterKind: Literal["positional", "keywordOnly", "vararg", "kwarg"]  # 仮引数の指定方法。
    name: str  # 表示・保存・名前解決に使用する名前。

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        型注釈にも元位置と親参照を設定する。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return ([self.annotation] if self.annotation is not None else []) + ([self.defaultValue] if self.defaultValue is not None else [])

    def __init__(self, name: str) -> None:
        """
        Variableの値と親参照を初期化する。
        :param name: 宣言または解決する名前。
        """
        super().__init__()
        self.name = name
        self.annotation = None
        self.defaultValue = None
        self.parameterKind = "positional"

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        prefix = "*" if self.parameterKind == "vararg" else "**" if self.parameterKind == "kwarg" else ""
        return prefix + self.name + (": " + self.annotation.toString() if self.annotation is not None else "") + (" = " + self.defaultValue.toString() if self.defaultValue is not None else "")


class ForStatement(Statement):
    """Pythonのfor ... in ...。listにはrange等の呼出しも保持できる。"""
    initializer: Variable | Term  # 制御変数またはアンパックする対象。
    list: Term  # for文が反復する対象の式。
    block: BlockStatement  # このスコープまたは制御文が所有する本体の文列。

    def __init__(self, initializer: Variable | Term, list: Term, block: BlockStatement) -> None:
        """
        ForStatementの値と親参照を初期化する。
        :param initializer: for文の制御変数。
        :param list: for文の走査対象の式。
        :param block: 対象の文列。
        """
        super().__init__()
        self.initializer = initializer
        self.list = list
        self.block = block

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.initializer, self.list, self.block, *self.clauses]

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        name = self.initializer.name if isinstance(self.initializer, Variable) else self.initializer.toString()
        text = "for " + name + " in " + self.list.toString() + ":\n" + formatSuite(self.block)
        for clause in self.clauses:
            text += "\n" + clause.toString()
        return text


class Fn(Statement):
    """Pythonのdefは実行順を保つため、文列中にも保持する。"""
    asynchronous: bool  # Remoteの応答をFutureで受ける宣言。コルーチン・awaitの実行機構は含まない。
    decorators: builtins.list[Term]  # デコレーターの式。対象コードを実行せずに保持する。
    returnAnnotation: TypeExpression | None  # 戻り値の型注釈。意味解析が型引数と使用位置も検証する。
    name: str  # 表示・保存・名前解決に使用する名前。
    args: builtins.list[Variable]  # 宣言順に保持する仮引数名の一覧。
    block: BlockStatement  # このスコープまたは制御文が所有する本体の文列。

    def __init__(self, name: str, args: builtins.list[Variable], block: BlockStatement) -> None:
        """
        Fnの値と親参照を初期化する。
        :param name: 宣言または解決する名前。
        :param args: ソース順の引数一覧。
        :param block: 対象の文列。
        """
        super().__init__()
        self.name = name
        self.args = args
        self.block = block
        self.asynchronous = False
        self.decorators = []
        self.returnAnnotation = None

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [*self.decorators, *self.args, *([self.returnAnnotation] if self.returnAnnotation is not None else []), self.block]

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        args = []
        for argument in self.args:
            if argument.parameterKind == "keywordOnly" and not any(arg.startswith("*") for arg in args):
                args.append("*")
            args.append(argument.toString())
        result = " -> " + self.returnAnnotation.toString() if self.returnAnnotation is not None else ""
        decorators = "".join("@" + decorator.toString() + "\n" for decorator in self.decorators)
        return decorators + ("async " if self.asynchronous else "") + "def " + self.name + "(" + ", ".join(args) + ")" + result + ":\n" + formatSuite(self.block)


class ClassDefinition(Statement):
    """ユーザークラスの宣言。機器APIのクラスとは異なり、元ソースのメソッド本体を保持する。"""
    remote: bool  # Remoteを公開対象の印として保持する。
    name: str  # 宣言されたクラス名。
    block: BlockStatement  # メソッド等をソース順に保持するクラス本体。

    def __init__(self, name: str, block: BlockStatement) -> None:
        """
        クラス名と本体を保持する。
        :param name: 宣言または解決する名前。
        :param block: 対象の文列。
        """
        super().__init__()
        self.name = name
        self.block = block
        self.remote = False
        self.baseClasses: builtins.list[TypeExpression] = []

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        基底クラスと本体の親子関係を保持する。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [*self.baseClasses, self.block]

    def toString(self) -> str:
        """
        クラス本体を1段字下げして再文字列化する。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        bases = ", ".join(base.toString() for base in self.baseClasses)
        if self.remote:
            bases = "Remote" + (", " + bases if bases else "")
        return "class " + self.name + ("(" + bases + ")" if bases else "") + ":\n" + formatSuite(self.block)


class Domain(AbstractSyntaxNode):
    """モジュール全体の文列と、その直下の関数定義への参照。"""
    block: BlockStatement  # このスコープまたは制御文が所有する本体の文列。

    def __init__(self, block: BlockStatement) -> None:
        """
        Domainの値と親参照を初期化する。
        :param block: 対象の文列。
        """
        super().__init__()
        self.block = block

    def fns(self) -> builtins.list[Fn]:
        """
        このスコープの直下に宣言された関数だけを取り出す。
        :return: このスコープ直下の関数宣言一覧。
        """
        return [item for item in self.block.statements if isinstance(item, Fn)]

    def children(self) -> builtins.list[AbstractSyntaxNode]:
        """
        このノードが直接所有する子ノードを構文上の順序で返す。
        :return: 構文上の順序に並べた直接の子ノード一覧。
        """
        return [self.block]

    def toString(self) -> str:
        """
        この構文木をPythonのソース表現へ変換し、必要な括弧・字下げを補う。
        :return: 必要な括弧・字下げを含むPythonソース表現。
        """
        return self.block.toString() + ("\n" if self.block.statements else "")


class Module(Domain):
    """元ソースを保持するPythonプログラムの最外側スコープ。"""
    source: str | None  # charPosに対応する元のPythonソース。parsePythonで設定する。
    sourcePath: Path | None  # 相対importの基準と診断に使う元ファイル。
    isStub: bool  # .pyiの宣言専用モジュールかを示す。コードを実行しない。
    profile: PythonLanguageProfile  # 構文を読み取る言語プロファイル。

    def __init__(self, block: BlockStatement, profile: PythonLanguageProfile = "standard") -> None:
        """
        文列と解析プロファイルを保持する。既存の構築方法ではstandardを使う。
        :param block: 対象の文列。
        :param profile: 構文を読み取る言語プロファイル。
        """
        super().__init__(block)
        self.profile = profile
        self.source = None
        self.sourcePath = None
        self.isStub = False
