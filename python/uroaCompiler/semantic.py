"""通常プロファイルの変数参照・呼出し先・型とスロット配置を解析する。

構文木を変更せず、対応表をPythonAnalysisへ格納する。
Noneは未定型、kind="none"は言語のNone型、kind="error"は診断依存型である。
教材の構文ではmoduleLoader.pyが.pyと専用.pyiを読む。
CPython ASTを持つソースはsourceSemantic.pyで解析し、相対・循環importも解決する。
どちらも対象コードを実行せず、標準ライブラリの型は専用.pyiだけから得る。
一つのimportグラフでAPIとクラスIDを共有し、型が収束した後に診断と配置を確定する。
診断がある結果はコード生成に使えない。Formal専用解析・コード生成・VM接続は対象外。
"""

from __future__ import annotations

import builtins
import copy
import json
import re
from collections.abc import Mapping, Sequence, Set as AbstractSet
from dataclasses import dataclass
from pathlib import Path
from typing import TYPE_CHECKING, Literal, NoReturn, Protocol, TypeAlias, TypeVar
from .syntax import (AbstractSyntaxNode, App, BlockStatement, CallStatement, ClassDefinition,
    ConstNum, Fn, ForStatement, GlobalStatement, IfStatement, KeywordArgument, Module, RefVar,
    ReturnStatement, Statement, Str, Term, TypeExpression, TypedDeclarationStatement, Variable,
    WhileStatement, indexOpr)
from .globalScope import collectScopeGlobals
from .kernel import PythonKernelAnalysis, PythonKernelFunction, PythonKernelLaunch, analyzePythonKernels
from .moduleApi import ModuleCallBinding, ModuleDefinition, bindModuleArguments, readModuleDefinitions
from .staticTypes import StaticSymbol, StaticType
if TYPE_CHECKING:
    from .moduleLoader import ModuleLoader, PythonModule

T = TypeVar("T", bound="_UniqueNamedId")


class _UniqueNamedId(Protocol):
    """IDと名前を持つAPI定義の構造上の型制約。"""
    id: int
    name: str


@dataclass(eq=False, kw_only=True)
class _PythonTypeAlternative1:
    """TypeScriptの無名レコード（PythonTypeAlternative1）に対応する型宣言。"""
    kind: Literal["int", "float", "str", "none", "error"]  # kindに対応する値。


@dataclass(eq=False, kw_only=True)
class _PythonTypeAlternative2:
    """TypeScriptの無名レコード（PythonTypeAlternative2）に対応する型宣言。"""
    kind: Literal["object"]  # kindに対応する値。
    classId: int  # classIdに対応する値。


@dataclass(eq=False, kw_only=True)
class _DeviceCallableParametersItem:
    """TypeScriptの無名レコード（DeviceCallableParametersItem）に対応する型宣言。"""
    name: str  # 宣言または解決する名前。
    type: PythonType  # 処理する型。


@dataclass(eq=False, kw_only=True)
class _DeviceClassArray:
    """TypeScriptの無名レコード（DeviceClassArray）に対応する型宣言。"""
    dtype: Literal["float32", "uint8", "object"]  # 要素表現。
    rank: int  # 固定の次元数。
    elementType: PythonType | None = None  # object配列の単一要素型。推論中は未定、参照型とNoneだけを許す。


@dataclass(eq=False, kw_only=True)
class _PythonBindingAlternative1:
    """TypeScriptの無名レコード（PythonBindingAlternative1）に対応する型宣言。"""
    kind: Literal["variable"]  # kindに対応する値。
    variable: PythonVariable  # variableに対応する値。


@dataclass(eq=False, kw_only=True)
class _PythonBindingAlternative2:
    """TypeScriptの無名レコード（PythonBindingAlternative2）に対応する型宣言。"""
    kind: Literal["class"]  # kindに対応する値。
    definition: DeviceClass  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonBindingAlternative3:
    """TypeScriptの無名レコード（PythonBindingAlternative3）に対応する型宣言。"""
    kind: Literal["native"]  # kindに対応する値。
    definition: DeviceCallable  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonBindingAlternative4:
    """TypeScriptの無名レコード（PythonBindingAlternative4）に対応する型宣言。"""
    kind: Literal["function"]  # kindに対応する値。
    definition: PythonFunction  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonBindingAlternative5:
    """TypeScriptの無名レコード（PythonBindingAlternative5）に対応する型宣言。"""
    kind: Literal["constant"]  # kindに対応する値。
    name: str  # 宣言または解決する名前。
    type: PythonType  # 処理する型。


@dataclass(eq=False, kw_only=True)
class _PythonBindingAlternative6:
    """TypeScriptの無名レコード（PythonBindingAlternative6）に対応する型宣言。"""
    kind: Literal["error"]  # kindに対応する値。


@dataclass(eq=False, kw_only=True)
class _PythonBindingModule:
    """.py・.pyiから読み取ったモジュールの束縛。"""
    kind: Literal["module"]
    module: PythonModule


@dataclass(eq=False, kw_only=True)
class _PythonBindingBuiltinModule:
    """device APIが定義する組込みモジュールの束縛。"""
    kind: Literal["builtinModule"]
    definition: ModuleDefinition


@dataclass(eq=False, kw_only=True)
class _PythonBindingSource:
    """完全なPython構文を静的解析した宣言への参照。"""
    kind: Literal["source"]
    definition: StaticSymbol


@dataclass(eq=False, kw_only=True)
class _PythonCallAlternative1:
    """TypeScriptの無名レコード（PythonCallAlternative1）に対応する型宣言。"""
    kind: Literal["constructor", "method"]  # kindに対応する値。
    owner: DeviceClass  # 対象を所有するクラス。
    definition: DeviceCallable  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonCallAlternative2:
    """TypeScriptの無名レコード（PythonCallAlternative2）に対応する型宣言。"""
    kind: Literal["userConstructor", "userMethod"]  # ユーザーの本体生成またはメソッド呼出し。
    owner: DeviceClass  # 生成・呼出し対象のクラス。
    definition: PythonFunction | None = None  # 初期化関数またはメソッド。暗黙の空コンストラクタでは未指定。


@dataclass(eq=False, kw_only=True)
class _PythonCallAlternative3:
    """TypeScriptの無名レコード（PythonCallAlternative3）に対応する型宣言。"""
    kind: Literal["native"]  # kindに対応する値。
    definition: DeviceCallable  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonCallAlternative4:
    """TypeScriptの無名レコード（PythonCallAlternative4）に対応する型宣言。"""
    kind: Literal["function"]  # kindに対応する値。
    definition: PythonFunction  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonAnalysisRemote:
    """TypeScriptの無名レコード（PythonAnalysisRemote）に対応する型宣言。"""
    imports: Mapping[Statement, Sequence[PythonVariable]]  # importsに対応する値。


@dataclass(eq=False, kw_only=True)
class _PythonAnalysisFieldsValue:
    """TypeScriptの無名レコード（PythonAnalysisFieldsValue）に対応する型宣言。"""
    owner: DeviceClass  # 対象を所有するクラス。
    definition: DeviceField  # 呼出し先の定義。


@dataclass(eq=False, kw_only=True)
class _PythonAnalysisOptionsRemote:
    """TypeScriptの無名レコード（PythonAnalysisOptionsRemote）に対応する型宣言。"""
    objects: Mapping[str, DeviceClass]  # objectsに対応する値。


# 意味解析で扱う数値・文字列・None・ユーザー／APIオブジェクトの型。
PythonType: TypeAlias = _PythonTypeAlternative1 | _PythonTypeAlternative2 | StaticType


@dataclass(eq=False, kw_only=True)
class DeviceCallable:
    """APIの呼出し定義。コンストラクターの式の型にはreturnTypeではなくresultTypeを使う。"""
    id: int  # 所属クラス等で使うID。コンストラクターだけは0。
    nativeId: int  # CALL_NATIVE用に全コンストラクター・メソッド・関数を通じて一意なID。
    name: str  # 表示・保存・名前解決に使用する名前。
    parameters: builtins.list[_DeviceCallableParametersItem]  # 宣言順の仮引数と、それぞれの型情報。
    returnType: PythonType  # API呼出しまたはユーザー関数の戻り値型。
    resultType: PythonType | None = None  # コンストラクター式が生成するAPIオブジェクトの型。


@dataclass(eq=False, kw_only=True)
class DeviceField:
    """recordのフィールド定義。参照・代入の可否はそれぞれの公開権限で判断する。"""
    id: int  # 所属する定義一覧で名前解決に使う数値識別子。
    name: str  # 表示・保存・名前解決に使用する名前。
    type: PythonType  # 対象の種別またはデータ型。
    readable: bool  # このフィールドの参照が公開されているか。
    writable: bool  # このフィールドへの代入が公開されているか。


@dataclass(eq=False, kw_only=True)
class DeviceClass:
    """APIとユーザークラスの定義。recordはGC本体、deviceは不透明な機器ハンドル。"""
    future: PythonType | None = None  # コンパイル専用のFuture本体。done/errorはint、valueはこの戻り値型。実行接続は後続段階。
    array: _DeviceClassArray | None = None  # ndarrayの静的型。長さは型に含めず、各呼出しで実行時に決める。
    userClass: ClassDefinition | None = None  # ユーザークラスの元宣言。API定義では設定しない。
    userMethods: dict[str, PythonFunction] | None = None  # ユーザーメソッドの名前と推論状態。APIのnativeメソッドとは分離する。
    id: int  # 所属する定義一覧で名前解決に使う数値識別子。
    name: str  # 表示・保存・名前解決に使用する名前。
    kind: Literal["record", "device"]  # GC本体への参照で扱うrecordと、不透明ハンドルで扱うdeviceの区別。
    constructor: DeviceCallable | None = None  # 明示的に宣言されたコンストラクター。未宣言ならNone。
    methods: builtins.list[DeviceCallable]  # APIクラスが公開するメソッドの定義一覧。
    fields: builtins.list[DeviceField]  # クラスのフィールドを宣言順に保持する定義一覧。
    container: str | None = None  # list・tuple・rangeの静的な列型。通常クラスはNone。
    elementType: PythonType | None = None  # 静的な列型の単一要素型。


@dataclass(eq=False, kw_only=True)
class DeviceApi:
    """検証済みの機器API定義。JSON形式はdiagram/python/generate-device-api.pyのInterfaceParserの各docstringを参照。"""
    modules: builtins.list[ModuleDefinition]  # device/recordとは別に定義する、検証済みの組込みモジュール一覧。
    schemaVersion: int  # 機器API定義のデータ形式の版番号。
    callingConventionVersion: int  # recordの配置と呼出し時の値受渡し規約の版番号。
    stringPolicyVersion: int  # 表示引数等の文字列使用制約の版番号。
    abiHash: str  # 正規化したAPI定義のSHA-256指紋を保持する小文字16進文字列。
    classes: builtins.list[DeviceClass]  # 名前とIDを解決するためのAPIクラス定義。
    functions: builtins.list[DeviceCallable]  # ユーザー関数またはAPI関数の名前と定義を管理する一覧。


