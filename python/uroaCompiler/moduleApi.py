"""device APIの組込みモジュール定義を検証し、引数を宣言と対応付ける。
"""

from __future__ import annotations

import builtins
from collections.abc import Callable, Sequence
from typing import Literal, NoReturn, TypeAlias
from .syntax import AbstractSyntaxNode, KeywordArgument, Term


class _ModuleDefinitionTypesItem:
    """TypeScriptの無名レコード（ModuleDefinitionTypesItem）に対応する型宣言。"""
    name: str  # 宣言された型名。
    kind: ModuleValueType  # JSONとC++生成器で共有する形式型。

    def __init__(self, name: str, kind: ModuleValueType) -> None:
        """各フィールドの初期値を保持する。

        :param name: 宣言された型名。
        :param kind: JSONとC++生成器で共有する形式型。
        """
        self.name = name
        self.kind = kind


class _ModuleDefinitionConstantsItem:
    """TypeScriptの無名レコード（ModuleDefinitionConstantsItem）に対応する型宣言。"""
    name: str  # モジュールに公開する定数名。
    type: Literal["dtype"]  # 定数の形式型。第1段階はdtypeだけを扱う。

    def __init__(self, name: str, type: Literal["dtype"]) -> None:
        """各フィールドの初期値を保持する。

        :param name: モジュールに公開する定数名。
        :param type: 定数の形式型。第1段階はdtypeだけを扱う。
        """
        self.name = name
        self.type = type


class _ModuleCallBindingArgumentsItem:
    """TypeScriptの無名レコード（ModuleCallBindingArgumentsItem）に対応する型宣言。"""
    parameter: ModuleParameter  # 値の対応先となる引数定義。
    value: Term  # ソース順を保持した未評価の式。

    def __init__(self, parameter: ModuleParameter, value: Term) -> None:
        """各フィールドの初期値を保持する。

        :param parameter: 値の対応先となる引数定義。
        :param value: ソース順を保持した未評価の式。
        """
        self.parameter = parameter
        self.value = value


# モジュール定義専用の型。現行VMの値スロット型とは混同しない。
ModuleValueType: TypeAlias = Literal["shape", "dtype", "str", "device", "array_like", "ndarray"]


