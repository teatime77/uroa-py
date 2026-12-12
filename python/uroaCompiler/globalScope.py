"""同じスコープのglobal宣言を収集し、宣言順と仮引数との衝突を検査する。
"""

from __future__ import annotations

from collections.abc import Callable, Sequence
from .syntax import (AbstractSyntaxNode, App, BlockStatement, CallStatement, ClassDefinition,
    Fn, ForStatement, GlobalStatement, IfStatement, KeywordArgument, RefVar, ReturnStatement,
    Statement, Term, TypedDeclarationStatement, Variable, WhileStatement)


def collectScopeGlobals(
    block: BlockStatement,
    parameters: Sequence[Variable],
    report: Callable[[AbstractSyntaxNode, str], None],
) -> set[str]:
    """
    同じスコープのglobal名を収集する。if・while等の内側も含め、関数・クラスの本体には入らない。
    :param block: 対象の文列。
    :param parameters: 宣言順の仮引数一覧。
    :param report: 元ノードと診断メッセージを受け取る関数。
    :return: 仮引数と衝突する名前を除いたglobal名の集合。
    """
    globals = set()
    parameterNames = {parameter.name for parameter in parameters}
    seen = set()

    def expression(term: Term) -> None:
        """式内で使われる変数名を記録する。

        :param term: 走査する式。
        """
        if isinstance(term, RefVar):
            seen.add(term.name)
        elif isinstance(term, KeywordArgument):
            expression(term.value)
        elif isinstance(term, App):
            if term.fncName() == ".":
                expression(term.args[0])
                return
            if term.fncName().isidentifier():
                seen.add(term.fncName())
            for argument in term.args:
                expression(argument)

    def statement(node: AbstractSyntaxNode) -> None:
        """関数・クラスの本体を除き、同じスコープの宣言順を検査する。

        :param node: 走査する文またはブロック。
        """
        if isinstance(node, GlobalStatement):
            for item in node.names:
                if item.name in parameterNames:
                    report(item, "仮引数をglobal宣言できません: " + item.name)
                else:
                    if item.name in seen:
                        report(item, "global宣言より前に参照または代入されています: " + item.name)
                    globals.add(item.name)
        elif isinstance(node, (Fn, ClassDefinition)):
            seen.add(node.name)
        elif isinstance(node, TypedDeclarationStatement):
            if node.target is None:
                seen.add(node.name)
            else:
                expression(node.target)
            if node.value is not None:
                expression(node.value)
        elif isinstance(node, CallStatement):
            expression(node.app)
        elif isinstance(node, ReturnStatement) and node.value is not None:
            expression(node.value)
        elif isinstance(node, IfStatement):
            expression(node.condition)
            statement(node.ifBlock)
            if node.elseIf is not None:
                statement(node.elseIf)
            if node.elseBlock is not None:
                statement(node.elseBlock)
        elif isinstance(node, WhileStatement):
            expression(node.condition)
            statement(node.block)
        elif isinstance(node, ForStatement):
            expression(node.list)
            if isinstance(node.initializer, Variable):
                seen.add(node.initializer.name)
            else:
                expression(node.initializer)
            statement(node.block)
        elif isinstance(node, BlockStatement):
            for child in node.statements:
                statement(child)
        elif isinstance(node, Statement) and node.keyword == "import":
            seen.update(item.alias or (item.name.split(".")[0] if node.moduleName is None else item.name) for item in node.imports)
        elif isinstance(node, Statement):
            for term in node.terms:
                expression(term)
            for body in node.blocks:
                statement(body)
            if node.bindingName is not None:
                seen.add(node.bindingName)
        if isinstance(node, Statement):
            for clause in node.clauses:
                statement(clause)

    statement(block)
    return globals
