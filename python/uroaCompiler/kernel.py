"""数値カーネルと純粋な補助関数の署名・式・局所変数を静的に検査する。

C生成や計算の実行は行わない。型・配列モードと制御インデックスを検査する。
"""

from __future__ import annotations

import builtins
from collections.abc import Callable, Mapping, Sequence
from typing import Literal, TypeAlias
from .syntax import (AbstractSyntaxNode, App, BlockStatement, CallStatement, ConstNum, Fn,
    ForStatement, IfStatement, Module, RefVar, ReturnStatement, Term, Variable, WhileStatement, indexOpr)


PythonKernelType: TypeAlias = Literal["int", "float", "bool", "in_f32", "out_f32", "none", "error"]


class PythonKernelParameter:
    """注釈から確定した仮引数。実行インデックスも先頭に保持する。"""
    name: str  # Pythonの仮引数名。
    type: PythonKernelType  # 型と入出力モード。

    def __init__(self, name: str, type: PythonKernelType) -> None:
        """各フィールドの初期値を保持する。

        :param name: Pythonの仮引数名。
        :param type: 型と入出力モード。
        """
        self.name = name
        self.type = type


class PythonKernelFunction:
    """カーネルまたは到達する純粋なスカラーヘルパーの宣言。"""
    node: Fn  # 元の関数宣言。ソース位置を診断と後段へ引き継ぐ。
    parameters: Sequence[PythonKernelParameter]  # 宣言順の仮引数。カーネルでは実行インデックスを含む。
    returnType: PythonKernelType  # 注釈で指定した戻り値型。カーネルではnone。

    def __init__(self, node: Fn, parameters: Sequence[PythonKernelParameter], returnType: PythonKernelType) -> None:
        """各フィールドの初期値を保持する。

        :param node: 元の関数宣言。ソース位置を診断と後段へ引き継ぐ。
        :param parameters: 宣言順の仮引数。カーネルでは実行インデックスを含む。
        :param returnType: 注釈で指定した戻り値型。カーネルではnone。
        """
        self.node = node
        self.parameters = parameters
        self.returnType = returnType


class PythonKernelLaunch:
    """コンパイル時に解決したlaunch。第1引数の関数名を実行時の値にしない。"""
    kernel: PythonKernelFunction  # 呼出すカーネルの宣言。
    count: Term  # 実行要素数の未評価式。
    arguments: Sequence[Term]  # 実行インデックスを除く、未評価の明示引数。

    def __init__(self, kernel: PythonKernelFunction, count: Term, arguments: Sequence[Term]) -> None:
        """各フィールドの初期値を保持する。

        :param kernel: 呼出すカーネルの宣言。
        :param count: 実行要素数の未評価式。
        :param arguments: 実行インデックスを除く、未評価の明示引数。
        """
        self.kernel = kernel
        self.count = count
        self.arguments = arguments


class PythonKernelAnalysis:
    """通常のVM型・スロット配置とは独立した、カーネルの意味解析結果。"""
    kernels: Mapping[str, PythonKernelFunction]  # モジュール直下のカーネルをPython名で引く表。
    helpers: Mapping[str, PythonKernelFunction]  # カーネルから到達したスカラーヘルパー。
    types: Mapping[Term, PythonKernelType]  # カーネルとヘルパー内の式の型。
    locals: Mapping[Fn, Mapping[str, PythonKernelType]]  # 各関数の仮引数とローカル変数の単一型。
    calls: Mapping[App, PythonKernelFunction]  # 静的に解決したヘルパー呼出し。

    def __init__(self, kernels: Mapping[str, PythonKernelFunction], helpers: Mapping[str, PythonKernelFunction], types: Mapping[Term, PythonKernelType], locals: Mapping[Fn, Mapping[str, PythonKernelType]], calls: Mapping[App, PythonKernelFunction]) -> None:
        """各フィールドの初期値を保持する。

        :param kernels: モジュール直下のカーネルをPython名で引く表。
        :param helpers: カーネルから到達したスカラーヘルパー。
        :param types: カーネルとヘルパー内の式の型。
        :param locals: 各関数の仮引数とローカル変数の単一型。
        :param calls: 静的に解決したヘルパー呼出し。
        """
        self.kernels = kernels
        self.helpers = helpers
        self.types = types
        self.locals = locals
        self.calls = calls