@dataclass(eq=False, kw_only=True)
class PythonVariable:
    """Noneは推論未定、errorは既知の問題に依存する値。slotは診断0件の場合だけ確定する。"""
    name: str  # 表示・保存・名前解決に使用する名前。
    scope: Literal["global", "local"]  # 変数の格納先を大域領域と関数の局所領域で区別する指定。
    slot: int  # 大域領域またはBPを基準とする固定スロットの先頭位置。
    declaration: AbstractSyntaxNode  # 変数の最初の宣言または代入先の元ノード。
    type: PythonType | None = None  # この変数の単一の推論型。Noneは推論途中、errorは既知の問題への依存を示す。
    importedFrom: PythonVariable | None = None  # from-importした値の型の供給元。代入の束縛自体は共有しない。


@dataclass(eq=False, kw_only=True)
class PythonFunction:
    """ユーザー関数の束縛と推論状態。全呼出し箇所で単一の仮引数型・戻り値型を共有する。"""
    name: str  # コンパイル時の一意名。メソッドではClass.methodとする。
    owner: DeviceClass | None = None  # メソッドの所属クラス。通常関数では未指定。
    node: Fn  # 元ソースの位置と構造を保持する宣言ノード。
    parameters: builtins.list[PythonVariable]  # 宣言順の仮引数と、それぞれの型情報。
    variables: dict[str, PythonVariable]  # 仮引数を含む変数の宣言・型・配置。
    globalNames: AbstractSet[str]  # 関数全体に適用するglobal宣言。これらの変数はglobalsにだけ格納する。
    type: PythonType | None = None  # この関数の戻り値の推論型。全呼出しで共有し、未定ならNone。
    resolver: PythonResolver | None = None  # 既定引数を宣言元のモジュールで解決する所有者。


# 名前参照の解決先。未定義の名前は診断を記録したうえでerrorへ束縛する。
PythonBinding: TypeAlias = (
    _PythonBindingAlternative1 | _PythonBindingAlternative2 | _PythonBindingAlternative3
    | _PythonBindingAlternative4 | _PythonBindingAlternative5 | _PythonBindingAlternative6
    | _PythonBindingModule | _PythonBindingBuiltinModule | _PythonBindingSource
)


# 呼出し式の解決先。API呼出しのIDと型、またはユーザー関数の推論状態を生成器へ渡す。
PythonCall: TypeAlias = (
    _PythonCallAlternative1 | _PythonCallAlternative2 | _PythonCallAlternative3 | _PythonCallAlternative4
)


@dataclass(eq=False, kw_only=True)
class PythonDiagnostic:
    """ソース中の意味エラー。charPosは元ソースのUTF-16位置で、nodeは問題に対応する構文木。"""
    charPos: int  # 元のPythonソース内のUTF-16位置。自動生成命令では-1を使う。
    message: str  # 診断として表示する問題の説明。
    node: AbstractSyntaxNode  # 元ソースの位置と構造を保持する宣言ノード。
    sourcePath: Path | None = None  # import先を含めた診断元ファイル。


@dataclass(eq=False, kw_only=True)
class PythonAnalysis:
    """構文木を変更せず、束縛・型・呼出し・属性の対応を別表へ格納する解析結果。

    diagnosticsが空の場合だけ、全変数・戻り値の型とスロット配置が確定する。
    診断がある場合は部分的な解析結果を返すが、変数のslotはすべて-1とする。
    module.pythonTreeがある結果はCPython向けソースの静的解析専用である。
    この場合はStaticTypeとsource束縛を返し、VMのslot・呼出し・機器配置は生成しない。
    """
    target: Literal["esp32", "browser", "cpu"]  # APIの利用可能範囲を決めた実行先。解析器の実装は共通、解析状態は個別に所有する。
    remote: _PythonAnalysisRemote | None = None  # RPC専用解析だけが持つimportと代理変数。通常の実行・転送入口では生成を拒否する。
    kernelAnalysis: PythonKernelAnalysis  # カーネルの宣言・独立した数値型・ヘルパー。通常VMの配置とは分離する。
    kernelLaunches: Mapping[App, PythonKernelLaunch]  # 静的に解決したlaunch。関数名を実行時の値として扱わない。
    numpyCalls: Mapping[App, PythonNumpyCall]  # NumPy呼出しの評価順・型と、省略しなかったoptionId/値の対応。
    arrayOperations: Mapping[App, PythonArrayOperation]  # 添字・配列属性・lenの静的な操作種別。
    moduleCalls: Mapping[App, ModuleCallBinding]  # NumPy呼出しの名前・引数番号の対応。省略した引数の値は補わない。
    diagnostics: Sequence[PythonDiagnostic]  # 同じノード・メッセージの重複を除き、ソース位置順で返す。1件以上ならコード生成禁止。
    module: Module  # この処理が対象とする構文解析済みのモジュール。
    api: DeviceApi  # 検証済みの機器API定義。型参照・nativeId・ABI指紋を共有する。
    globals: Mapping[str, PythonVariable]  # 全関数で共有する大域変数。
    functions: Mapping[str, PythonFunction]  # 登録されたユーザー関数と、その変数・戻り値の型。
    references: Mapping[RefVar, PythonBinding]  # 実際に解析した名前参照から束縛への対応。
    types: Mapping[Term, PythonType]  # 式から推論済みの型への対応。未定の式は登録しない。
    calls: Mapping[App, PythonCall]  # 呼出し式からユーザー関数またはAPI定義への対応。
    fields: Mapping[App, _PythonAnalysisFieldsValue]  # 属性式から所有クラスと公開フィールド定義への対応。


@dataclass(eq=False, kw_only=True)
class PythonAnalysisOptions:
    """remote.tsが独立した2ソースの解析へ渡す、実行先と生成済み代理クラスの公開名。"""
    target: Literal["esp32", "browser", "cpu"] | None = None  # 省略時は従来どおりESP32の機器APIを使う。
    externalKernels: Sequence[PythonKernelFunction] | None = None  # CPU用生成器から渡す、Python本体を持たない数値カーネルの署名。
    remote: _PythonAnalysisOptionsRemote | None = None  # RPC専用解析の許可。ブラウザ側は空の表、ESP32側は公開定義だけを渡す。
    modulePath: Path | None = None  # 解析対象のファイル。相対importの解決に使う。
    searchPaths: Sequence[Path] = ()  # 利用者の.pyモジュールを探すルート。
    stubPaths: Sequence[Path] = ()  # 自作Python専用の.pyiを追加で探すルート。
    moduleLoader: ModuleLoader | None = None  # 同じimportグラフで共有する読込み所有者。


@dataclass(eq=False, kw_only=True)
class PythonNumpyCall:
    """NumPy生成の静的情報。既定引数の値は命令列へ追加せず、C++が設定する。"""
    binding: ModuleCallBinding  # 共有宣言から得た関数と引数番号。
    owner: DeviceClass  # 戻り値のdtype・rankを持つ内部クラス。
    shape: builtins.list[Term]  # shape式を各軸へ分けた未評価式。
    dtypeCode: int  # dtype指定がある場合だけ使うVMコード。None=0、float32=1、uint8=2、object=3。


@dataclass(eq=False, kw_only=True)
class PythonArrayOperation:
    """実行時には本体を検証し、静的rankと操作を照合する。shapeは軸の整数を返す操作だけ。"""
    kind: Literal["item", "shape", "length", "size", "ndim", "itemsize"]  # 属性名または添字・長さ。
    owner: DeviceClass  # 対象のndarray型。


intType = _PythonTypeAlternative1(kind="int")
floatType = _PythonTypeAlternative1(kind="float")
strType = _PythonTypeAlternative1(kind="str")
noneType = _PythonTypeAlternative1(kind="none")
errorType = _PythonTypeAlternative1(kind="error")


def invalidApi(path: str) -> NoReturn:
    """
    API定義の形式不正を例外として報告する。
    :param path: 形式検査の対象位置。
    """
    raise ValueError("device-api.jsonの形式が不正です: " + path)


def record(value: builtins.object, path: str) -> dict[str, builtins.object]:
    """
    null・配列を除くオブジェクトであることを検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: プロパティを検証するためのオブジェクト。
    """
    if not isinstance(value, dict):
        invalidApi(path)
    return value


def list(value: builtins.object, path: str) -> builtins.list[builtins.object]:
    """
    要素数が65535以下の配列であることを検証する。要素自体は呼出し元が検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 検証対象の要素列。
    """
    if not isinstance(value, builtins.list) or len(value) > 65535:
        invalidApi(path)
    return value


def name(value: builtins.object, path: str) -> str:
    """
    空でない文字列であることを検証する。Python識別子としての字句検査は行わない。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 検証した名前。
    """
    if not isinstance(value, str) or not value:
        invalidApi(path)
    return value


def id(value: builtins.object, path: str, minimum: int = 1) -> int:
    """
    IDが指定した下限から65535までの整数であることを検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :param minimum: 許容するIDの下限。
    :return: 検証したID。
    """
    if type(value) is not int or not minimum <= value <= 65535:
        invalidApi(path)
    return value


def readType(value: builtins.object, path: str) -> PythonType:
    """
    JSONの型定義を読む。objectの参照先の存在はreadDeviceApiで別途検証する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :return: 型の種類と、objectの場合はクラスID。
    """
    data = record(value, path)
    kind = data.get("kind")
    if kind == "object":
        return _PythonTypeAlternative2(kind="object", classId=id(data.get("classId"), path))
    if kind not in {"int", "float", "str", "none"}:
        invalidApi(path)
    return _PythonTypeAlternative1(kind=kind)


def unique(items: builtins.list[T], path: str) -> builtins.list[T]:
    """
    同じ一覧のIDと名前がそれぞれ一意であることを検証する。
    :param items: IDと名前を持つ要素一覧。
    :param path: 形式検査の対象位置。
    :return: IDと名前の重複がないことを検査した要素一覧。
    """
    ids = set()
    names = set()
    for item in items:
        if item.id in ids or item.name in names:
            invalidApi(path + "（IDまたは名前の重複）")
        ids.add(item.id)
        names.add(item.name)
    return items


def readCallable(value: builtins.object, path: str, constructor: bool = False) -> DeviceCallable:
    """
    呼出し定義を読み、仮引数名の重複とNone型の引数を拒否する。
    :param value: 対象の値または式。
    :param path: 形式検査の対象位置。
    :param constructor: コンストラクター定義を読む指定。
    :return: 共通の呼出し定義。型参照とnativeIdの全体検証はreadDeviceApiが担当する。
    """
    data = record(value, path)
    parameters = []
    names = set()
    for item in list(data.get("parameters"), path):
        item = record(item, path)
        parameterName = name(item.get("name"), path)
        parameterType = readType(item.get("type"), path)
        if parameterName in names or parameterType.kind == "none":
            invalidApi(path)
        names.add(parameterName)
        parameters.append(_DeviceCallableParametersItem(name=parameterName, type=parameterType))
    result = DeviceCallable(id=id(data.get("id"), path, 0 if constructor else 1), nativeId=id(data.get("nativeId"), path), name=name(data.get("name"), path), parameters=parameters, returnType=readType(data.get("returnType"), path))
    if constructor:
        result.resultType = readType(data.get("resultType"), path)
    return result


