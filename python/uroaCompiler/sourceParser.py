"""CPythonの構文読取りを、既存の位置付き構文木へ対応付ける。

対象ソースをコンパイル・import・実行しない。CPythonのASTを保持することで、
内包表記・例外処理・デコレーター等の情報を意味解析まで失わずに渡す。
"""
from __future__ import annotations

import ast

from .syntax import (
    AbstractSyntaxNode, BlockStatement, CallStatement, ClassDefinition, ConstNum,
    Fn, GlobalStatement, IfStatement, Module, RefVar, ReturnStatement,
    Statement, Str, Term, TypeExpression, TypedDeclarationStatement, Variable,
    WhileStatement, ForStatement, _StatementImportsItem,
    PythonLanguageProfile,
)


class PythonExpression(Term):
    """従来の式クラスに収まらないPython構文を保持する。"""
    pythonNode: ast.AST

    def __init__(self, node: ast.AST, children: list[AbstractSyntaxNode]) -> None:
        """元の構文と直接の子ノードを保持する。

        :param node: CPythonが読み取った構文。
        :param children: 同じソース位置へ対応付けた子ノード。
        """
        super().__init__()
        self.pythonNode = node
        self.nodes = children

    @property
    def children(self) -> list[AbstractSyntaxNode]:
        """直接の子ノードを返す。

        :return: 元の構文順の子ノード。
        """
        return self.nodes

    def toString(self) -> str:
        """保持している構文をソース表現へ戻す。

        :return: CPythonのASTから生成したソース表現。
        """
        return ast.unparse(self.pythonNode)


class PythonStatement(Statement):
    """従来の文クラスに収まらないPython構文を保持する。"""
    pythonNode: ast.AST

    def __init__(self, node: ast.AST, children: list[AbstractSyntaxNode]) -> None:
        """元の構文と直接の子ノードを保持する。

        :param node: CPythonが読み取った構文。
        :param children: 同じソース位置へ対応付けた子ノード。
        """
        super().__init__()
        self.pythonNode = node
        self.nodes = children

    @property
    def children(self) -> list[AbstractSyntaxNode]:
        """直接の子ノードを返す。

        :return: 元の構文順の子ノード。
        """
        return self.nodes

    def toString(self) -> str:
        """保持している構文をソース表現へ戻す。

        :return: CPythonのASTから生成したソース表現。
        """
        return ast.unparse(self.pythonNode)