def isKernelFunction(fn: Fn) -> bool:
    """
    引数なしのkernelデコレーターを持つ関数かを判定する。
    :param fn: 対象の関数宣言または解析情報。
    :return: 条件を満たすかを示す判定結果。
    """
    return any(isinstance(decorator, RefVar) and decorator.name == "kernel" for decorator in fn.decorators)


class KernelScope:
    """関数ごとの固定型と、現在の経路の初期化済み変数を分けて管理する。"""
    fn: PythonKernelFunction  # 解析対象の署名。
    variables: dict[str, PythonKernelType]  # 仮引数とローカル変数の単一型。
    readonlyNames: set[str]  # 再代入を禁止する実行インデックスとforの制御変数。

    def __init__(self, fn: PythonKernelFunction, variables: dict[str, PythonKernelType], readonlyNames: set[str]) -> None:
        """各フィールドの初期値を保持する。

        :param fn: 解析対象の署名。
        :param variables: 仮引数とローカル変数の単一型。
        :param readonlyNames: 再代入を禁止する実行インデックスとforの制御変数。
        """
        self.fn = fn
        self.variables = variables
        self.readonlyNames = readonlyNames


def isNumeric(type: PythonKernelType) -> bool:
    """
    カーネル解析で数値として扱える型。boolは数値変換しない。
    :param type: 処理する型。
    :return: 条件を満たすかを示す判定結果。
    """
    return type in {"int", "float"}


def constantInteger(term: Term) -> int | None:
    """
    数値リテラルと単項符号を、ループのステップ等の静的解析だけに使う。
    :param term: 解析または整形する式。
    :return: 静的に求めた整数値。対象外の式ではNone。
    """
    if isinstance(term, ConstNum) and isinstance(term.value, int):
        return term.value
    if isinstance(term, App) and len(term.args) == 1 and term.fncName() in {"+", "-"}:
        value = constantInteger(term.args[0])
        return None if value is None else -value if term.fncName() == "-" else value
    return None