def readDeviceApi(value: builtins.object) -> DeviceApi:
    """
    未検証のJSONから、名前解決に使う機器API定義を作る。
    :param value: 対象の値または式。
    :return: 形式検査済みのAPI定義。
    """
    data = record(value, "$")
    if data.get("schemaVersion") != 6 or data.get("callingConventionVersion") != 6 or data.get("stringPolicyVersion") != 3 or not isinstance(data.get("abiHash"), str) or re.fullmatch("[0-9a-f]{64}", data["abiHash"]) is None:
        invalidApi("version/abiHash")
    classes = []
    for item in list(data.get("classes"), "classes"):
        item = record(item, "classes")
        if item.get("kind") not in {"record", "device"}:
            invalidApi("classes.kind")
        fields = []
        for fieldData in list(item.get("fields"), "fields"):
            fieldData = record(fieldData, "fields")
            if type(fieldData.get("readable")) is not bool or type(fieldData.get("writable")) is not bool:
                invalidApi("fields")
            fields.append(DeviceField(id=id(fieldData.get("id"), "fields.id"), name=name(fieldData.get("name"), "fields.name"), type=readType(fieldData.get("type"), "fields.type"), readable=fieldData["readable"], writable=fieldData["writable"]))
        fields = unique(fields, "fields")
        methods = unique([readCallable(v, "methods") for v in list(item.get("methods"), "methods")], "methods")
        constructor = None if item.get("constructor") is None else readCallable(item["constructor"], "constructor", True)
        members = [*fields, *methods, *([constructor] if constructor is not None else [])]
        if item["kind"] == "device" and fields or len({member.name for member in members}) != len(members):
            invalidApi("classes.members")
        classes.append(DeviceClass(id=id(item.get("id"), "classes.id"), name=name(item.get("name"), "classes.name"), kind=item["kind"], constructor=constructor, methods=methods, fields=fields))
    classes = unique(classes, "classes")
    functions = unique([readCallable(item, "functions") for item in list(data.get("functions"), "functions")], "functions")
    if len({item.name for item in [*classes, *functions]}) != len(classes) + len(functions):
        invalidApi("classes/functions")
    classIds = {owner.id for owner in classes}
    nativeIds = set()

    def checkType(type: PythonType) -> None:
        """APIのobject型の参照先を検査する。

        :param type: 検査するAPI型。
        """
        if type.kind == "object" and type.classId not in classIds:
            invalidApi("classId=" + str(type.classId))

    def checkCallable(callable: DeviceCallable, qualifiedName: str) -> None:
        """nativeIdとAPIの引数・戻り値の制約を検査する。

        :param callable: 呼出し定義。
        :param qualifiedName: クラス名を含む呼出し名。
        """
        if callable.nativeId in nativeIds:
            invalidApi(qualifiedName + ".nativeId")
        nativeIds.add(callable.nativeId)
        checkType(callable.returnType)
        if callable.returnType.kind == "str":
            invalidApi(qualifiedName + ".returnType")
        for parameter in callable.parameters:
            checkType(parameter.type)
            if parameter.type.kind == "str" and qualifiedName not in {"print", "Display.print"}:
                invalidApi(qualifiedName + "." + parameter.name)
        if qualifiedName in {"print", "Display.print"} and (len(callable.parameters) != 1 or callable.parameters[0].name != "text" or callable.parameters[0].type.kind != "str" or callable.returnType.kind != "none"):
            invalidApi(qualifiedName)

    for owner in classes:
        if owner.constructor is not None:
            result = owner.constructor.resultType
            if result is None or result.kind != "object" or result.classId != owner.id:
                invalidApi(owner.name + ".constructor")
            checkCallable(owner.constructor, owner.name + ".__init__")
        for method in owner.methods:
            if method.name == "__init__":
                invalidApi(owner.name + ".methods")
            checkCallable(method, owner.name + "." + method.name)
        for field in owner.fields:
            checkType(field.type)
            if field.type.kind in {"str", "none"}:
                invalidApi(owner.name + "." + field.name)
    for fn in functions:
        checkCallable(fn, fn.name)
    modules = readModuleDefinitions(data.get("moduleDefinitionVersion"), data.get("modules"))
    if {item.name for item in modules} & {item.name for item in [*classes, *functions]}:
        invalidApi("modules（API名と衝突）")
    return DeviceApi(schemaVersion=6, callingConventionVersion=6, stringPolicyVersion=3, abiHash=data["abiHash"], classes=classes, functions=functions, modules=modules)


def valueSlotTypes(type: PythonType, api: DeviceApi) -> builtins.list[PythonType]:
    """
    すべてのPython値を1スロットへ配置する。record・ユーザー本体はGC参照を格納する。
    :param type: 処理する型。
    :param api: 検証済みのAPI定義。
    :return: 値の受渡しに使うスロット型の一覧。
    """
    if type.kind == "error" or type.kind == "object" and not any(owner.id == type.classId for owner in api.classes):
        raise ValueError("配置できない型です")
    return [type]


def loadDeviceApi(path: str | Path) -> DeviceApi:
    """
    指定したJSONファイルを読み、機器API定義として検証する同期入口。
    :param path: 読み込むdevice-api.jsonのファイルパス。
    :return: 検証済みの機器API定義。
    """
    return readDeviceApi(json.loads(Path(path).read_text(encoding="utf-8")))


def sameType(left: PythonType, right: PythonType) -> bool:
    """
    型の種類と、objectの場合はクラスIDが一致するかを調べる。
    :param left: 比較・統合する左側の型。
    :param right: 比較・統合する右側の型。
    :return: 同一型ならTrue。intとfloatは異なる型として扱う。
    """
    return left.kind == right.kind and (left.kind != "object" or right.kind == "object" and left.classId == right.classId)


def numeric(type: PythonType) -> bool:
    """
    数値演算の対象となる型かを調べる。
    :param type: 処理する型。
    :return: intまたはfloatならTrue。
    """
    return type.kind in {"int", "float"}