class PythonSourceParser:
    """CPython ASTと従来の構文木の対応表を作る。"""

    def __init__(self, source: str, profile: PythonLanguageProfile) -> None:
        """元ソースと位置変換の情報を保持する。

        :param source: 読み取るソース。
        :param profile: 構文木に保持する言語プロファイル。
        """
        self.source = source
        self.profile = profile
        self.lines = source.splitlines(keepends=True)
        self.offsets = [0]
        for line in self.lines:
            self.offsets.append(self.offsets[-1] + len(line.encode('utf-16-le')) // 2)
        self.nodes: dict[ast.AST, AbstractSyntaxNode] = {}

    def position(self, node: ast.AST) -> int:
        """CPythonのUTF-8列位置を既存のUTF-16位置へ変換する。

        :param node: 元位置を持つCPythonのノード。
        :return: UTF-16単位のソース位置。
        """
        row = getattr(node, 'lineno', 1)
        column = getattr(node, 'col_offset', 0)
        if row > len(self.lines):
            return self.offsets[-1]
        prefix = self.lines[row - 1].encode('utf-8')[:column].decode('utf-8')
        return self.offsets[row - 1] + len(prefix.encode('utf-16-le')) // 2

    def annotation(self, node: ast.expr) -> TypeExpression:
        """複合型注釈を情報を失わずに保持する。

        :param node: 元の型注釈。
        :return: 原文表現とCPython ASTを持つ注釈。
        """
        result = TypeExpression(ast.unparse(node))
        result.charPos = self.position(node)
        result.pythonNode = node
        self.nodes[node] = result
        return result

    def block(self, nodes: list[ast.stmt]) -> BlockStatement:
        """文の一覧を既存のブロックへ変換する。

        :param nodes: 元の文列。
        :return: 同じ順序の構文木を持つブロック。
        """
        return BlockStatement([self.statement(node) for node in nodes])

    def term(self, node: ast.expr) -> Term:
        """式の構文をTermへ変換する。

        :param node: 元の式。
        :return: 位置付きの式ノード。
        :raises TypeError: 式以外へ変換された場合。
        """
        result = self.convert(node)
        if not isinstance(result, Term):
            raise TypeError('式ノードが必要です')
        return result

    def statement(self, node: ast.stmt) -> Statement:
        """文の構文をStatementへ変換する。

        :param node: 元の文。
        :return: 位置付きの文ノード。
        :raises TypeError: 文以外へ変換された場合。
        """
        result = self.convert(node)
        if not isinstance(result, Statement):
            raise TypeError('文ノードが必要です')
        return result

    def convert(self, node: ast.AST) -> AbstractSyntaxNode:
        """Python構文を同名の既存ノードまたは情報保持用ノードへ変換する。

        :param node: 変換するCPythonのノード。
        :return: 元位置と元ノードを持つ構文木。
        """
        cached = self.nodes.get(node)
        if cached is not None:
            return cached
        if isinstance(node, ast.Name):
            result = RefVar(node.id)
        elif isinstance(node, ast.Constant):
            if node.value is None or isinstance(node.value, bool) or node.value is Ellipsis:
                result = RefVar(repr(node.value))
            elif isinstance(node.value, (int, float)):
                result = ConstNum(ast.get_source_segment(self.source, node) or repr(node.value))
            elif isinstance(node.value, str):
                result = Str(node.value)
                result.literalText = ast.get_source_segment(self.source, node)
            else:
                result = PythonExpression(node, [])
        elif isinstance(node, ast.Expr):
            result = CallStatement(self.term(node.value))
        elif isinstance(node, ast.Return):
            result = ReturnStatement(self.term(node.value) if node.value is not None else None)
        elif isinstance(node, ast.Global):
            result = GlobalStatement([Variable(name) for name in node.names])
        elif isinstance(node, (ast.Import, ast.ImportFrom)):
            result = Statement('import')
            if isinstance(node, ast.ImportFrom):
                result.moduleName = node.module or ''
                result.importLevel = node.level
            result.imports = [_StatementImportsItem(name=item.name, alias=item.asname) for item in node.names]
        elif isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            declarations = []
            positional = [*node.args.posonlyargs, *node.args.args]
            defaults = [None] * (len(positional) - len(node.args.defaults)) + list(node.args.defaults)
            arguments = list(zip(positional, defaults)) + list(zip(node.args.kwonlyargs, node.args.kw_defaults))
            for index, (argument, default) in enumerate(arguments):
                declaration = Variable(argument.arg)
                declaration.charPos = self.position(argument)
                declaration.pythonNode = argument
                declaration.annotation = self.annotation(argument.annotation) if argument.annotation is not None else None
                declaration.defaultValue = self.term(default) if default is not None else None
                declaration.parameterKind = 'keywordOnly' if index >= len(positional) else 'positional'
                declarations.append(declaration)
                self.nodes[argument] = declaration
            for argument, kind in [(node.args.vararg, 'vararg'), (node.args.kwarg, 'kwarg')]:
                if argument is not None:
                    declaration = Variable(argument.arg)
                    declaration.annotation = self.annotation(argument.annotation) if argument.annotation is not None else None
                    declaration.parameterKind = kind
                    declaration.pythonNode = argument
                    declarations.append(declaration)
            result = Fn(node.name, declarations, self.block(node.body))
            result.asynchronous = isinstance(node, ast.AsyncFunctionDef)
            result.returnAnnotation = self.annotation(node.returns) if node.returns is not None else None
            result.decorators = [self.term(item) for item in node.decorator_list]
        elif isinstance(node, ast.ClassDef):
            result = ClassDefinition(node.name, self.block(node.body))
            result.baseClasses = [self.annotation(item) for item in node.bases]
            result.remote = any(isinstance(item, ast.Name) and item.id == 'Remote' for item in node.bases)
        elif isinstance(node, ast.If):
            result = IfStatement(self.term(node.test), self.block(node.body), None,
                                 self.block(node.orelse) if node.orelse else None)
        elif isinstance(node, ast.While):
            if node.orelse:
                result = PythonStatement(node, [self.convert(item) for item in ast.iter_child_nodes(node)])
            else:
                result = WhileStatement(self.term(node.test), self.block(node.body))
        elif isinstance(node, ast.For) and isinstance(node.target, ast.Name) and not node.orelse:
            result = ForStatement(Variable(node.target.id), self.term(node.iter), self.block(node.body))
        elif isinstance(node, ast.AnnAssign) and isinstance(node.target, ast.Name):
            result = TypedDeclarationStatement(node.target.id, self.annotation(node.annotation),
                                               self.term(node.value) if node.value is not None else None)
        elif isinstance(node, (ast.Pass, ast.Break, ast.Continue)):
            result = Statement('pass' if isinstance(node, ast.Pass) else 'break' if isinstance(node, ast.Break) else 'continue')
        else:
            children = [self.convert(item) for item in ast.iter_child_nodes(node)
                        if not isinstance(item, (ast.expr_context, ast.operator, ast.unaryop, ast.boolop, ast.cmpop))]
            result = PythonExpression(node, children) if isinstance(node, ast.expr) else PythonStatement(node, children)
        result.pythonNode = node
        result.charPos = self.position(node)
        self.nodes[node] = result
        return result

    def parseSource(self) -> Module:
        """コードを実行せず、完全なPython構文を読み取る。

        :return: CPython ASTと既存ノードへの対応表を持つモジュール。
        :raises SyntaxError: Python構文が不正な場合。
        """
        try:
            tree = ast.parse(self.source, type_comments=True)
        except SyntaxError as error:
            row = error.lineno or 1
            column = max(0, (error.offset or 1) - 1)
            line = self.lines[row - 1] if row <= len(self.lines) else ''
            position = self.offsets[min(row - 1, len(self.offsets) - 1)] + len(line[:column].encode('utf-16-le')) // 2
            raise SyntaxError(error.msg + ' (charPos=' + str(position) + ')') from error
        result = Module(self.block(tree.body), self.profile)
        result.source = self.source
        result.pythonTree = tree
        result.pythonNodes = self.nodes
        result.setParent()
        return result