def analyzePythonKernels(
    module: Module,
    report: Callable[[AbstractSyntaxNode, str], None],
    external: Sequence[PythonKernelFunction] | None = None,
) -> PythonKernelAnalysis:
    """
    カーネル本体を通常のVM推論から分離し、静的にCへ渡せる範囲だけを検査する。
配列の値・添字範囲・オーバーフロー・ゼロ除算・有限性は検査しない。
出力はout[i]だけ、iは再代入禁止。入力の読取りと出力の書込みを別モードとして追跡する。
ヘルパーは注釈付きのスカラー関数だけとし、大域参照・循環呼出し・副作用を拒否する。
    :param module: 構文解析済みのモジュール。
    :param report: 元ノードと診断メッセージを受け取る関数。
    :param external: 本体を検査しない外部カーネルの署名。Noneは空の一覧を指定する。
    :return: カーネルとヘルパーの型・局所変数・呼出し対応。
    """
    kernels = {}
    helpers = {}
    types = {}
    locals = {}
    calls = {}
    functions = {fn.name: fn for fn in module.block.statements if isinstance(fn, Fn)}
    visiting = set()
    checked = set()
    annotations = {"int": "int", "float": "float", "bool": "bool", "None": "none", "InF32": "in_f32", "OutF32": "out_f32"}

    def fail(node: AbstractSyntaxNode, message: str) -> PythonKernelType:
        """問題を報告してカーネルのerror型を返す。

        :param node: 問題の元ノード。
        :param message: 診断メッセージ。
        :return: 診断依存のerror型。
        """
        report(node, message)
        return "error"

    def signature(fn: Fn, kernel: bool) -> PythonKernelFunction:
        """必須の型注釈からカーネル・補助関数の署名を作る。

        :param fn: 元の関数宣言。
        :param kernel: 実行インデックスを持つカーネルかを示す。
        :return: 検証した静的署名。
        """
        parameters = []
        for argument in fn.args:
            annotation = argument.annotation
            type = annotations.get(annotation.name) if annotation is not None and not annotation.typeArguments else None
            parameters.append(PythonKernelParameter(name=argument.name, type=type or fail(argument, "カーネルの引数に対応する型注釈が必要です")))
        annotation = fn.returnAnnotation
        result = annotations.get(annotation.name) if annotation is not None and not annotation.typeArguments else None
        result = result or fail(fn, "カーネルの戻り値に型注釈が必要です")
        if kernel and (not parameters or parameters[0].type != "int" or result != "none"):
            fail(fn, "カーネルの先頭引数はint、戻り値はNoneにしてください")
        if not kernel and (not isNumeric(result) or any(not isNumeric(item.type) for item in parameters)):
            fail(fn, "補助関数の引数・戻り値はintまたはfloatにしてください")
        return PythonKernelFunction(node=fn, parameters=parameters, returnType=result)

    def require(node: AbstractSyntaxNode, actual: PythonKernelType, expected: PythonKernelType) -> None:
        """カーネルの引数・代入・戻り値の型を照合する。

        :param node: 診断の元ノード。
        :param actual: 実際の型。
        :param expected: 要求する型。
        """
        if actual != "error" and actual != expected and not (actual == "int" and expected == "float"):
            fail(node, "カーネルの型が一致しません: " + expected + " / " + actual)

    def expression(term: Term, fn: PythonKernelFunction, variables: dict[str, PythonKernelType], initialized: set[str]) -> PythonKernelType:
        """副作用のない数値式の型を解析する。

        :param term: 解析する式。
        :param fn: 所属するカーネルまたは補助関数。
        :param variables: 単一の型を保持する局所変数表。
        :param initialized: 現在の経路で初期化済みの名前。
        :return: 数値・boolまたはerror型。
        """
        if isinstance(term, ConstNum):
            result = "float" if isinstance(term.value, float) else "int"
        elif isinstance(term, RefVar):
            result = "bool" if term.name in {"True", "False"} else "none" if term.name == "None" else variables.get(term.name, "error")
            if term.name not in {"True", "False", "None"} and term.name not in initialized:
                result = fail(term, "カーネルで未初期化または大域の名前は参照できません: " + term.name)
            if result in {"in_f32", "out_f32"}:
                result = fail(term, "配列は添字またはlenの対象にしてください")
        elif isinstance(term, App) and term.fncName() == indexOpr:
            receiver = term.args[0]
            if len(term.args) != 2 or not isinstance(receiver, RefVar) or variables.get(receiver.name) not in {"in_f32", "out_f32"}:
                result = fail(term, "カーネルの添字はInF32・OutF32の1次元配列にしてください")
            elif variables[receiver.name] == "out_f32":
                result = fail(term, "OutF32からは読み取れません")
            else:
                require(term.args[1], expression(term.args[1], fn, variables, initialized), "int")
                result = "float"
        elif isinstance(term, App) and term.fncName() == "len":
            if len(term.args) != 1 or not isinstance(term.args[0], RefVar) or variables.get(term.args[0].name) not in {"in_f32", "out_f32"}:
                result = fail(term, "lenの対象はカーネル引数の配列にしてください")
            else:
                result = "int"
        elif isinstance(term, App) and term.fncName() in functions:
            target = functions[term.fncName()]
            helper = helpers.get(target.name)
            if helper is None:
                helper = signature(target, False)
                helpers[target.name] = helper
            if target in visiting:
                fail(term, "カーネル補助関数の再帰・循環呼出しは未対応です")
            elif target not in checked:
                visit(helper)
            values = [expression(item, fn, variables, initialized) for item in term.args]
            if len(values) != len(helper.parameters):
                fail(term, "補助関数の引数の個数が一致しません")
            for argument, actual, parameter in zip(term.args, values, helper.parameters):
                require(argument, actual, parameter.type)
            calls[term] = helper
            result = helper.returnType
        elif isinstance(term, App):
            values = [expression(item, fn, variables, initialized) for item in term.args]
            if term.fncName() in {"<compare>", "not", "and", "or"}:
                result = "bool"
            elif term.fncName() not in {"+", "-", "*", "/", "//", "%", "**", "~", "&", "|", "^", "<<", ">>"} or any(not isNumeric(value) for value in values):
                result = fail(term, "カーネルに未対応の演算・呼出しです")
            else:
                result = "float" if "float" in values or term.fncName() == "/" else "int"
        else:
            result = fail(term, "カーネルでは数値式だけを使用してください")
        types[term] = result
        return result

    def block(body: BlockStatement, fn: PythonKernelFunction, variables: dict[str, PythonKernelType], initialized: set[str], readonly: set[str]) -> set[str]:
        """カーネルの文列と経路ごとの初期化状態を検査する。

        :param body: 対象の文列。
        :param fn: 所属する関数。
        :param variables: 関数全体の型表。
        :param initialized: 入り口で初期化済みの名前。
        :param readonly: 再代入を禁止する実行・ループインデックス。
        :return: 文列の後で初期化済みの名前。
        """
        initialized = set(initialized)
        for statement in body.statements:
            if isinstance(statement, CallStatement) and isinstance(statement.app, App) and statement.app.isAssignmentApp():
                app = statement.app
                target, right = app.args
                value = expression(right, fn, variables, initialized)
                if isinstance(target, RefVar):
                    if target.name in readonly:
                        fail(target, "カーネルのインデックスは再代入できません")
                    if target.name in variables:
                        require(target, value, variables[target.name])
                    else:
                        variables[target.name] = value
                    initialized.add(target.name)
                elif isinstance(target, App) and target.fncName() == indexOpr and len(target.args) == 2:
                    receiver, index = target.args
                    if not isinstance(receiver, RefVar) or variables.get(receiver.name) != "out_f32" or not isinstance(index, RefVar) or not fn.parameters or index.name != fn.parameters[0].name or app.fncName() != "=":
                        fail(target, "出力はOutF32のout[i]へ単純代入してください")
                    require(right, value, "float")
                else:
                    fail(target, "カーネルの代入先が不正です")
            elif isinstance(statement, ReturnStatement):
                require(statement, "none" if statement.value is None else expression(statement.value, fn, variables, initialized), fn.returnType)
            elif isinstance(statement, IfStatement):
                expression(statement.condition, fn, variables, initialized)
                left = block(statement.ifBlock, fn, variables, initialized, readonly)
                alternative = BlockStatement([statement.elseIf]) if statement.elseIf is not None else statement.elseBlock
                right = block(alternative, fn, variables, initialized, readonly) if alternative is not None else initialized
                initialized = left & right
            elif isinstance(statement, WhileStatement):
                expression(statement.condition, fn, variables, initialized)
                block(statement.block, fn, variables, initialized, readonly)
            elif isinstance(statement, ForStatement):
                if not isinstance(statement.initializer, Variable):
                    fail(statement, "カーネルのforは単一の変数にしてください")
                    continue
                if not isinstance(statement.list, App) or statement.list.fncName() != "range":
                    fail(statement, "カーネルのforはrangeだけに対応しています")
                else:
                    for item in statement.list.args:
                        require(item, expression(item, fn, variables, initialized), "int")
                variables[statement.initializer.name] = "int"
                block(statement.block, fn, variables, initialized | {statement.initializer.name}, readonly | {statement.initializer.name})
            elif statement.keyword not in {"pass", "break", "continue"}:
                fail(statement, "カーネルに未対応の文です")
        return initialized

    def visit(fn: PythonKernelFunction) -> None:
        """到達する関数を一度ずつ検査し、局所型と呼出しを記録する。

        :param fn: 検査するカーネルまたは補助関数。
        """
        visiting.add(fn.node)
        variables = {parameter.name: parameter.type for parameter in fn.parameters}
        readonly = {fn.parameters[0].name} if isKernelFunction(fn.node) and fn.parameters else set()
        block(fn.node.block, fn, variables, set(variables), readonly)
        locals[fn.node] = variables
        visiting.remove(fn.node)
        checked.add(fn.node)

    for fn in functions.values():
        if isKernelFunction(fn):
            kernels[fn.name] = signature(fn, True)
    for fn in builtins.list(kernels.values()):
        visit(fn)
    for entry in external or ():
        if entry.node.name in kernels or entry.node.name in functions:
            fail(entry.node, "外部カーネルの名前が重複しています")
        else:
            kernels[entry.node.name] = entry
    return PythonKernelAnalysis(kernels=kernels, helpers=helpers, types=types, locals=locals, calls=calls)
