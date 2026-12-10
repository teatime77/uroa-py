"""自作Python専用のast宣言。CPythonのimportには使用しない。

コンパイラが利用する機能だけを宣言し、対象コードを実行せずに名前と型を解決する。
"""
from __future__ import annotations

from typing import Iterator, TypeVar, Literal, overload
T = TypeVar("T", bound=AST)
class AST:
    """ASTの属性と継承関係を表す解析専用の宣言。"""
    _fields: tuple[str, ...]
class expr(AST):
    """exprの属性と継承関係を表す解析専用の宣言。"""
    lineno: int
    col_offset: int
class stmt(AST):
    """stmtの属性と継承関係を表す解析専用の宣言。"""
    lineno: int
    col_offset: int
class Module(AST):
    """Moduleの属性と継承関係を表す解析専用の宣言。"""
    body: list[stmt]
class Expression(AST):
    """Expressionの属性と継承関係を表す解析専用の宣言。"""
    body: expr
class Name(expr):
    """Nameの属性と継承関係を表す解析専用の宣言。"""
    id: str
class Constant(expr):
    """Constantの属性と継承関係を表す解析専用の宣言。"""
    value: object
class Attribute(expr):
    """Attributeの属性と継承関係を表す解析専用の宣言。"""
    value: expr
    attr: str
class Expr(stmt):
    """Exprの属性と継承関係を表す解析専用の宣言。"""
    value: expr
class Return(stmt):
    """Returnの属性と継承関係を表す解析専用の宣言。"""
    value: expr | None
class Global(stmt):
    """Globalの属性と継承関係を表す解析専用の宣言。"""
    names: list[str]
class Nonlocal(stmt):
    """Nonlocalの属性と継承関係を表す解析専用の宣言。"""
    names: list[str]
class Import(stmt):
    """Importの属性と継承関係を表す解析専用の宣言。"""
    names: list[alias]
class ImportFrom(stmt):
    """ImportFromの属性と継承関係を表す解析専用の宣言。"""
    names: list[alias]
    module: str | None
    level: int
class alias(AST):
    """aliasの属性と継承関係を表す解析専用の宣言。"""
    name: str
    asname: str | None
class arg(AST):
    """argの属性と継承関係を表す解析専用の宣言。"""
    arg: str
    annotation: expr | None
    lineno: int
    col_offset: int
class arguments(AST):
    """argumentsの属性と継承関係を表す解析専用の宣言。"""
    posonlyargs: list[arg]
    args: list[arg]
    vararg: arg | None
    kwonlyargs: list[arg]
    kw_defaults: list[expr | None]
    kwarg: arg | None
    defaults: list[expr]
class FunctionDef(stmt):
    """FunctionDefの属性と継承関係を表す解析専用の宣言。"""
    name: str
    args: arguments
    body: list[stmt]
    decorator_list: list[expr]
    returns: expr | None
class AsyncFunctionDef(FunctionDef):
    """AsyncFunctionDefの属性と継承関係を表す解析専用の宣言。"""
    ...
class ClassDef(stmt):
    """ClassDefの属性と継承関係を表す解析専用の宣言。"""
    name: str
    bases: list[expr]
    keywords: list[keyword]
    body: list[stmt]
    decorator_list: list[expr]
class If(stmt):
    """Ifの属性と継承関係を表す解析専用の宣言。"""
    test: expr
    body: list[stmt]
    orelse: list[stmt]
class IfExp(expr):
    """IfExpの属性と継承関係を表す解析専用の宣言。"""
    test: expr
    body: expr
    orelse: expr
class While(stmt):
    """Whileの属性と継承関係を表す解析専用の宣言。"""
    test: expr
    body: list[stmt]
    orelse: list[stmt]
class For(stmt):
    """Forの属性と継承関係を表す解析専用の宣言。"""
    target: expr
    iter: expr
    body: list[stmt]
    orelse: list[stmt]
class AsyncFor(For):
    """AsyncForの属性と継承関係を表す解析専用の宣言。"""
    ...
class AnnAssign(stmt):
    """AnnAssignの属性と継承関係を表す解析専用の宣言。"""
    target: expr
    annotation: expr
    value: expr | None
class Assign(stmt):
    """Assignの属性と継承関係を表す解析専用の宣言。"""
    targets: list[expr]
    value: expr
class AugAssign(stmt):
    """AugAssignの属性と継承関係を表す解析専用の宣言。"""
    target: expr
    op: operator
    value: expr
class Pass(stmt):
    """Passの属性と継承関係を表す解析専用の宣言。"""
    ...
class Break(stmt):
    """Breakの属性と継承関係を表す解析専用の宣言。"""
    ...
class Continue(stmt):
    """Continueの属性と継承関係を表す解析専用の宣言。"""
    ...
class Raise(stmt):
    """Raiseの属性と継承関係を表す解析専用の宣言。"""
    exc: expr | None
    cause: expr | None
class Assert(stmt):
    """Assertの属性と継承関係を表す解析専用の宣言。"""
    test: expr
    msg: expr | None