class ModuleParameter:
    """位置指定と省略可能性を独立に表す引数定義。実際の既定値は保持しない。"""
    name: str  # 引数の名前。
    type: ModuleValueType  # 値に要求する型。
    position: int | None = None  # 位置指定番号。キーワード専用ならNone。
    required: bool  # 未指定ならエラーにするか。
    optionId: int | None = None  # 省略可能な項目だけの宣言順番号。必須引数ならNone。

    def __init__(self, name: str, type: ModuleValueType, required: bool, position: int | None = None, optionId: int | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param name: 引数の名前。
        :param type: 値に要求する型。
        :param required: 未指定ならエラーにするか。
        :param position: 位置指定番号。キーワード専用ならNone。
        :param optionId: 省略可能な項目だけの宣言順番号。必須引数ならNone。
        """
        self.name = name
        self.type = type
        self.position = position
        self.required = required
        self.optionId = optionId


class ModuleFunction:
    """モジュール内の関数定義。idはnativeIdではなく、モジュール内で一意の番号。"""
    id: int  # モジュール内の関数ID。
    name: str  # 関数名。
    parameters: builtins.list[ModuleParameter]  # 宣言順の引数情報。
    returnType: ModuleValueType  # 戻り値に要求するモジュール型。

    def __init__(self, id: int, name: str, parameters: builtins.list[ModuleParameter], returnType: ModuleValueType) -> None:
        """各フィールドの初期値を保持する。

        :param id: モジュール内の関数ID。
        :param name: 関数名。
        :param parameters: 宣言順の引数情報。
        :param returnType: 戻り値に要求するモジュール型。
        """
        self.id = id
        self.name = name
        self.parameters = parameters
        self.returnType = returnType


class ModuleDefinition:
    """機器クラスとは別に定義する組込みモジュールの名前空間。"""
    name: str  # importで使用する名前。
    types: builtins.list[_ModuleDefinitionTypesItem]  # モジュール専用の型名と形式型。
    constants: builtins.list[_ModuleDefinitionConstantsItem]  # dtype等の定数名。値は実装側で扱う。
    functions: builtins.list[ModuleFunction]  # 宣言した関数。実行登録とは分離する。

    def __init__(self, name: str, types: builtins.list[_ModuleDefinitionTypesItem], constants: builtins.list[_ModuleDefinitionConstantsItem], functions: builtins.list[ModuleFunction]) -> None:
        """各フィールドの初期値を保持する。

        :param name: importで使用する名前。
        :param types: モジュール専用の型名と形式型。
        :param constants: dtype等の定数名。値は実装側で扱う。
        :param functions: 宣言した関数。実行登録とは分離する。
        """
        self.name = name
        self.types = types
        self.constants = constants
        self.functions = functions


class ModuleCallBinding:
    """ソース順を保持した呼出し対応。省略引数の値は補わない。"""
    module: ModuleDefinition  # importの解決先。
    definition: ModuleFunction  # 呼出し先。
    arguments: builtins.list[_ModuleCallBindingArgumentsItem]  # 必須引数のposition、optionalのoptionIdと対応する式。

    def __init__(self, module: ModuleDefinition, definition: ModuleFunction, arguments: builtins.list[_ModuleCallBindingArgumentsItem]) -> None:
        """各フィールドの初期値を保持する。

        :param module: importの解決先。
        :param definition: 呼出し先。
        :param arguments: 必須引数のposition、optionalのoptionIdと対応する式。
        """
        self.module = module
        self.definition = definition
        self.arguments = arguments


def invalid(path: str) -> NoReturn:
    """
    モジュール定義形式の不一致を拒否する。
    :param path: 形式検査の対象位置。
    """
    raise ValueError("device-api.jsonのモジュール定義が不正です: " + path)


def object(value: builtins.object, path: str) -> dict[str, builtins.object]:
    """
    JSONのobjectを検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 検証済みのプロパティ辞書。
    """
    if not isinstance(value, dict):
        invalid(path)
    return value


def array(value: builtins.object, path: str) -> builtins.list[builtins.object]:
    """
    JSONの配列を検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 検証済みの配列。
    """
    if not isinstance(value, builtins.list):
        invalid(path)
    return value


def identifier(value: builtins.object, path: str) -> str:
    """
    名前を識別子として検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 検証済みの識別子。
    """
    if not isinstance(value, str) or not value.isidentifier():
        invalid(path)
    return value


def valueType(value: builtins.object, path: str) -> ModuleValueType:
    """
    定義専用の型名を検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 対応するモジュール形式型。
    """
    if value not in {"shape", "dtype", "str", "device", "array_like", "ndarray"}:
        invalid(path)
    return value


def parameters(value: builtins.object, path: str) -> builtins.list[ModuleParameter]:
    """
    宣言順の位置番号とoptionIdを検証する。optionalの値自体はJSONに持たない。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 宣言順の検証済み引数定義。
    """
    result = []
    position = 0
    optionId = 0
    keywordOnly = False
    optionalSeen = False
    names = set()
    for index, item in enumerate(array(value, path)):
        data = object(item, f"{path}[{index}]")
        name = identifier(data.get("name"), path)
        if name in names or type(data.get("required")) is not bool or index >= 65535:
            invalid(path)
        names.add(name)
        currentPosition = data.get("position")
        if currentPosition is None:
            keywordOnly = True
        elif keywordOnly or type(currentPosition) is not int or currentPosition != position:
            invalid(path + ".position")
        else:
            position += 1
        if data["required"]:
            if optionalSeen or currentPosition is None or data.get("optionId") is not None:
                invalid(path)
        else:
            optionalSeen = True
            if type(data.get("optionId")) is not int or data["optionId"] != optionId:
                invalid(path + ".optionId")
            optionId += 1
        result.append(ModuleParameter(name=name, type=valueType(data.get("type"), path), position=currentPosition, required=data["required"], optionId=data.get("optionId")))
    return result


def readModuleDefinitions(
    version: builtins.object,
    value: builtins.object,
) -> builtins.list[ModuleDefinition]:
    """
    moduleDefinitionVersion=1の定義を全件検証する。旧モジュール形式は受理しない。
    :param version: 未検証のモジュール定義形式の版。
    :param value: 対象の値または式。
    :return: 形式検査済みの組込みモジュール一覧。
    """
    if type(version) is not int or version != 1:
        invalid("moduleDefinitionVersion")
    result = []
    moduleNames = set()
    for data in array(value, "modules"):
        data = object(data, "modules")
        name = identifier(data.get("name"), "modules.name")
        if name in moduleNames:
            invalid("modules.name")
        moduleNames.add(name)
        members = set()

        def memberName(value: builtins.object) -> str:
            """モジュール内の型・定数・関数の名前を検査して登録する。

            :param value: 未検証の名前。
            :return: 一意性を確認した名前。
            """
            current = identifier(value, name)
            if current in members:
                invalid(name + "." + current)
            members.add(current)
            return current

        types = []
        for item in array(data.get("types"), name + ".types"):
            item = object(item, name)
            types.append(_ModuleDefinitionTypesItem(name=memberName(item.get("name")), kind=valueType(item.get("kind"), name)))
        known = {"str", *(item.kind for item in types)}
        constants = []
        for item in array(data.get("constants"), name + ".constants"):
            item = object(item, name)
            if item.get("type") != "dtype" or "dtype" not in known:
                invalid(name)
            constants.append(_ModuleDefinitionConstantsItem(name=memberName(item.get("name")), type="dtype"))
        functions = []
        for index, item in enumerate(array(data.get("functions"), name + ".functions")):
            item = object(item, name)
            if type(item.get("id")) is not int or item["id"] != index + 1 or index >= 65535:
                invalid(name + ".id")
            args = parameters(item.get("parameters"), name)
            returnType = valueType(item.get("returnType"), name)
            if returnType not in known or any(parameter.type not in known for parameter in args):
                invalid(name)
            functions.append(ModuleFunction(id=index + 1, name=memberName(item.get("name")), parameters=args, returnType=returnType))
        result.append(ModuleDefinition(name=name, types=types, constants=constants, functions=functions))
    return result


def bindModuleArguments(
    definition: ModuleFunction,
    args: Sequence[Term],
    call: AbstractSyntaxNode,
    report: Callable[[AbstractSyntaxNode, str], None],
) -> builtins.list[_ModuleCallBindingArgumentsItem]:
    """
    呼出し引数を名前・位置番号へ対応付ける。式は評価せず、ソース順に保持する。
    :param definition: 呼出し先の定義。
    :param args: ソース順の引数一覧。
    :param call: 診断位置を持つ呼出し式。
    :param report: 元ノードと診断メッセージを受け取る関数。
    :return: 正しく対応付けた引数の一覧。省略引数の既定値は補わない。
    """
    result = []
    assigned = set()
    position = 0
    keywordSeen = False
    for argument in args:
        if isinstance(argument, KeywordArgument):
            keywordSeen = True
            parameter = next((item for item in definition.parameters if item.name == argument.name), None)
            value = argument.value
        else:
            parameter = next((item for item in definition.parameters if item.position == position), None)
            value = argument
            position += 1
            if keywordSeen:
                report(argument, "キーワード引数の後に位置引数は置けません")
        if parameter is None:
            report(argument, "未知のキーワード引数または位置引数が多すぎます")
        elif parameter.name in assigned:
            report(argument, "引数が重複しています: " + parameter.name)
        else:
            assigned.add(parameter.name)
            result.append(_ModuleCallBindingArgumentsItem(parameter=parameter, value=value))
    for parameter in definition.parameters:
        if parameter.required and parameter.name not in assigned:
            report(call, "必須引数がありません: " + parameter.name)
    return result