class PythonResolver:
    """1つのモジュールの宣言収集・名前解決・型推論を管理する。"""
    remoteNames: set[str]  # from remote importで導入した読取専用の代理名。再束縛・仮引数による隠蔽を拒否する。
    remoteImports: dict[Statement, builtins.list[PythonVariable]]  # import文と、その文で初期化する代理の大域スロット。
    kernelAnalysis: PythonKernelAnalysis  # kernel.tsが通常VMと独立して検査した数値関数。
    kernelLaunches: dict[App, PythonKernelLaunch]  # 通常の型推論で検査するlaunchとその未評価引数。
    globals: dict[str, PythonVariable]  # 全関数で共有する大域変数の型と配置。
    functions: dict[str, PythonFunction]  # ユーザー関数またはAPI関数の名前と定義を管理する一覧。
    references: dict[RefVar, PythonBinding]  # 元の名前参照から解決済みの束縛へ対応付ける表。
    types: dict[Term, PythonType]  # 式のノードから単一の推論型へ対応付ける表。
    calls: dict[App, PythonCall]  # 呼出し式からAPI定義またはユーザー関数へ対応付ける表。
    fields: dict[App, _PythonAnalysisFieldsValue]  # 属性式から所有クラスと公開フィールド定義へ対応付ける表。
    diagnostics: builtins.list[PythonDiagnostic]  # 検出した意味エラーの位置と説明。コード生成前に全件の有無を確認する。
    reported: dict[AbstractSyntaxNode, set[str]]  # 反復をまたぐ診断の重複をノードとメッセージの組で除く。
    invalidDeclarations: set[AbstractSyntaxNode]  # 束縛や本体の解析から除外する不正な宣言。
    invalidCalls: set[PythonFunction]  # 引数の個数が不一致だった呼出し先。
    validCalls: set[PythonFunction]  # 引数の個数が一致した呼出し先。引数型の正否とは別に記録する。
    classes: dict[str, DeviceClass]  # importなしで解決するAPIクラス名と定義の索引。
    userFields: dict[DeviceClass, dict[str, AbstractSyntaxNode]]  # __init__のself代入から決める固定フィールド名と宣言位置。型は反復中に推論する。
    moduleAliases: dict[str, ModuleDefinition]  # モジュール直下のimportから作る別名対応。実行時のモジュールオブジェクトは作らない。
    validImports: set[Statement]  # モジュール直下で検証済みのimport文。
    moduleCalls: dict[App, ModuleCallBinding]  # 名前と引数番号の対応。NumPyの実行情報はnumpyCallsへ分ける。
    numpyCalls: dict[App, PythonNumpyCall]  # NumPy生成の型と引数式。反復中も同じノードへ上書きする。
    arrayOperations: dict[App, PythonArrayOperation]  # 添字・属性・lenをコード生成へ渡す表。
    arrayParents: dict[int, int]  # 同じ束縛へ合流したobject配列型の統合先。寿命や実体の所有表ではない。
    nativeFunctions: dict[str, DeviceCallable]  # importなしで解決するAPI関数名と定義の索引。
    scope: PythonFunction | None  # 現在解析中の関数。Noneはモジュール直下。
    changed: bool  # 現在の反復で型が更新されたか。
    checking: bool  # 型の初回収束後にAPIの引数・代入型の適合検査を有効にする。
    module: Module  # この処理が対象とする構文解析済みのモジュール。
    api: DeviceApi  # 検証済みAPI。解析中に追加するクラスとフィールドは各解析が所有する。
    options: PythonAnalysisOptions  # 実行先とRPCの公開定義。構文木や他VMの変数表を含めない。

    def createFunction(self, node: Fn, owner: DeviceClass | None = None) -> PythonFunction:
        """関数の束縛と仮引数の共有推論状態を登録する。

        :param node: 元の関数宣言。
        :param owner: メソッドの所属クラス。通常関数ではNone。
        :return: 宣言順の仮引数と局所表を持つ関数情報。
        """
        name = owner.name + "." + node.name if owner is not None else node.name
        globals = collectScopeGlobals(node.block, node.args, self.fail)
        fn = PythonFunction(name=name, owner=owner, node=node, parameters=[], variables={}, globalNames=globals,
                            resolver=self)
        for index, declaration in enumerate(node.args):
            type = _PythonTypeAlternative2(kind="object", classId=owner.id) if owner is not None and index == 0 else None
            variable = PythonVariable(name=declaration.name, scope="local", slot=-1, declaration=declaration, type=type)
            fn.parameters.append(variable)
            fn.variables[declaration.name] = variable
        self.functions[name] = fn
        self.importBindings[fn] = {}
        if owner is None:
            self.exports[node.name] = _PythonBindingAlternative4(kind="function", definition=fn)
        return fn

    def addImportBinding(self, bindings: dict[str, PythonBinding], name: str, binding: PythonBinding,
                         node: Statement, scope: PythonFunction | None) -> None:
        """importで導入する名前をスコープへ登録する。

        from-importした変数の束縛はコピーし、型の供給元だけを参照する。

        :param bindings: 対象スコープのimport表。
        :param name: 別名を適用したローカル名。
        :param binding: import元の束縛。
        :param node: 元のimport文。
        :param scope: 所属関数。モジュール直下ではNone。
        """
        if name in bindings or name in self.classes or name in self.functions:
            self.fail(node, "import名が既存の宣言と衝突しています: " + name)
            return
        if binding.kind == "variable":
            variables = self.globals if scope is None or name in scope.globalNames else scope.variables
            variable = variables.get(name)
            if variable is None:
                variable = PythonVariable(name=name, scope="global" if variables is self.globals else "local",
                                          slot=-1, declaration=node, type=binding.variable.type,
                                          importedFrom=binding.variable)
                variables[name] = variable
            binding = _PythonBindingAlternative1(kind="variable", variable=variable)
        bindings[name] = binding
        if scope is None:
            self.exports[name] = binding

    def qualifiedBinding(self, term: Term) -> PythonBinding | None:
        """名前またはモジュール属性を束縛へ解決する。

        :param term: 名前参照またはドットで連なる属性式。
        :return: モジュール側の束縛。インスタンス属性の場合はNone。
        """
        if isinstance(term, RefVar):
            return self.binding(term)
        if isinstance(term, App) and term.fncName() == ".":
            receiver = self.qualifiedBinding(term.args[0])
            if receiver is not None and receiver.kind == "module":
                assert isinstance(term.args[1], RefVar), "属性名には名前参照が必要です"
                name = term.args[1].name
                binding = receiver.module.exports.get(name)
                if binding is None:
                    try:
                        child = self.moduleLoader.loadChild(receiver.module, name)
                        binding = _PythonBindingModule(kind="module", module=child)
                    except (OSError, ValueError):
                        self.fail(term, "モジュールに名前がありません: " + receiver.module.name + "." + name)
                        return _PythonBindingAlternative6(kind="error")
                return binding
        return None

    def containerType(self, name: str, element: PythonType | None, node: Term | None = None) -> PythonType:
        """列の名前と要素型に対応する静的クラスを得る。

        :param name: list・tuple・rangeの種別。
        :param element: 要素の型。未定の場合はNone。
        :param node: リテラル等の独立した要素型を所有する元ノード。
        :return: 列クラスを参照するobject型。
        """
        key = (name, node if node is not None else (element.kind, getattr(element, "classId", None)) if element is not None else None)
        owner = self.moduleLoader.containerClasses.get(key)
        if owner is None:
            owner = DeviceClass(id=self.moduleLoader.nextClassId(), name=name + "[" + (self.typeName(element) if element else "?") + "]",
                                kind="record", constructor=None, methods=[], fields=[], container=name, elementType=element)
            self.moduleLoader.containerClasses[key] = owner
            self.api.classes.append(owner)
        elif element is not None:
            merged = self.merge(owner.elementType, element, node or self.module)
            if merged is not None and (owner.elementType is None or not sameType(owner.elementType, merged)):
                owner.elementType = merged
                self.changed = True
        return _PythonTypeAlternative2(kind="object", classId=owner.id)

    def builtinCall(self, name: str, app: App, args: Sequence[Term]) -> PythonType | None:
        """言語組込みの呼出しを検査する。

        :param name: 組込み関数名。
        :param app: 呼出しの元ノード。
        :param args: 明示引数の一覧。
        :return: 呼出しの戻り値型。推論途中ではNone。
        """
        if name == "launch":
            return self.kernelLaunch(app)
        if any(isinstance(arg, KeywordArgument) for arg in args):
            return self.fail(app, "この組込み関数のキーワード引数は未対応です")
        if name == "range":
            if not 1 <= len(args) <= 3:
                return self.fail(app, "rangeには1～3引数が必要です")
            for argument in args:
                self.requireNumeric(self.expression(argument), argument, True)
            return self.containerType("range", intType, app)
        if name in {"int", "float", "str", "bool"}:
            if len(args) > 1:
                return self.fail(app, "型変換には0～1引数を指定してください")
            for argument in args:
                self.expression(argument)
            return {"int": intType, "float": floatType, "str": strType, "bool": intType}[name]
        if name in {"list", "tuple"}:
            if len(args) > 1:
                return self.fail(app, "列の生成には0～1引数を指定してください")
            owner = self.owner(args[0]) if args else None
            element = owner.elementType if owner is not None else None
            return self.containerType(name, element, app)
        if len(args) != 1:
            return self.fail(app, name + "には1引数が必要です")
        actual = self.expression(args[0])
        if actual is None:
            return None
        if name == "len" and actual.kind == "str":
            return intType
        owner = self.owner(args[0])
        if owner is None or owner.container is None and owner.array is None:
            return self.fail(app, "列または配列が必要です")
        if name == "len":
            if owner.array is not None:
                self.arrayOperations[app] = PythonArrayOperation(kind="length", owner=owner)
            return intType
        if owner.container is not None:
            element = owner.elementType
        else:
            assert owner.array is not None, "列以外には配列の型情報が必要です"
            element = floatType if owner.array.dtype == "float32" else intType
        self.requireNumeric(element, app)
        return element

    def prepare(self) -> None:
        """宣言を先に登録し、importと注釈を解決する。"""
        if self.prepared:
            return
        self.prepared = True
        record = self.moduleLoader.register(self)
        self.registerClasses()
        for node in self.module.block.statements:
            if isinstance(node, Fn):
                if node.name in self.functions or node.name in self.classes or not self.module.isStub and node.name in self.nativeFunctions:
                    self.fail(node, "関数名が重複しています: " + node.name)
                else:
                    self.createFunction(node)
        self.registerModuleImports()
        self.collect(self.module.block)
        for fn in self.functions.values():
            if self.numericFunction(fn.node):
                continue
            self.scope = fn
            for variable, declaration in zip(fn.parameters, fn.node.args):
                if declaration.annotation is not None:
                    variable.type = self.annotationType(declaration.annotation)
            if fn.node.returnAnnotation is not None:
                fn.type = self.annotationType(fn.node.returnAnnotation)
            self.collect(fn.node.block, fn)
        self.scope = None
        record.ready = True

    def finalize(self) -> None:
        """未定型を診断し、正常な結果にだけスロットを配置する。"""
        self.normalizeArrays()
        groups = [(self.globals, 0), *[(fn.variables, 2) for fn in self.functions.values() if not self.numericFunction(fn.node)]]
        for variables, start in groups:
            slot = start
            for variable in variables.values():
                if variable.type is None and variable.importedFrom is not None:
                    variable.type = variable.importedFrom.type
                if variable.type is None:
                    variable.type = self.fail(variable.declaration, "変数の型を推論できません: " + variable.name)
                variable.slot = slot
                slot += 1
            if slot > 65536:
                self.fail(self.module, "変数のスロット数が上限を超えています")
        for fn in self.functions.values():
            if fn.type is None and not self.numericFunction(fn.node):
                fn.type = self.fail(fn.node, "戻り値型を推論できません: " + fn.name)

    def __init__(self, module: Module, api: DeviceApi, options: PythonAnalysisOptions | None = None) -> None:
        """
        構文木・検証済みAPI・解析条件を受け取る。
        :param module: 構文解析済みのモジュール。
        :param api: 検証済みのAPI定義。
        :param options: 解析条件。NoneはTypeScript版の省略時の条件を指定する。
        """
        from .moduleLoader import ModuleLoader

        self.module = module
        self.api = api
        self.options = options or PythonAnalysisOptions()
        self.module.sourcePath = self.options.modulePath or self.module.sourcePath
        self.moduleLoader = self.options.moduleLoader or ModuleLoader(api, self.options, self.module.sourcePath)
        self.moduleLoader.resolvers.append(self)
        self.remoteNames = set()
        self.remoteImports = {}
        self.kernelLaunches = {}
        self.globals = {}
        self.functions = {}
        self.references = {}
        self.types = {}
        self.calls = {}
        self.fields = {}
        self.diagnostics = []
        self.reported = {}
        self.invalidDeclarations = set()
        self.invalidCalls = set()
        self.validCalls = set()
        self.classes = {owner.name: owner for owner in api.classes if owner.userClass is None and owner.container is None}
        self.userFields = {}
        self.moduleAliases = {}
        self.validImports = set()
        self.moduleCalls = {}
        self.numpyCalls = {}
        self.arrayOperations = {}
        self.arrayParents = {}
        self.nativeFunctions = {fn.name: fn for fn in api.functions}
        self.scope = None
        self.changed = False
        self.checking = False
        self.prepared = False
        self.importBindings = {None: {}}
        self.exports = {}
        self.kernelAnalysis = analyzePythonKernels(module, self.fail, self.options.externalKernels)
        self.result = PythonAnalysis(target=self.options.target or "esp32", kernelAnalysis=self.kernelAnalysis, kernelLaunches=self.kernelLaunches, numpyCalls=self.numpyCalls, arrayOperations=self.arrayOperations, moduleCalls=self.moduleCalls, diagnostics=self.diagnostics, module=module, api=api, globals=self.globals, functions=self.functions, references=self.references, types=self.types, calls=self.calls, fields=self.fields)

    def fail(self, node: AbstractSyntaxNode, message: str) -> PythonType:
        """
        意味エラーの位置・メッセージ・対応ノードを記録し、解析を続ける。
        :param node: 対象の構文木ノード。
        :param message: 報告する診断メッセージ。
        :return: 後続の解析へ伝播するerror型。
        """
        messages = self.reported.setdefault(node, set())
        if message not in messages:
            messages.add(message)
            self.diagnostics.append(PythonDiagnostic(charPos=node.charPos, message=message, node=node, sourcePath=self.module.sourcePath))
        return errorType

    def typeName(self, type: PythonType) -> str:
        """
        診断に表示する型名を取得する。
        :param type: 処理する型。
        :return: APIクラス名、または型の種類。
        """
        if type.kind == "object":
            owner = next((owner for owner in self.api.classes if owner.id == type.classId), None)
            return owner.name if owner is not None else "不明なクラス"
        return type.kind

    def canonicalOwner(self, owner: DeviceClass) -> DeviceClass:
        """
        合流したobject配列型の代表を得る。要素型の循環を展開せずIDだけで追跡する。
        :param owner: 対象を所有するクラス。
        :return: 型統合後の代表クラス。
        """
        classId = owner.id
        while classId in self.arrayParents:
            classId = self.arrayParents[classId]
        return next(item for item in self.api.classes if item.id == classId)

    def canonicalType(self, type: PythonType | None) -> PythonType | None:
        """
        参照型のIDを代表へ置き換える。
        :param type: 処理する型。
        :return: 同じ値種別を持つ正規化型。未定ならNone。
        """
        if type is None or type.kind != "object":
            return type
        owner = next(item for item in self.api.classes if item.id == type.classId)
        return _PythonTypeAlternative2(kind="object", classId=self.canonicalOwner(owner).id)

    def merge(
        self,
        left: PythonType | None,
        right: PythonType | None,
        node: AbstractSyntaxNode,
    ) -> PythonType | None:
        """
        変数・式・戻り値に単一の型を割り当てるため、2つの推論結果を統合する。
        :param left: 比較・統合する左側の型。
        :param right: 比較・統合する右側の型。
        :param node: 対象の構文木ノード。
        :return: 統合した型。両方が未定ならNone、不整合ならerror。
        """
        left = self.canonicalType(left)
        right = self.canonicalType(right)
        if left is None:
            return right
        if right is None:
            return left
        if left.kind == "error" or right.kind == "error":
            return errorType
        if sameType(left, right):
            return left
        if numeric(left) and numeric(right):
            return floatType
        if left.kind == "none" and right.kind == "object":
            return right
        if right.kind == "none" and left.kind == "object":
            return left
        if left.kind == right.kind == "object":
            first = next(owner for owner in self.api.classes if owner.id == left.classId)
            second = next(owner for owner in self.api.classes if owner.id == right.classId)
            if first.container is not None and first.container == second.container:
                element = self.merge(first.elementType, second.elementType, node)
                if element is not None and (first.elementType is None or not sameType(first.elementType, element)):
                    first.elementType = element
                    self.changed = True
                self.arrayParents[second.id] = first.id
                return left
            if first.array is not None and second.array is not None and first.array.dtype == second.array.dtype and first.array.rank == second.array.rank:
                element = self.merge(first.array.elementType, second.array.elementType, node)
                if element is not None and (first.array.elementType is None or not sameType(first.array.elementType, element)):
                    first.array.elementType = element
                    self.changed = True
                self.arrayParents[second.id] = first.id
                return left
        return self.fail(node, "型が一致しません: " + self.typeName(left) + " / " + self.typeName(right))

    def update(
        self,
        target: PythonVariable | PythonFunction,
        type: PythonType | None,
        node: AbstractSyntaxNode,
    ) -> None:
        """
        束縛の型を統合し、変化があれば次の推論反復を必要とする状態にする。
        :param target: 推論型を更新する変数または関数。
        :param type: 処理する型。
        :param node: 対象の構文木ノード。
        """
        merged = self.merge(target.type, type, node)
        if merged is not None and (target.type is None or not sameType(target.type, merged)):
            target.type = merged
            self.changed = True

    def remember(self, term: Term, type: PythonType | None) -> PythonType | None:
        """
        式の型を既存の結果と統合して記録し、変化を推論反復へ通知する。
        :param term: 解析または整形する式。
        :param type: 処理する型。
        :return: 統合した型。未定なら表へ追加せずundefinedを返す。
        """
        type = self.canonicalType(type)
        if type is not None:
            self.types[term] = type
        return type

    def reserved(self, name: str, kernelDeclaration: bool = False) -> bool:
        """
        API名または組込み定数名との衝突を調べる。
        :param name: 宣言または解決する名前。
        :param kernelDeclaration: カーネル自身の宣言として予約名を検査する指定。
        :return: 定数・組込み・カーネル名、クラス名、API関数名、import済み別名ならTrue。
        """
        return name in {"True", "False", "None", "Ellipsis", "range", "len", "int", "float", "str", "bool", "list", "tuple", "sum", "launch"} or name in self.classes or name in self.nativeFunctions or (not kernelDeclaration and name in self.kernelAnalysis.kernels)

    def registerClasses(self) -> None:
        """
        ユーザークラスとメソッドを登録し、__init__のself代入から固定フィールド名を収集する。
        """
        for node in self.module.block.statements:
            if not isinstance(node, ClassDefinition):
                continue
            if node.name in self.classes or node.name in self.nativeFunctions or node.name in self.functions:
                self.fail(node, "クラス名が重複しています: " + node.name)
                self.invalidDeclarations.add(node)
                continue
            owner = DeviceClass(id=self.moduleLoader.nextClassId(), name=node.name, kind="record", constructor=None, methods=[], fields=[], userClass=node, userMethods={})
            self.classes[node.name] = owner
            self.api.classes.append(owner)
            self.userFields[owner] = {}
            self.exports[node.name] = _PythonBindingAlternative2(kind="class", definition=owner)
        for owner in builtins.list(self.classes.values()):
            if owner.userClass is None or owner not in self.userFields:
                continue
            for statement in owner.userClass.block.statements:
                if isinstance(statement, Fn):
                    if statement.name in owner.userMethods:
                        self.fail(statement, "メソッド名が重複しています: " + statement.name)
                        continue
                    if not statement.args or statement.args[0].name != "self":
                        self.fail(statement, "メソッドの先頭引数はselfにしてください")
                    fn = self.createFunction(statement, owner)
                    owner.userMethods[statement.name] = fn
                    nodes = []
                    statement.block.getAll(nodes)
                    for item in nodes:
                        if statement.name == "__init__" and isinstance(item, App) and item.isAssignmentApp():
                            target = item.args[0]
                            if isinstance(target, App) and target.fncName() == "." and isinstance(target.args[0], RefVar) and target.args[0].name == "self":
                                assert isinstance(target.args[1], RefVar), "属性名には名前参照が必要です"
                                self.userFields[owner].setdefault(target.args[1].name, target)
                elif isinstance(statement, TypedDeclarationStatement):
                    if not self.module.isStub:
                        self.fail(statement, "クラス直下のフィールド宣言は.pyiでのみ使用できます")
                    fieldType = self.annotationType(statement.annotation)
                    owner.fields.append(DeviceField(id=len(owner.fields) + 1, name=statement.name, type=fieldType, readable=True, writable=True))
                elif not (statement.keyword == "pass" or isinstance(statement, CallStatement) and isinstance(statement.app, Str)):
                    self.fail(statement, "クラス本体はメソッド定義とフィールド宣言にしてください")

    def userArguments(
        self,
        app: App,
        args: builtins.list[Term],
        fn: PythonFunction,
        offset: int = 0,
    ) -> PythonType | None:
        """
        ユーザーメソッドの明示引数を仮引数型へ統合する。
        :param app: 対象の呼出し式または演算式。
        :param args: ソース順の引数一覧。
        :param fn: 対象の関数宣言または解析情報。
        :param offset: 明示引数と仮引数を対応付ける開始位置。
        :return: 推論済みの戻り値型。不正な個数・型ならerror。
        """
        declared = fn.node.args[offset:]
        assigned = set()
        position = 0
        valid = True
        for argument in args:
            if isinstance(argument, KeywordArgument):
                index = next((i for i, item in enumerate(declared) if item.name == argument.name), None)
                value = argument.value
            else:
                index = position if position < len(declared) and declared[position].parameterKind != "keywordOnly" else None
                position += 1
                value = argument
            actual = self.expression(value)
            if index is None:
                self.fail(argument, "未知のキーワード引数または位置引数が多すぎます")
                valid = False
                continue
            if index in assigned:
                self.fail(argument, "引数が重複しています: " + declared[index].name)
                valid = False
            assigned.add(index)
            parameter = fn.parameters[index + offset]
            if declared[index].annotation is not None:
                expected = parameter.type
                valid = self.compatible(actual, expected, argument) and valid
            else:
                self.update(parameter, actual, argument)
        for index, declaration in enumerate(declared):
            if index not in assigned:
                if declaration.defaultValue is None:
                    self.fail(app, "必須引数がありません: " + declaration.name)
                    valid = False
                elif not isinstance(declaration.defaultValue, RefVar) or declaration.defaultValue.name != "Ellipsis":
                    definingResolver = fn.resolver or self
                    previous = definingResolver.scope
                    definingResolver.scope = None
                    try:
                        defaultType = definingResolver.expression(declaration.defaultValue)
                        if declaration.annotation is not None:
                            definingResolver.compatible(defaultType, fn.parameters[index + offset].type,
                                                        declaration.defaultValue)
                        else:
                            self.update(fn.parameters[index + offset], defaultType, declaration)
                    finally:
                        definingResolver.scope = previous
        if valid:
            self.validCalls.add(fn)
        else:
            self.invalidCalls.add(fn)
        return fn.type if valid else errorType

    def registerModuleImports(self) -> None:
        """
        絶対importとfrom-importを読み、名前・別名を各スコープへ登録する。

        numpyは既存API定義、通常のモジュールとシステム宣言はModuleLoaderから解決する。
        対象のコードは実行せず、相対・循環・ワイルドカードimportは診断する。
        """
        for scope, block in [(None, self.module.block), *[(fn, fn.node.block) for fn in self.functions.values()]]:
            nodes = []
            block.getAll(nodes)
            for statement in nodes:
                if not isinstance(statement, Statement) or statement.keyword != "import":
                    continue
                parentFunction = next((parent for parent in statement.ancestors()[1:] if isinstance(parent, Fn)), None)
                if (scope is None and parentFunction is not None) or (scope is not None and parentFunction is not scope.node):
                    continue
                imported = self.importBindings.setdefault(scope, {})
                try:
                    if statement.moduleName is None:
                        for item in statement.imports:
                            builtin = next((module for module in self.api.modules if module.name == item.name), None)
                            if builtin is not None:
                                binding = _PythonBindingBuiltinModule(kind="builtinModule", definition=builtin)
                                if scope is None:
                                    self.moduleAliases[item.alias or item.name] = builtin
                            else:
                                loaded = self.moduleLoader.load(item.name, self.module.sourcePath)
                                module = loaded if item.alias else self.moduleLoader.topModule(item.name, loaded)
                                binding = _PythonBindingModule(kind="module", module=module)
                            self.addImportBinding(imported, item.alias or item.name.split(".")[0], binding, statement, scope)
                    else:
                        loaded = self.moduleLoader.load(statement.moduleName, self.module.sourcePath, statement.importLevel)
                        for item in statement.imports:
                            binding = loaded.exports.get(item.name)
                            if binding is None:
                                child = self.moduleLoader.loadChild(loaded, item.name)
                                binding = _PythonBindingModule(kind="module", module=child)
                            self.addImportBinding(imported, item.alias or item.name, binding, statement, scope)
                    self.validImports.add(statement)
                except (OSError, ValueError, SyntaxError) as error:
                    self.fail(statement, str(error))

    def resolveModuleCall(self, app: App) -> bool:
        """
        別名.関数をモジュール定義へ結び、引数をソース順に対応付ける。
        :param app: 対象の呼出し式または演算式。
        :return: モジュール呼出しとして処理した場合はTrue。
        """
        if app.fncName() != "()" or not isinstance(app.args[0], App) or app.args[0].fncName() != ".":
            return False
        target = app.args[0]
        receiver = self.qualifiedBinding(target.args[0])
        if receiver is None or receiver.kind != "builtinModule":
            return False
        assert isinstance(target.args[1], RefVar), "属性名には名前参照が必要です"
        name = target.args[1].name
        definition = next((fn for fn in receiver.definition.functions if fn.name == name), None)
        if definition is None:
            self.remember(app, self.fail(app, "組込みモジュールに関数がありません: " + name))
            return True
        arguments = bindModuleArguments(definition, app.args[1:], app, self.fail)
        binding = ModuleCallBinding(module=receiver.definition, definition=definition, arguments=arguments)
        self.moduleCalls[app] = binding
        shape = next((item.value for item in arguments if item.parameter.type == "shape"), None)
        if shape is None:
            self.remember(app, self.fail(app, "shape引数が必要です"))
            return True
        axes = shape.args if isinstance(shape, App) and shape.fncName() == "," else [shape]
        for axis in axes:
            self.requireNumeric(self.expression(axis), axis, True)
        dtype = "float32"
        dtypeCode = 0
        for item in arguments:
            if item.parameter.name == "dtype":
                value = item.value
                valueReceiver = self.qualifiedBinding(value.args[0]) if isinstance(value, App) and value.fncName() == "." and isinstance(value.args[0], RefVar) else None
                if isinstance(value, App) and valueReceiver is not None and valueReceiver.kind == "builtinModule":
                    assert isinstance(value.args[1], RefVar), "属性名には名前参照が必要です"
                    dtypeName = value.args[1].name
                elif isinstance(value, RefVar) and value.name == "object":
                    dtypeName = "object_"
                else:
                    self.fail(value, "dtypeはモジュールの定数にしてください")
                    dtypeName = "float32"
                dtype = {"float32": "float32", "uint8": "uint8", "object_": "object"}.get(dtypeName)
                if dtype is None:
                    self.fail(value, "未対応のdtypeです")
                    dtype = "float32"
                dtypeCode = {"float32": 1, "uint8": 2, "object": 3}[dtype]
            elif item.parameter.type != "shape":
                self.expression(item.value)
        key = (dtype, len(axes))
        owner = self.moduleLoader.arrayClasses.get(key)
        if owner is None:
            owner = DeviceClass(id=self.moduleLoader.nextClassId(), name=f"ndarray[{dtype},{len(axes)}]", kind="record", constructor=None, methods=[], fields=[], array=_DeviceClassArray(dtype=dtype, rank=len(axes)))
            self.moduleLoader.arrayClasses[key] = owner
            self.api.classes.append(owner)
        self.numpyCalls[app] = PythonNumpyCall(binding=binding, owner=owner, shape=axes, dtypeCode=dtypeCode)
        self.remember(app, _PythonTypeAlternative2(kind="object", classId=owner.id))
        return True

    def addVariable(
        self,
        name: str,
        declaration: AbstractSyntaxNode,
        scope: PythonFunction | None = None,
    ) -> PythonVariable | None:
        """
        指定したスコープに変数を登録する。同名の変数があれば既存の束縛を再利用する。
        :param name: 宣言または解決する名前。
        :param declaration: 名前の宣言元ノード。
        :param scope: 対象の関数スコープ。Noneはモジュール直下。
        :return: 初期状態が型未定・slot=-1の変数、既存変数、または宣言不正ならundefined。
        """
        variables = self.globals if scope is None or name in scope.globalNames else scope.variables
        if name in variables:
            return variables[name]
        if self.reserved(name) or name in self.functions or name in self.importBindings.get(scope, {}):
            self.fail(declaration, "宣言済みの名前には代入できません: " + name)
            self.invalidDeclarations.add(declaration)
            return None
        variable = PythonVariable(name=name, scope="global" if variables is self.globals else "local", slot=-1, declaration=declaration)
        variables[name] = variable
        if variables is self.globals:
            self.exports[name] = _PythonBindingAlternative1(kind="variable", variable=variable)
        return variable

    def collect(self, block: BlockStatement, scope: PythonFunction | None = None) -> None:
        """
        型推論に先立ち、ブロックをまたぐ代入先を収集する。
        :param block: 対象の文列。
        :param scope: 対象の関数スコープ。Noneはモジュール直下。
        """
        for statement in block.statements:
            if isinstance(statement, (Fn, ClassDefinition)):
                continue
            if isinstance(statement, TypedDeclarationStatement):
                variable = self.addVariable(statement.name, statement, scope)
                if variable is not None:
                    variable.type = self.annotationType(statement.annotation)
            elif isinstance(statement, CallStatement) and isinstance(statement.app, App) and statement.app.isAssignmentApp():
                target = statement.app.args[0]
                if isinstance(target, RefVar):
                    self.addVariable(target.name, target, scope)
            elif isinstance(statement, IfStatement):
                self.collect(statement.ifBlock, scope)
                if statement.elseIf is not None:
                    self.collect(BlockStatement([statement.elseIf]), scope)
                if statement.elseBlock is not None:
                    self.collect(statement.elseBlock, scope)
            elif isinstance(statement, (ForStatement, WhileStatement)):
                if isinstance(statement, ForStatement):
                    self.addVariable(statement.initializer.name, statement.initializer, scope)
                self.collect(statement.block, scope)

    def binding(self, ref: RefVar) -> PythonBinding:
        """
        名前を解決し、参照ノードから束縛への対応を記録する。
        :param ref: 解決する名前参照。
        :return: 変数・クラス・関数・定数またはerrorへの束縛。
        """
        if ref.name in {"True", "False", "None", "Ellipsis"}:
            binding = _PythonBindingAlternative5(kind="constant", name=ref.name, type=noneType if ref.name in {"None", "Ellipsis"} else intType)
        elif self.scope is not None and ref.name in self.scope.variables and ref.name not in self.scope.globalNames:
            binding = _PythonBindingAlternative1(kind="variable", variable=self.scope.variables[ref.name])
        elif self.scope is not None and ref.name in self.importBindings.get(self.scope, {}) and ref.name not in self.scope.globalNames:
            binding = self.importBindings[self.scope][ref.name]
        elif ref.name in self.globals:
            binding = _PythonBindingAlternative1(kind="variable", variable=self.globals[ref.name])
        elif ref.name in self.importBindings[None]:
            binding = self.importBindings[None][ref.name]
        elif ref.name in self.classes:
            binding = _PythonBindingAlternative2(kind="class", definition=self.classes[ref.name])
        elif ref.name in self.functions and self.functions[ref.name].owner is None:
            binding = _PythonBindingAlternative4(kind="function", definition=self.functions[ref.name])
        elif ref.name in self.nativeFunctions:
            binding = _PythonBindingAlternative3(kind="native", definition=self.nativeFunctions[ref.name])
        else:
            self.fail(ref, "未定義の名前です: " + ref.name)
            binding = _PythonBindingAlternative6(kind="error")
        self.references[ref] = binding
        return binding

    def requireNumeric(self, type: PythonType | None, term: Term, integer: bool = False) -> bool:
        """
        数値または整数に限定される演算の型制約を検査する。
        :param type: 処理する型。
        :param term: 解析または整形する式。
        :param integer: 整数型だけを許す指定。
        :return: 未定または制約を満たすならTrue、errorまたは制約違反ならfalse。
        """
        if type is None or type.kind == "error":
            return type is None
        if not numeric(type) or integer and type.kind != "int":
            self.fail(term, "整数が必要です" if integer else "数値が必要です")
            return False
        return True

    def compatible(self, actual: PythonType | None, expected: PythonType | None, node: AbstractSyntaxNode) -> bool:
        """
        API引数・フィールド代入の型を検査する。暗黙変換はintからfloatだけを許す。
        :param actual: 実際の推論型。未定の場合はNone。
        :param expected: 要求する型。推論途中で未定の場合はNone。
        :param node: 対象の構文木ノード。
        :return: 保留中または適合ならTrue、errorまたは型不一致ならfalse。
        """
        if actual is None or expected is None:
            return True
        if actual.kind == "error" or expected.kind == "error":
            return False
        if sameType(actual, expected) or actual.kind == "int" and expected.kind == "float" or actual.kind == "none" and expected.kind == "object":
            return True
        if actual.kind == expected.kind == "object":
            owner = next(item for item in self.api.classes if item.id == actual.classId)
            other = next(item for item in self.api.classes if item.id == expected.classId)
            if owner.container is not None and owner.container == other.container and owner.elementType is not None and other.elementType is not None:
                return self.compatible(owner.elementType, other.elementType, node)
        if self.checking:
            self.fail(node, "型が一致しません: " + self.typeName(expected) + "が必要ですが" + self.typeName(actual) + "です")
        return False

    def owner(self, term: Term) -> DeviceClass | None:
        """
        属性の対象式を解析し、APIクラスを取得する。
        :param term: 解析または整形する式。
        :return: 対象のクラス。未定・errorならundefined、非objectなら診断してundefined。
        """
        type = self.expression(term)
        return next((owner for owner in self.api.classes if type is not None and type.kind == "object" and owner.id == type.classId), None)

    def arrayItem(self, app: App, write: bool = False) -> PythonType | None:
        """
        添字をndarrayの要素またはshapeの軸として解決する。部分配列・スライスは作らない。
        :param app: 対象の呼出し式または演算式。
        :param write: 書込み先として検査する指定。
        :return: 要素型またはshapeのint。推論途中はundefined、不正ならerror。
        """
        owner = self.owner(app.args[0])
        for index in app.args[1:]:
            self.requireNumeric(self.expression(index), index, True)
        if owner is None:
            type = self.types.get(app.args[0])
            if type is not None and type.kind == "str" and not write:
                return strType
            return None if type is None else self.fail(app, "添字の対象は配列・列・文字列にしてください")
        if owner.container is not None:
            if len(app.args) != 2 or write and owner.container in {"tuple", "range"}:
                return self.fail(app, "この列の添字操作は使用できません")
            return owner.elementType
        if owner.array is None or len(app.args) - 1 != owner.array.rank:
            return self.fail(app, "配列の次元数と添字の個数が一致しません")
        self.arrayOperations[app] = PythonArrayOperation(kind="item", owner=owner)
        return owner.array.elementType if owner.array.dtype == "object" else floatType if owner.array.dtype == "float32" else intType

    def truthExpression(self, term: Term) -> PythonType | None:
        """
        条件式を解析する。数値配列全体の真偽は定義せず、長さや要素を明示させる。
        :param term: 解析または整形する式。
        :return: 推論した型。不正な真偽変換ではerror。
        """
        type = self.expression(term)
        if type is not None and type.kind not in {"int", "float", "object", "none", "str", "error"}:
            self.fail(term, "条件として使用できない型です")
        return type

    def field(self, app: App, write: bool = False) -> DeviceField | None:
        """
        recordの公開フィールドを解決し、属性式の型と定義を記録する。
        :param app: 対象の呼出し式または演算式。
        :param write: 書込み先として検査する指定。
        :return: 利用可能なフィールド定義。未定または不正ならundefined。
        """
        owner = self.owner(app.args[0])
        if owner is None:
            return None
        assert isinstance(app.args[1], RefVar), "属性名には名前参照が必要です"
        member = app.args[1].name
        field = next((field for field in owner.fields if field.name == member), None)
        if field is None:
            if self.checking:
                self.fail(app, "フィールドがありません: " + owner.name + "." + member)
            return None
        if write and not field.writable or not write and not field.readable:
            self.fail(app, "公開されていないフィールド操作です: " + member)
        self.fields[app] = _PythonAnalysisFieldsValue(owner=owner, definition=field)
        return field

    def nativeArguments(self, app: App, args: builtins.list[Term], callable: DeviceCallable) -> bool:
        """
        API呼出しの引数の個数・型を検査する。
        :param app: 対象の呼出し式または演算式。
        :param args: ソース順の引数一覧。
        :param callable: 解決済みのAPI呼出し定義。
        :return: 個数・引数の解析・型の適合検査に問題がなければtrue。
        """
        valid = True
        assigned = set()
        position = 0
        for argument in args:
            if isinstance(argument, KeywordArgument):
                index = next((i for i, parameter in enumerate(callable.parameters) if parameter.name == argument.name), None)
                value = argument.value
            else:
                index = position if position < len(callable.parameters) else None
                position += 1
                value = argument
            actual = self.expression(value)
            if index is None or index in assigned:
                self.fail(argument, "API引数の名前・個数または重複が不正です")
                valid = False
            else:
                assigned.add(index)
                valid = self.compatible(actual, callable.parameters[index].type, argument) and valid
        if len(assigned) != len(callable.parameters):
            self.fail(app, "APIの必須引数が不足しています")
            valid = False
        return valid

    def call(self, app: App) -> PythonType | None:
        """
        APIまたはユーザー関数の呼出しを解決し、呼出し先と式の型を求める。
        :param app: 対象の呼出し式または演算式。
        :return: 戻り値型。未定ならNone、不正な呼出しならerror。
        """
        if self.resolveModuleCall(app):
            return self.types.get(app)
        target = app.args[0] if app.fncName() == "()" else app.fnc
        args = app.args[1:] if app.fncName() == "()" else app.args
        if isinstance(target, RefVar) and target.name in {"range", "len", "int", "float", "str", "bool", "list", "tuple", "sum", "launch"}:
            return self.builtinCall(target.name, app, args)
        binding = self.qualifiedBinding(target)
        if binding is not None and binding.kind == "function":
            self.calls[app] = _PythonCallAlternative4(kind="function", definition=binding.definition)
            return self.userArguments(app, args, binding.definition)
        if binding is not None and binding.kind == "native":
            self.calls[app] = _PythonCallAlternative3(kind="native", definition=binding.definition)
            valid = self.nativeArguments(app, args, binding.definition)
            return binding.definition.returnType if valid else errorType
        if binding is not None and binding.kind == "class":
            owner = binding.definition
            if owner.userClass is not None:
                fn = (owner.userMethods or {}).get("__init__")
                self.calls[app] = _PythonCallAlternative2(kind="userConstructor", owner=owner, definition=fn)
                if fn is not None:
                    self.userArguments(app, args, fn, 1)
                elif args:
                    self.fail(app, "このクラスのコンストラクターに引数はありません")
                return _PythonTypeAlternative2(kind="object", classId=owner.id)
            if owner.constructor is None:
                return self.fail(app, "コンストラクターが公開されていません: " + owner.name)
            self.calls[app] = _PythonCallAlternative1(kind="constructor", owner=owner, definition=owner.constructor)
            self.nativeArguments(app, args, owner.constructor)
            return owner.constructor.resultType
        if isinstance(target, App) and target.fncName() == ".":
            owner = self.owner(target.args[0])
            if owner is None:
                return None
            assert isinstance(target.args[1], RefVar), "属性名には名前参照が必要です"
            member = target.args[1].name
            if owner.container == "list" and member == "append":
                if len(args) != 1:
                    return self.fail(app, "appendには1引数が必要です")
                element = self.merge(owner.elementType, self.expression(args[0]), args[0])
                if element is not None and (owner.elementType is None or not sameType(owner.elementType, element)):
                    owner.elementType = element
                    self.changed = True
                return noneType
            fn = (owner.userMethods or {}).get(member)
            if fn is not None:
                self.calls[app] = _PythonCallAlternative2(kind="userMethod", owner=owner, definition=fn)
                return self.userArguments(app, args, fn, 1)
            method = next((method for method in owner.methods if method.name == member), None)
            if method is not None:
                self.calls[app] = _PythonCallAlternative1(kind="method", owner=owner, definition=method)
                return method.returnType if self.nativeArguments(app, args, method) else errorType
            if self.checking:
                return self.fail(app, "メソッドがありません: " + owner.name + "." + member)
            return None
        for argument in args:
            self.expression(argument.value if isinstance(argument, KeywordArgument) else argument)
        return self.fail(app, "呼出し可能な関数・クラス・メソッドが必要です")

    def annotationType(self, annotation: TypeExpression) -> PythonType:
        """
        スカラー注釈を固定型へ変換する。RPC解析ではstrも許す。配列モードはkernel.tsだけで扱う。
        :param annotation: 宣言に付いた型注釈。
        :return: 通常実行またはRPCの規則で解決したスカラー型。不正な注釈では診断回復用のerror型。
        """
        name = annotation.name
        basic = {"int": intType, "bool": intType, "float": floatType, "str": strType, "None": noneType}
        if name in basic:
            if annotation.typeArguments:
                return self.fail(annotation, "この型に型引数は指定できません")
            return basic[name]
        if name in {"list", "tuple", "List", "Tuple"} and len(annotation.typeArguments) == 1:
            return self.containerType(name.lower(), self.annotationType(annotation.typeArguments[0]))
        if name in {"Union", "Optional"}:
            values = [self.annotationType(item) for item in annotation.typeArguments]
            if name == "Optional":
                values.append(noneType)
            result = None
            for item in values:
                result = self.merge(result, item, annotation)
            return result or self.fail(annotation, "型引数が必要です")
        if name in self.classes and not annotation.typeArguments:
            return _PythonTypeAlternative2(kind="object", classId=self.classes[name].id)
        parts = name.split(".")
        ref = RefVar(parts[0])
        ref.charPos = annotation.charPos
        target = ref
        for part in parts[1:]:
            target = App(RefVar("."), [target, RefVar(part)])
            target.charPos = annotation.charPos
        binding = self.qualifiedBinding(target)
        if binding is not None and binding.kind == "class" and not annotation.typeArguments:
            return _PythonTypeAlternative2(kind="object", classId=binding.definition.id)
        return self.fail(annotation, "未対応または未定義の型注釈です: " + name)

    def numericFunction(self, fn: Fn) -> bool:
        """
        数値専用の解析で本体を検査済みか。VMの推論規則を重ねて適用しない。
        :param fn: 対象の関数宣言または解析情報。
        :return: 条件を満たすかを示す判定結果。
        """
        return fn.name in self.kernelAnalysis.kernels or fn.name in self.kernelAnalysis.helpers

    def kernelLaunch(self, app: App) -> PythonType:
        """
        launchの関数名・n・引数を通常VMの型へ接続する。式は通常の評価順で解析する。
        :param app: 対象の呼出し式または演算式。
        :return: PythonTypeとして得られた結果。
        """
        if len(app.args) < 2 or not isinstance(app.args[0], RefVar):
            return self.fail(app, "launchにはカーネル名と実行要素数が必要です")
        kernel = self.kernelAnalysis.kernels.get(app.args[0].name)
        if kernel is None:
            return self.fail(app, "カーネルがありません: " + app.args[0].name)
        self.requireNumeric(self.expression(app.args[1]), app.args[1], True)
        arguments = app.args[2:]
        if len(arguments) != len(kernel.parameters) - 1:
            return self.fail(app, "カーネル引数の個数が一致しません")
        for argument, parameter in zip(arguments, kernel.parameters[1:]):
            type = self.expression(argument)
            if parameter.type in {"int", "float"}:
                self.compatible(type, intType if parameter.type == "int" else floatType, argument)
            else:
                owner = self.owner(argument)
                if owner is not None and (owner.array is None or owner.array.dtype != "float32" or owner.array.rank != 1):
                    self.fail(argument, "カーネル配列は1次元のfloat32にしてください")
        self.kernelLaunches[app] = PythonKernelLaunch(kernel=kernel, count=app.args[1], arguments=arguments)
        return noneType

    def formatted(self, app: App) -> PythonType:
        """
        f文字列の断片・数値の置換式・書式指定を検証する。整形や文字列生成は行わない。
        :param app: 対象の呼出し式または演算式。
        :return: 全断片が有効ならstr、制約違反があればerror。
        """
        for argument in app.args:
            if isinstance(argument, Str):
                continue
            if isinstance(argument, App) and argument.fncName() == "@format":
                type = self.expression(argument.args[0])
                assert isinstance(argument.args[1], Str), "書式指定には文字列ノードが必要です"
                format = argument.args[1].text
                if re.fullmatch(r"[0-9]*(?:\.[0-9]+)?[bcdeEfFgGnosxX%]?", format) is None:
                    self.fail(argument, "未対応の書式指定です")
                if format and format[-1] in "bcdoxX":
                    self.requireNumeric(type, argument, True)
                elif format and format[-1] in "eEfFgGn%":
                    self.requireNumeric(type, argument)
            else:
                self.expression(argument)
        return strType

    def operation(self, app: App) -> PythonType | None:
        """
        属性・比較・論理・数値演算を解析し、それ以外は呼出しとして解決する。
        :param app: 対象の呼出し式または演算式。
        :return: 演算結果の型。推論途中はundefined、制約違反はerror。
        """
        operator = app.fncName()
        if operator == ".":
            assert isinstance(app.args[1], RefVar), "属性名には名前参照が必要です"
            binding = self.qualifiedBinding(app)
            if binding is not None:
                if binding.kind == "variable":
                    variable = binding.variable
                    return variable.type if variable.type is not None else variable.importedFrom.type if variable.importedFrom is not None else None
                if binding.kind == "constant":
                    return binding.type
                return errorType if binding.kind == "error" else self.fail(app, "モジュール・クラス・関数を値としては扱えません")
            owner = self.owner(app.args[0])
            if owner is not None and owner.array is not None and app.args[1].name in {"size", "ndim", "itemsize"}:
                self.arrayOperations[app] = PythonArrayOperation(kind=app.args[1].name, owner=owner)
                return intType
            if owner is not None and owner.array is not None and app.args[1].name == "shape":
                self.arrayOperations[app] = PythonArrayOperation(kind="shape", owner=owner)
                return self.containerType("tuple", intType)
            field = self.field(app)
            return field.type if field is not None else None
        if operator == indexOpr:
            return self.arrayItem(app)
        if operator in {"[]", ","}:
            element = None
            for item in app.args:
                element = self.merge(element, self.expression(item), item)
            return self.containerType("list" if operator == "[]" else "tuple", element, app)
        if operator == 'f"':
            return self.formatted(app)
        if operator in {"not", "and", "or", "<compare>"}:
            for argument in app.args:
                self.expression(argument)
            return intType
        if operator in {"+", "-", "*", "/", "//", "%", "**", "~", "&", "|", "^", "<<", ">>"}:
            types = [self.expression(argument) for argument in app.args]
            if operator == "+" and len(types) == 2 and all(type is not None and type.kind == "str" for type in types):
                return strType
            integer = operator in {"~", "&", "|", "^", "<<", ">>"}
            valid = all([self.requireNumeric(type, argument, integer) for type, argument in zip(types, app.args)])
            if not valid:
                return errorType
            if any(type is None for type in types):
                return None
            if operator == "/":
                return floatType
            for type in types:
                assert type is not None, "未定の型は直前の判定で処理します"
                if type.kind == "float":
                    return floatType
            return intType
        return self.call(app)

    def expression(self, term: Term, text: bool = True) -> PythonType | None:
        """
        式を解析して型を記録する。クラス・関数・メソッドの値としての利用は拒否する。
        :param term: 解析または整形する式。
        :param text: 処理する元の文字列。
        :return: 式の推論型。未定の場合はNone。
        """
        if isinstance(term, ConstNum):
            type = floatType if isinstance(term.value, float) else intType
        elif isinstance(term, Str):
            type = strType if text else self.fail(term, "ここでは文字列を使用できません")
        elif isinstance(term, RefVar):
            if term.name in self.kernelAnalysis.kernels:
                type = self.fail(term, "カーネル名はlaunchの先頭引数だけに指定できます")
            else:
                binding = self.binding(term)
                if binding.kind == "variable":
                    variable = binding.variable
                    type = variable.type
                    if variable.importedFrom is not None and variable.importedFrom.type is not None:
                        self.update(variable, variable.importedFrom.type, term)
                        type = variable.type
                elif binding.kind == "constant":
                    type = binding.type
                else:
                    type = errorType if binding.kind == "error" else self.fail(term, "モジュール・クラス・関数を値としては扱えません")
        elif isinstance(term, KeywordArgument):
            type = self.expression(term.value)
        elif isinstance(term, App):
            type = self.operation(term)
        else:
            type = self.fail(term, "未対応の式です")
        return self.remember(term, type)

    def assignment(self, app: App) -> None:
        """
        単純代入・複合代入を解析し、変数の型または公開フィールドの型制約へ反映する。
        :param app: 対象の呼出し式または演算式。
        """
        target, right = app.args
        type = self.expression(right)
        if app.fncName() != "=":
            operation = App(RefVar(app.fncName()[:-1]), [target, right])
            operation.charPos = app.charPos
            type = self.operation(operation)
        if target in self.invalidDeclarations:
            return
        if isinstance(target, RefVar):
            binding = self.binding(target)
            if binding.kind != "variable":
                if binding.kind != "error":
                    self.fail(target, "変数へ代入してください")
                return
            variable = binding.variable
            if isinstance(variable.declaration, TypedDeclarationStatement):
                self.compatible(type, self.annotationType(variable.declaration.annotation), right)
            else:
                self.update(variable, type, app)
            self.remember(target, variable.type)
        elif isinstance(target, App) and target.fncName() == indexOpr:
            expected = self.arrayItem(target, True)
            owner = self.owner(target.args[0])
            if owner is not None and owner.array is not None and owner.array.dtype == "object":
                if type is not None and type.kind not in {"none", "error", "object"}:
                    self.fail(right, "object配列には参照とNoneだけを格納できます")
                else:
                    merged = self.merge(owner.array.elementType, type, right)
                    if merged is not None and (owner.array.elementType is None or not sameType(owner.array.elementType, merged)):
                        owner.array.elementType = merged
                        self.changed = True
            elif expected is not None:
                self.compatible(type, expected, right)
        elif isinstance(target, App) and target.fncName() == ".":
            receiver = self.qualifiedBinding(target.args[0])
            if receiver is not None and receiver.kind == "module":
                self.fail(target, "他モジュールの大域変数への属性代入は未対応です")
                return
            owner = self.owner(target.args[0])
            assert isinstance(target.args[1], RefVar), "属性名には名前参照が必要です"
            member = target.args[1].name
            if owner is not None and member in self.userFields.get(owner, {}):
                definition = next((field for field in owner.fields if field.name == member), None)
                if definition is None and type is not None:
                    definition = DeviceField(id=len(owner.fields) + 1, name=member, type=type, readable=True, writable=True)
                    owner.fields.append(definition)
                    self.changed = True
                elif definition is not None:
                    merged = self.merge(definition.type, type, target)
                    if merged is not None and not sameType(merged, definition.type):
                        definition.type = merged
                        self.changed = True
                if definition is not None:
                    self.fields[target] = _PythonAnalysisFieldsValue(owner=owner, definition=definition)
                    self.remember(target, definition.type)
            else:
                definition = self.field(target, True)
                if definition is not None:
                    self.compatible(type, definition.type, right)
        else:
            self.fail(target, "代入先には変数・属性・添字が必要です")

    def fallsThrough(self, block: BlockStatement) -> bool:
        """
        関数末尾に暗黙のNoneを加える必要があるか、文列を保守的に調べる。
        :param block: 対象の文列。
        :return: 末尾へ進む可能性があればtrue。
        """
        for statement in block.statements:
            if isinstance(statement, ReturnStatement):
                return False
            if isinstance(statement, IfStatement) and not self.fallsThrough(statement.ifBlock):
                alternative = BlockStatement([statement.elseIf]) if statement.elseIf is not None else statement.elseBlock
                if alternative is not None and not self.fallsThrough(alternative):
                    return False
        return True

    def statement(self, statement: Statement) -> None:
        """
        代入・呼出し・return・if/whileの型を解析する。関数定義とglobalは収集済みとして扱う。
        :param statement: 解析する文。
        """
        if isinstance(statement, (ClassDefinition, Fn, GlobalStatement)):
            return
        if statement.keyword == "import":
            if statement not in self.validImports:
                self.fail(statement, "解決できなかったimportです")
            return
        if isinstance(statement, TypedDeclarationStatement):
            variable = (self.scope.variables if self.scope is not None and statement.name not in self.scope.globalNames else self.globals).get(statement.name)
            if statement.value is not None and variable is not None:
                self.compatible(self.expression(statement.value), variable.type, statement.value)
        elif isinstance(statement, CallStatement):
            if isinstance(statement.app, App) and statement.app.isAssignmentApp():
                self.assignment(statement.app)
            else:
                self.expression(statement.app)
        elif isinstance(statement, ReturnStatement):
            type = noneType if statement.value is None else self.expression(statement.value)
            if self.scope is not None:
                if self.scope.node.returnAnnotation is not None:
                    self.compatible(type, self.annotationType(self.scope.node.returnAnnotation), statement)
                else:
                    self.update(self.scope, type, statement)
        elif isinstance(statement, IfStatement):
            self.truthExpression(statement.condition)
            self.block(statement.ifBlock)
            if statement.elseIf is not None:
                self.statement(statement.elseIf)
            if statement.elseBlock is not None:
                self.block(statement.elseBlock)
        elif isinstance(statement, WhileStatement):
            self.truthExpression(statement.condition)
            self.block(statement.block)
        elif isinstance(statement, ForStatement):
            owner = self.owner(statement.list)
            if owner is not None:
                element = owner.elementType if owner.container is not None else owner.array.elementType if owner.array is not None and owner.array.dtype == "object" else floatType if owner.array is not None and owner.array.dtype == "float32" else intType if owner.array is not None else None
                if element is None and self.checking:
                    self.fail(statement.list, "反復要素の型を決定できません")
                variable = (self.scope.variables if self.scope is not None and statement.initializer.name not in self.scope.globalNames else self.globals).get(statement.initializer.name)
                if variable is not None:
                    self.update(variable, element, statement)
            self.block(statement.block)
        elif statement.keyword not in {"pass", "break", "continue"}:
            self.fail(statement, "未対応の文です")

    def block(self, block: BlockStatement) -> None:
        """
        ブロック内の文を順に解析する。先行文の意味エラーでも後続文の解析を続ける。
        :param block: 対象の文列。
        """
        for statement in block.statements:
            self.statement(statement)

    def infer(self, limit: int) -> None:
        """
        モジュールと全関数の型が収束するまで反復する。再帰・相互再帰も同じ反復で扱う。
        :param limit: 型推論の反復上限。
        """
        for iteration in range(limit):
            self.changed = False
            self.scope = None
            self.block(self.module.block)
            for fn in self.functions.values():
                if self.numericFunction(fn.node) or self.module.isStub:
                    continue
                self.scope = fn
                self.block(fn.node.block)
                if self.fallsThrough(fn.node.block):
                    if fn.node.returnAnnotation is None:
                        self.update(fn, noneType, fn.node)
                    else:
                        self.compatible(noneType, fn.type, fn.node)
            self.scope = None
            if not self.changed:
                break

    def normalizeArrays(self) -> None:
        """
        object配列の合流結果を全変数・式・メンバーと生成情報へ反映し、別名型を除く。
        """
        for term, type in builtins.list(self.types.items()):
            normalized = self.canonicalType(type)
            assert normalized is not None, "記録済みの式の型は未定になりません"
            self.types[term] = normalized
        for variable in [*self.globals.values(), *(variable for fn in self.functions.values() for variable in fn.variables.values())]:
            variable.type = self.canonicalType(variable.type)
        for fn in self.functions.values():
            fn.type = self.canonicalType(fn.type)
        for field in (field for owner in self.api.classes for field in owner.fields):
            normalized = self.canonicalType(field.type)
            assert normalized is not None, "宣言済みのフィールドの型は未定になりません"
            field.type = normalized

    def resolve(self) -> PythonAnalysis:
        """
        宣言収集・型推論・未定型の診断・スロット配置を行う。
        :return: 解析状態をまとめたPythonAnalysis。
        """
        self.prepare()
        resolvers = self.moduleLoader.resolvers
        limit = max(32, 4 * sum(len(resolver.globals) + len(resolver.functions) + 1 for resolver in resolvers))
        for iteration in range(limit):
            for resolver in resolvers:
                resolver.infer(1)
            if not any(resolver.changed for resolver in resolvers):
                if all(resolver.checking for resolver in resolvers):
                    break
                for resolver in resolvers:
                    resolver.checking = True
        else:
            self.fail(self.module, "型推論が収束しませんでした")
        for resolver in resolvers:
            resolver.finalize()
        diagnostics = sorted((item for resolver in resolvers for item in resolver.diagnostics), key=lambda item: (str(item.sourcePath or ""), item.charPos))
        if diagnostics:
            for resolver in resolvers:
                for variable in [*resolver.globals.values(), *(variable for fn in resolver.functions.values() for variable in fn.variables.values())]:
                    variable.slot = -1
        self.result.diagnostics = diagnostics
        return self.result