class Delete(stmt):
    """Deleteの属性と継承関係を表す解析専用の宣言。"""
    targets: list[expr]
class With(stmt):
    """Withの属性と継承関係を表す解析専用の宣言。"""
    items: list[withitem]
    body: list[stmt]
class AsyncWith(With):
    """AsyncWithの属性と継承関係を表す解析専用の宣言。"""
    ...
class withitem(AST):
    """withitemの属性と継承関係を表す解析専用の宣言。"""
    context_expr: expr
    optional_vars: expr | None
class Try(stmt):
    """Tryの属性と継承関係を表す解析専用の宣言。"""
    body: list[stmt]
    handlers: list[ExceptHandler]
    orelse: list[stmt]
    finalbody: list[stmt]
class ExceptHandler(AST):
    """ExceptHandlerの属性と継承関係を表す解析専用の宣言。"""
    type: expr | None
    name: str | None
    body: list[stmt]
class BinOp(expr):
    """BinOpの属性と継承関係を表す解析専用の宣言。"""
    left: expr
    op: operator
    right: expr
class UnaryOp(expr):
    """UnaryOpの属性と継承関係を表す解析専用の宣言。"""
    op: unaryop
    operand: expr
class BoolOp(expr):
    """BoolOpの属性と継承関係を表す解析専用の宣言。"""
    op: boolop
    values: list[expr]
class Compare(expr):
    """Compareの属性と継承関係を表す解析専用の宣言。"""
    left: expr
    ops: list[cmpop]
    comparators: list[expr]
class Call(expr):
    """Callの属性と継承関係を表す解析専用の宣言。"""
    func: expr
    args: list[expr]
    keywords: list[keyword]
class keyword(AST):
    """keywordの属性と継承関係を表す解析専用の宣言。"""
    arg: str | None
    value: expr
class Subscript(expr):
    """Subscriptの属性と継承関係を表す解析専用の宣言。"""
    value: expr
    slice: expr
class Slice(expr):
    """Sliceの属性と継承関係を表す解析専用の宣言。"""
    lower: expr | None
    upper: expr | None
    step: expr | None
class List(expr):
    """Listの属性と継承関係を表す解析専用の宣言。"""
    elts: list[expr]
class Set(expr):
    """Setの属性と継承関係を表す解析専用の宣言。"""
    elts: list[expr]
class Tuple(expr):
    """Tupleの属性と継承関係を表す解析専用の宣言。"""
    elts: list[expr]
class Dict(expr):
    """Dictの属性と継承関係を表す解析専用の宣言。"""
    keys: list[expr | None]
    values: list[expr]
class Starred(expr):
    """Starredの属性と継承関係を表す解析専用の宣言。"""
    value: expr
class ListComp(expr):
    """ListCompの属性と継承関係を表す解析専用の宣言。"""
    elt: expr
    generators: list[comprehension]
class SetComp(ListComp):
    """SetCompの属性と継承関係を表す解析専用の宣言。"""
    ...
class GeneratorExp(ListComp):
    """GeneratorExpの属性と継承関係を表す解析専用の宣言。"""
    ...
class DictComp(expr):
    """DictCompの属性と継承関係を表す解析専用の宣言。"""
    key: expr
    value: expr
    generators: list[comprehension]
class comprehension(AST):
    """comprehensionの属性と継承関係を表す解析専用の宣言。"""
    target: expr
    iter: expr
    ifs: list[expr]
    is_async: int
class Lambda(expr):
    """Lambdaの属性と継承関係を表す解析専用の宣言。"""
    args: arguments
    body: expr
class JoinedStr(expr):
    """JoinedStrの属性と継承関係を表す解析専用の宣言。"""
    values: list[expr]
class FormattedValue(expr):
    """FormattedValueの属性と継承関係を表す解析専用の宣言。"""
    value: expr
    conversion: int
    format_spec: JoinedStr | None
class NamedExpr(expr):
    """NamedExprの属性と継承関係を表す解析専用の宣言。"""
    target: expr
    value: expr
class Await(expr):
    """Awaitの属性と継承関係を表す解析専用の宣言。"""
    value: expr
class Yield(expr):
    """Yieldの属性と継承関係を表す解析専用の宣言。"""
    value: expr | None
class YieldFrom(expr):
    """YieldFromの属性と継承関係を表す解析専用の宣言。"""
    value: expr
class expr_context(AST):
    """expr_contextの属性と継承関係を表す解析専用の宣言。"""
    ...
class operator(AST):
    """operatorの属性と継承関係を表す解析専用の宣言。"""
    ...
class unaryop(AST):
    """unaryopの属性と継承関係を表す解析専用の宣言。"""
    ...
class boolop(AST):
    """boolopの属性と継承関係を表す解析専用の宣言。"""
    ...
class cmpop(AST):
    """cmpopの属性と継承関係を表す解析専用の宣言。"""
    ...
class Add(operator):
    """Addの属性と継承関係を表す解析専用の宣言。"""
class Sub(operator):
    """Subの属性と継承関係を表す解析専用の宣言。"""
class Mult(operator):
    """Multの属性と継承関係を表す解析専用の宣言。"""
class Div(operator):
    """Divの属性と継承関係を表す解析専用の宣言。"""
class FloorDiv(operator):
    """FloorDivの属性と継承関係を表す解析専用の宣言。"""
class Mod(operator):
    """Modの属性と継承関係を表す解析専用の宣言。"""
class Pow(operator):
    """Powの属性と継承関係を表す解析専用の宣言。"""
class BitOr(operator):
    """BitOrの属性と継承関係を表す解析専用の宣言。"""
class BitAnd(operator):
    """BitAndの属性と継承関係を表す解析専用の宣言。"""
class BitXor(operator):
    """BitXorの属性と継承関係を表す解析専用の宣言。"""
class LShift(operator):
    """LShiftの属性と継承関係を表す解析専用の宣言。"""
class RShift(operator):
    """RShiftの属性と継承関係を表す解析専用の宣言。"""
class MatMult(operator):
    """MatMultの属性と継承関係を表す解析専用の宣言。"""
class Not(unaryop):
    """Notの属性と継承関係を表す解析専用の宣言。"""
class USub(unaryop):
    """USubの属性と継承関係を表す解析専用の宣言。"""
class UAdd(unaryop):
    """UAddの属性と継承関係を表す解析専用の宣言。"""
class Invert(unaryop):
    """Invertの属性と継承関係を表す解析専用の宣言。"""
class And(boolop):
    """Andの属性と継承関係を表す解析専用の宣言。"""
class Or(boolop):
    """Orの属性と継承関係を表す解析専用の宣言。"""
class Eq(cmpop):
    """Eqの属性と継承関係を表す解析専用の宣言。"""
class NotEq(cmpop):
    """NotEqの属性と継承関係を表す解析専用の宣言。"""
class Lt(cmpop):
    """Ltの属性と継承関係を表す解析専用の宣言。"""
class LtE(cmpop):
    """LtEの属性と継承関係を表す解析専用の宣言。"""
class Gt(cmpop):
    """Gtの属性と継承関係を表す解析専用の宣言。"""
class GtE(cmpop):
    """GtEの属性と継承関係を表す解析専用の宣言。"""
class In(cmpop):
    """Inの属性と継承関係を表す解析専用の宣言。"""
class NotIn(cmpop):
    """NotInの属性と継承関係を表す解析専用の宣言。"""
class Is(cmpop):
    """Isの属性と継承関係を表す解析専用の宣言。"""
class IsNot(cmpop):
    """IsNotの属性と継承関係を表す解析専用の宣言。"""
class Load(expr_context):
    """Loadの属性と継承関係を表す解析専用の宣言。"""
class Store(expr_context):
    """Storeの属性と継承関係を表す解析専用の宣言。"""
class Del(expr_context):
    """Delの属性と継承関係を表す解析専用の宣言。"""
@overload
def parse(source: str, filename: str = '<unknown>', mode: Literal['exec'] = 'exec', *, type_comments: bool = False) -> Module:
    """parseの入出力を宣言する。

    :param source: sourceとして渡す値。
    :param filename: filenameとして渡す値。
    :param mode: modeとして渡す値。
    :param type_comments: type_commentsとして渡す値。
    :return: 宣言されたModule型の結果。
    """
    ...
@overload
def parse(source: str, filename: str = '<unknown>', mode: Literal['eval'] = ..., *, type_comments: bool = False) -> Expression:
    """parseの入出力を宣言する。

    :param source: sourceとして渡す値。
    :param filename: filenameとして渡す値。
    :param mode: modeとして渡す値。
    :param type_comments: type_commentsとして渡す値。
    :return: 宣言されたExpression型の結果。
    """
    ...
def unparse(node: AST) -> str:
    """unparseの入出力を宣言する。

    :param node: nodeとして渡す値。
    :return: 宣言されたstr型の結果。
    """
    ...
def dump(node: AST) -> str:
    """dumpの入出力を宣言する。

    :param node: nodeとして渡す値。
    :return: 宣言されたstr型の結果。
    """
    ...
def walk(node: AST) -> Iterator[AST]:
    """walkの入出力を宣言する。

    :param node: nodeとして渡す値。
    :return: 宣言されたIterator[AST]型の結果。
    """
    ...
def iter_child_nodes(node: AST) -> Iterator[AST]:
    """iter_child_nodesの入出力を宣言する。

    :param node: nodeとして渡す値。
    :return: 宣言されたIterator[AST]型の結果。
    """
    ...
def get_source_segment(source: str, node: AST) -> str | None:
    """get_source_segmentの入出力を宣言する。

    :param source: sourceとして渡す値。
    :param node: nodeとして渡す値。
    :return: 宣言されたstr | None型の結果。
    """
    ...
def copy_location(new_node: T, old_node: AST) -> T:
    """copy_locationの入出力を宣言する。

    :param new_node: new_nodeとして渡す値。
    :param old_node: old_nodeとして渡す値。
    :return: 宣言されたT型の結果。
    """
    ...