def resolvePython(
    module: Module,
    api: DeviceApi,
    options: PythonAnalysisOptions | None = None,
) -> PythonAnalysis:
    """
    検証済みAPIを使い、構文木を変更せず通常プロファイルの名前解決と型推論を行う。
    :param module: 構文解析済みのモジュール。
    :param api: 検証済みのAPI定義。
    :param options: 解析条件。NoneはTypeScript版の省略時の条件を指定する。
    :return: 参照の束縛、推論型、呼出し先、配置と診断。
    """
    if module.profile != "standard":
        raise ValueError("Formal専用の意味解析は未実装です")
    options = options or PythonAnalysisOptions()
    if module.pythonTree is not None:
        from .sourceSemantic import SourceResolver
        return SourceResolver(module, api, options).resolve()
    available = copy.deepcopy(api)
    if options.target in {"browser", "cpu"}:
        available.classes = []
        available.functions = [fn for fn in available.functions if fn.name == "print"]
    return PythonResolver(module, available, options).resolve()


def analyzePython(
    module: Module,
    apiPath: str | Path,
    options: PythonAnalysisOptions | None = None,
) -> PythonAnalysis:
    """
    指定したAPIファイルを読み、通常プロファイルの名前解決と型推論を行う同期入口。
    :param module: 構文解析済みのモジュール。
    :param apiPath: 読み込むdevice-api.jsonのファイルパス。
    :param options: 解析条件。NoneはTypeScript版の省略時の条件を指定する。
    :return: 参照の束縛、推論型、呼出し先、配置と診断。
    """
    return resolvePython(module, loadDeviceApi(apiPath), options)
