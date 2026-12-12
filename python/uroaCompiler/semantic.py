"""通常プロファイルの変数参照・呼出し先・型とスロット配置を解析する。

構文木を変更せず、対応表をPythonAnalysisへ格納する。
Noneは未定型、kind="none"は言語のNone型、kind="error"は診断依存型である。
kind="static"はUnion・型引数・関数値等のフロントエンド内の型構造を表す。
parser.pyで生成した自作構文木を解析し、moduleLoader.pyが.pyと専用.pyiを読む。
対象コードは実行せず、標準ライブラリの型は専用.pyiだけから得る。
一つのimportグラフでAPIとクラスIDを共有し、型が収束した後に診断と配置を確定する。
診断がある結果はコード生成に使えない。Formal専用解析・コード生成・VM接続は対象外。
"""

from __future__ import annotations

import builtins
import copy
import json
import re
from collections.abc import Mapping, Sequence, Set as AbstractSet
from pathlib import Path
from typing import TYPE_CHECKING, Literal, NoReturn, Protocol, TypeAlias, TypeVar
from .syntax import (AbstractSyntaxNode, App, BlockStatement, CallStatement, ClassDefinition,
    ConstNum, Fn, ForStatement, GlobalStatement, IfStatement, KeywordArgument, Module, RefVar,
    ReturnStatement, Statement, Str, Term, TypeExpression, TypedDeclarationStatement, Variable,
    WhileStatement, indexOpr)
from .globalScope import collectScopeGlobals
from .kernel import PythonKernelAnalysis, PythonKernelFunction, PythonKernelLaunch, analyzePythonKernels
from .moduleApi import ModuleCallBinding, ModuleDefinition, bindModuleArguments, readModuleDefinitions
if TYPE_CHECKING:
    from .moduleLoader import ModuleLoader, PythonModule

T = TypeVar("T", bound="_UniqueNamedId")


class _UniqueNamedId(Protocol):
    """IDと名前を持つAPI定義の構造上の型制約。"""
    id: int
    name: str


class _PythonTypeAlternative1:
    """TypeScriptの無名レコード（PythonTypeAlternative1）に対応する型宣言。"""
    kind: Literal["int", "float", "str", "none", "error"]  # kindに対応する値。

    def __init__(self, kind: Literal["int", "float", "str", "none", "error"]) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        """
        self.kind = kind


class _PythonTypeAlternative2:
    """TypeScriptの無名レコード（PythonTypeAlternative2）に対応する型宣言。"""
    kind: Literal["object"]  # kindに対応する値。
    classId: int  # classIdに対応する値。

    def __init__(self, kind: Literal["object"], classId: int) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param classId: classIdに対応する値。
        """
        self.kind = kind
        self.classId = classId


class _DeviceCallableParametersItem:
    """TypeScriptの無名レコード（DeviceCallableParametersItem）に対応する型宣言。"""
    name: str  # 宣言または解決する名前。
    type: PythonType  # 処理する型。

    def __init__(self, name: str, type: PythonType) -> None:
        """各フィールドの初期値を保持する。

        :param name: 宣言または解決する名前。
        :param type: 処理する型。
        """
        self.name = name
        self.type = type


class _DeviceClassArray:
    """TypeScriptの無名レコード（DeviceClassArray）に対応する型宣言。"""
    dtype: Literal["float32", "uint8", "object"]  # 要素表現。
    rank: int  # 固定の次元数。
    elementType: PythonType | None = None  # object配列の単一要素型。推論中は未定、参照型とNoneだけを許す。

    def __init__(self, dtype: Literal["float32", "uint8", "object"], rank: int, elementType: PythonType | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param dtype: 要素表現。
        :param rank: 固定の次元数。
        :param elementType: object配列の単一要素型。推論中は未定、参照型とNoneだけを許す。
        """
        self.dtype = dtype
        self.rank = rank
        self.elementType = elementType


class _PythonBindingAlternative1:
    """TypeScriptの無名レコード（PythonBindingAlternative1）に対応する型宣言。"""
    kind: Literal["variable"]  # kindに対応する値。
    variable: PythonVariable  # variableに対応する値。

    def __init__(self, kind: Literal["variable"], variable: PythonVariable) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param variable: variableに対応する値。
        """
        self.kind = kind
        self.variable = variable


class _PythonBindingAlternative2:
    """TypeScriptの無名レコード（PythonBindingAlternative2）に対応する型宣言。"""
    kind: Literal["class"]  # kindに対応する値。
    definition: DeviceClass  # 呼出し先の定義。

    def __init__(self, kind: Literal["class"], definition: DeviceClass) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param definition: 呼出し先の定義。
        """
        self.kind = kind
        self.definition = definition


class _PythonBindingAlternative3:
    """TypeScriptの無名レコード（PythonBindingAlternative3）に対応する型宣言。"""
    kind: Literal["native"]  # kindに対応する値。
    definition: DeviceCallable  # 呼出し先の定義。

    def __init__(self, kind: Literal["native"], definition: DeviceCallable) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param definition: 呼出し先の定義。
        """
        self.kind = kind
        self.definition = definition


class _PythonBindingAlternative4:
    """TypeScriptの無名レコード（PythonBindingAlternative4）に対応する型宣言。"""
    kind: Literal["function"]  # kindに対応する値。
    definition: PythonFunction  # 呼出し先の定義。

    def __init__(self, kind: Literal["function"], definition: PythonFunction) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param definition: 呼出し先の定義。
        """
        self.kind = kind
        self.definition = definition


class _PythonBindingAlternative5:
    """TypeScriptの無名レコード（PythonBindingAlternative5）に対応する型宣言。"""
    kind: Literal["constant"]  # kindに対応する値。
    name: str  # 宣言または解決する名前。
    type: PythonType  # 処理する型。

    def __init__(self, kind: Literal["constant"], name: str, type: PythonType) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param name: 宣言または解決する名前。
        :param type: 処理する型。
        """
        self.kind = kind
        self.name = name
        self.type = type


class _PythonBindingAlternative6:
    """TypeScriptの無名レコード（PythonBindingAlternative6）に対応する型宣言。"""
    kind: Literal["error"]  # kindに対応する値。

    def __init__(self, kind: Literal["error"]) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        """
        self.kind = kind


class _PythonBindingModule:
    """.py・.pyiから読み取ったモジュールの束縛。"""
    kind: Literal["module"]
    module: PythonModule

    def __init__(self, kind: Literal["module"], module: PythonModule) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindとして保持する値。
        :param module: moduleとして保持する値。
        """
        self.kind = kind
        self.module = module


class _PythonBindingBuiltinModule:
    """device APIが定義する組込みモジュールの束縛。"""
    kind: Literal["builtinModule"]
    definition: ModuleDefinition

    def __init__(self, kind: Literal["builtinModule"], definition: ModuleDefinition) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindとして保持する値。
        :param definition: definitionとして保持する値。
        """
        self.kind = kind
        self.definition = definition


class _PythonCallAlternative1:
    """TypeScriptの無名レコード（PythonCallAlternative1）に対応する型宣言。"""
    kind: Literal["constructor", "method"]  # kindに対応する値。
    owner: DeviceClass  # 対象を所有するクラス。
    definition: DeviceCallable  # 呼出し先の定義。

    def __init__(self, kind: Literal["constructor", "method"], owner: DeviceClass, definition: DeviceCallable) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param owner: 対象を所有するクラス。
        :param definition: 呼出し先の定義。
        """
        self.kind = kind
        self.owner = owner
        self.definition = definition


class _PythonCallAlternative2:
    """TypeScriptの無名レコード（PythonCallAlternative2）に対応する型宣言。"""
    kind: Literal["userConstructor", "userMethod"]  # ユーザーの本体生成またはメソッド呼出し。
    owner: DeviceClass  # 生成・呼出し対象のクラス。
    definition: PythonFunction | None = None  # 初期化関数またはメソッド。暗黙の空コンストラクタでは未指定。

    def __init__(self, kind: Literal["userConstructor", "userMethod"], owner: DeviceClass, definition: PythonFunction | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param kind: ユーザーの本体生成またはメソッド呼出し。
        :param owner: 生成・呼出し対象のクラス。
        :param definition: 初期化関数またはメソッド。暗黙の空コンストラクタでは未指定。
        """
        self.kind = kind
        self.owner = owner
        self.definition = definition


class _PythonCallAlternative3:
    """TypeScriptの無名レコード（PythonCallAlternative3）に対応する型宣言。"""
    kind: Literal["native"]  # kindに対応する値。
    definition: DeviceCallable  # 呼出し先の定義。

    def __init__(self, kind: Literal["native"], definition: DeviceCallable) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param definition: 呼出し先の定義。
        """
        self.kind = kind
        self.definition = definition


class _PythonCallAlternative4:
    """TypeScriptの無名レコード（PythonCallAlternative4）に対応する型宣言。"""
    kind: Literal["function"]  # kindに対応する値。
    definition: PythonFunction  # 呼出し先の定義。

    def __init__(self, kind: Literal["function"], definition: PythonFunction) -> None:
        """各フィールドの初期値を保持する。

        :param kind: kindに対応する値。
        :param definition: 呼出し先の定義。
        """
        self.kind = kind
        self.definition = definition


class _PythonAnalysisRemote:
    """TypeScriptの無名レコード（PythonAnalysisRemote）に対応する型宣言。"""
    imports: Mapping[Statement, Sequence[PythonVariable]]  # importsに対応する値。

    def __init__(self, imports: Mapping[Statement, Sequence[PythonVariable]]) -> None:
        """各フィールドの初期値を保持する。

        :param imports: importsに対応する値。
        """
        self.imports = imports


class _PythonAnalysisFieldsValue:
    """TypeScriptの無名レコード（PythonAnalysisFieldsValue）に対応する型宣言。"""
    owner: DeviceClass  # 対象を所有するクラス。
    definition: DeviceField  # 呼出し先の定義。

    def __init__(self, owner: DeviceClass, definition: DeviceField) -> None:
        """各フィールドの初期値を保持する。

        :param owner: 対象を所有するクラス。
        :param definition: 呼出し先の定義。
        """
        self.owner = owner
        self.definition = definition


class _PythonAnalysisOptionsRemote:
    """TypeScriptの無名レコード（PythonAnalysisOptionsRemote）に対応する型宣言。"""
    objects: Mapping[str, DeviceClass]  # objectsに対応する値。

    def __init__(self, objects: Mapping[str, DeviceClass]) -> None:
        """各フィールドの初期値を保持する。

        :param objects: objectsに対応する値。
        """
        self.objects = objects


# 意味解析で扱う数値・文字列・None・ユーザー／APIオブジェクトの型。
class PythonStaticType:
    """複合型・型変数・関数値を、名前と型引数の組で保持する。"""

    def __init__(self, name: str, typeArguments: builtins.list[PythonType] | None = None,
                 function: PythonFunction | None = None) -> None:
        """型の構造と、関数値の場合の宣言を保持する。

        :param name: Union・dict・Callable等の型名。
        :param typeArguments: 順序を保持する型引数。
        :param function: 関数値が参照する宣言。型注釈ではNone。
        """
        self.kind = "static"
        self.name = name
        self.typeArguments = [] if typeArguments is None else typeArguments
        self.function = function
        self.bound = False


PythonType: TypeAlias = _PythonTypeAlternative1 | _PythonTypeAlternative2 | PythonStaticType


class DeviceCallable:
    """APIの呼出し定義。コンストラクターの式の型にはreturnTypeではなくresultTypeを使う。"""
    id: int  # 所属クラス等で使うID。コンストラクターだけは0。
    nativeId: int  # CALL_NATIVE用に全コンストラクター・メソッド・関数を通じて一意なID。
    name: str  # 表示・保存・名前解決に使用する名前。
    parameters: builtins.list[_DeviceCallableParametersItem]  # 宣言順の仮引数と、それぞれの型情報。
    returnType: PythonType  # API呼出しまたはユーザー関数の戻り値型。
    resultType: PythonType | None = None  # コンストラクター式が生成するAPIオブジェクトの型。

    def __init__(self, id: int, nativeId: int, name: str, parameters: builtins.list[_DeviceCallableParametersItem], returnType: PythonType, resultType: PythonType | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param id: 所属クラス等で使うID。コンストラクターだけは0。
        :param nativeId: CALL_NATIVE用に全コンストラクター・メソッド・関数を通じて一意なID。
        :param name: 表示・保存・名前解決に使用する名前。
        :param parameters: 宣言順の仮引数と、それぞれの型情報。
        :param returnType: API呼出しまたはユーザー関数の戻り値型。
        :param resultType: コンストラクター式が生成するAPIオブジェクトの型。
        """
        self.id = id
        self.nativeId = nativeId
        self.name = name
        self.parameters = parameters
        self.returnType = returnType
        self.resultType = resultType


class DeviceField:
    """recordのフィールド定義。参照・代入の可否はそれぞれの公開権限で判断する。"""
    id: int  # 所属する定義一覧で名前解決に使う数値識別子。
    name: str  # 表示・保存・名前解決に使用する名前。
    type: PythonType  # 対象の種別またはデータ型。
    readable: bool  # このフィールドの参照が公開されているか。
    writable: bool  # このフィールドへの代入が公開されているか。

    def __init__(self, id: int, name: str, type: PythonType, readable: bool, writable: bool) -> None:
        """各フィールドの初期値を保持する。

        :param id: 所属する定義一覧で名前解決に使う数値識別子。
        :param name: 表示・保存・名前解決に使用する名前。
        :param type: 対象の種別またはデータ型。
        :param readable: このフィールドの参照が公開されているか。
        :param writable: このフィールドへの代入が公開されているか。
        """
        self.id = id
        self.name = name
        self.type = type
        self.readable = readable
        self.writable = writable
        self.literalValues: set[str] | None = None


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

    def __init__(self, id: int, name: str, kind: Literal["record", "device"], methods: builtins.list[DeviceCallable], fields: builtins.list[DeviceField], future: PythonType | None = None, array: _DeviceClassArray | None = None, userClass: ClassDefinition | None = None, userMethods: dict[str, PythonFunction] | None = None, constructor: DeviceCallable | None = None, container: str | None = None, elementType: PythonType | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param id: 所属する定義一覧で名前解決に使う数値識別子。
        :param name: 表示・保存・名前解決に使用する名前。
        :param kind: GC本体への参照で扱うrecordと、不透明ハンドルで扱うdeviceの区別。
        :param methods: APIクラスが公開するメソッドの定義一覧。
        :param fields: クラスのフィールドを宣言順に保持する定義一覧。
        :param future: コンパイル専用のFuture本体。done/errorはint、valueはこの戻り値型。実行接続は後続段階。
        :param array: ndarrayの静的型。長さは型に含めず、各呼出しで実行時に決める。
        :param userClass: ユーザークラスの元宣言。API定義では設定しない。
        :param userMethods: ユーザーメソッドの名前と推論状態。APIのnativeメソッドとは分離する。
        :param constructor: 明示的に宣言されたコンストラクター。未宣言ならNone。
        :param container: list・tuple・rangeの静的な列型。通常クラスはNone。
        :param elementType: 静的な列型の単一要素型。
        """
        self.future = future
        self.array = array
        self.userClass = userClass
        self.userMethods = userMethods
        self.id = id
        self.name = name
        self.kind = kind
        self.constructor = constructor
        self.methods = methods
        self.fields = fields
        self.container = container
        self.elementType = elementType
        self.bases: builtins.list[DeviceClass] = []
        self.fieldDeclarations: dict[str, AbstractSyntaxNode] = {}
        self.enum = False
        self.scalarBase: PythonType | None = None


class DeviceApi:
    """検証済みの機器API定義。JSON形式はdiagram/python/generate-device-api.pyのInterfaceParserの各docstringを参照。"""
    modules: builtins.list[ModuleDefinition]  # device/recordとは別に定義する、検証済みの組込みモジュール一覧。
    schemaVersion: int  # 機器API定義のデータ形式の版番号。
    callingConventionVersion: int  # recordの配置と呼出し時の値受渡し規約の版番号。
    stringPolicyVersion: int  # 表示引数等の文字列使用制約の版番号。
    abiHash: str  # 正規化したAPI定義のSHA-256指紋を保持する小文字16進文字列。
    classes: builtins.list[DeviceClass]  # 名前とIDを解決するためのAPIクラス定義。
    functions: builtins.list[DeviceCallable]  # ユーザー関数またはAPI関数の名前と定義を管理する一覧。

    def __init__(self, modules: builtins.list[ModuleDefinition], schemaVersion: int, callingConventionVersion: int, stringPolicyVersion: int, abiHash: str, classes: builtins.list[DeviceClass], functions: builtins.list[DeviceCallable]) -> None:
        """各フィールドの初期値を保持する。

        :param modules: device/recordとは別に定義する、検証済みの組込みモジュール一覧。
        :param schemaVersion: 機器API定義のデータ形式の版番号。
        :param callingConventionVersion: recordの配置と呼出し時の値受渡し規約の版番号。
        :param stringPolicyVersion: 表示引数等の文字列使用制約の版番号。
        :param abiHash: 正規化したAPI定義のSHA-256指紋を保持する小文字16進文字列。
        :param classes: 名前とIDを解決するためのAPIクラス定義。
        :param functions: ユーザー関数またはAPI関数の名前と定義を管理する一覧。
        """
        self.modules = modules
        self.schemaVersion = schemaVersion
        self.callingConventionVersion = callingConventionVersion
        self.stringPolicyVersion = stringPolicyVersion
        self.abiHash = abiHash
        self.classes = classes
        self.functions = functions


class PythonVariable:
    """Noneは推論未定、errorは既知の問題に依存する値。slotは診断0件の場合だけ確定する。"""
    name: str  # 表示・保存・名前解決に使用する名前。
    scope: Literal["global", "local"]  # 変数の格納先を大域領域と関数の局所領域で区別する指定。
    slot: int  # 大域領域またはBPを基準とする固定スロットの先頭位置。
    declaration: AbstractSyntaxNode  # 変数の最初の宣言または代入先の元ノード。
    type: PythonType | None = None  # この変数の単一の推論型。Noneは推論途中、errorは既知の問題への依存を示す。
    importedFrom: PythonVariable | None = None  # from-importした値の型の供給元。代入の束縛自体は共有しない。

    def __init__(self, name: str, scope: Literal["global", "local"], slot: int, declaration: AbstractSyntaxNode, type: PythonType | None = None, importedFrom: PythonVariable | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param name: 表示・保存・名前解決に使用する名前。
        :param scope: 変数の格納先を大域領域と関数の局所領域で区別する指定。
        :param slot: 大域領域またはBPを基準とする固定スロットの先頭位置。
        :param declaration: 変数の最初の宣言または代入先の元ノード。
        :param type: この変数の単一の推論型。Noneは推論途中、errorは既知の問題への依存を示す。
        :param importedFrom: from-importした値の型の供給元。代入の束縛自体は共有しない。
        """
        self.name = name
        self.scope = scope
        self.slot = slot
        self.declaration = declaration
        self.type = type
        self.importedFrom = importedFrom
        self.resolver: PythonResolver | None = None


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

    def __init__(self, name: str, node: Fn, parameters: builtins.list[PythonVariable], variables: dict[str, PythonVariable], globalNames: AbstractSet[str], owner: DeviceClass | None = None, type: PythonType | None = None, resolver: PythonResolver | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param name: コンパイル時の一意名。メソッドではClass.methodとする。
        :param node: 元ソースの位置と構造を保持する宣言ノード。
        :param parameters: 宣言順の仮引数と、それぞれの型情報。
        :param variables: 仮引数を含む変数の宣言・型・配置。
        :param globalNames: 関数全体に適用するglobal宣言。これらの変数はglobalsにだけ格納する。
        :param owner: メソッドの所属クラス。通常関数では未指定。
        :param type: この関数の戻り値の推論型。全呼出しで共有し、未定ならNone。
        :param resolver: 既定引数を宣言元のモジュールで解決する所有者。
        """
        self.name = name
        self.owner = owner
        self.node = node
        self.parameters = parameters
        self.variables = variables
        self.globalNames = globalNames
        self.type = type
        self.resolver = resolver
        self.parent: PythonFunction | None = None
        self.nestedFunctions: dict[str, PythonFunction] = {}


# 名前参照の解決先。未定義の名前は診断を記録したうえでerrorへ束縛する。
PythonBinding: TypeAlias = (
    _PythonBindingAlternative1 | _PythonBindingAlternative2 | _PythonBindingAlternative3
    | _PythonBindingAlternative4 | _PythonBindingAlternative5 | _PythonBindingAlternative6
    | _PythonBindingModule | _PythonBindingBuiltinModule
)


# 呼出し式の解決先。API呼出しのIDと型、またはユーザー関数の推論状態を生成器へ渡す。
PythonCall: TypeAlias = (
    _PythonCallAlternative1 | _PythonCallAlternative2 | _PythonCallAlternative3 | _PythonCallAlternative4
)


class PythonDiagnostic:
    """ソース中の意味エラー。charPosは元ソースのUTF-16位置で、nodeは問題に対応する構文木。"""
    charPos: int  # 元のPythonソース内のUTF-16位置。自動生成命令では-1を使う。
    message: str  # 診断として表示する問題の説明。
    node: AbstractSyntaxNode  # 元ソースの位置と構造を保持する宣言ノード。
    sourcePath: Path | None = None  # import先を含めた診断元ファイル。

    def __init__(self, charPos: int, message: str, node: AbstractSyntaxNode, sourcePath: Path | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param charPos: 元のPythonソース内のUTF-16位置。自動生成命令では-1を使う。
        :param message: 診断として表示する問題の説明。
        :param node: 元ソースの位置と構造を保持する宣言ノード。
        :param sourcePath: import先を含めた診断元ファイル。
        """
        self.charPos = charPos
        self.message = message
        self.node = node
        self.sourcePath = sourcePath


class PythonAnalysis:
    """構文木を変更せず、束縛・型・呼出し・属性の対応を別表へ格納する解析結果。

    diagnosticsが空の場合だけ、全変数・戻り値の型とスロット配置が確定する。
    診断がある場合は部分的な解析結果を返すが、変数のslotはすべて-1とする。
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

    def __init__(self, target: Literal["esp32", "browser", "cpu"], kernelAnalysis: PythonKernelAnalysis, kernelLaunches: Mapping[App, PythonKernelLaunch], numpyCalls: Mapping[App, PythonNumpyCall], arrayOperations: Mapping[App, PythonArrayOperation], moduleCalls: Mapping[App, ModuleCallBinding], diagnostics: Sequence[PythonDiagnostic], module: Module, api: DeviceApi, globals: Mapping[str, PythonVariable], functions: Mapping[str, PythonFunction], references: Mapping[RefVar, PythonBinding], types: Mapping[Term, PythonType], calls: Mapping[App, PythonCall], fields: Mapping[App, _PythonAnalysisFieldsValue], remote: _PythonAnalysisRemote | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param target: APIの利用可能範囲を決めた実行先。解析器の実装は共通、解析状態は個別に所有する。
        :param kernelAnalysis: カーネルの宣言・独立した数値型・ヘルパー。通常VMの配置とは分離する。
        :param kernelLaunches: 静的に解決したlaunch。関数名を実行時の値として扱わない。
        :param numpyCalls: NumPy呼出しの評価順・型と、省略しなかったoptionId/値の対応。
        :param arrayOperations: 添字・配列属性・lenの静的な操作種別。
        :param moduleCalls: NumPy呼出しの名前・引数番号の対応。省略した引数の値は補わない。
        :param diagnostics: 同じノード・メッセージの重複を除き、ソース位置順で返す。1件以上ならコード生成禁止。
        :param module: この処理が対象とする構文解析済みのモジュール。
        :param api: 検証済みの機器API定義。型参照・nativeId・ABI指紋を共有する。
        :param globals: 全関数で共有する大域変数。
        :param functions: 登録されたユーザー関数と、その変数・戻り値の型。
        :param references: 実際に解析した名前参照から束縛への対応。
        :param types: 式から推論済みの型への対応。未定の式は登録しない。
        :param calls: 呼出し式からユーザー関数またはAPI定義への対応。
        :param fields: 属性式から所有クラスと公開フィールド定義への対応。
        :param remote: RPC専用解析だけが持つimportと代理変数。通常の実行・転送入口では生成を拒否する。
        """
        self.target = target
        self.remote = remote
        self.kernelAnalysis = kernelAnalysis
        self.kernelLaunches = kernelLaunches
        self.numpyCalls = numpyCalls
        self.arrayOperations = arrayOperations
        self.moduleCalls = moduleCalls
        self.diagnostics = diagnostics
        self.module = module
        self.api = api
        self.globals = globals
        self.functions = functions
        self.references = references
        self.types = types
        self.calls = calls
        self.fields = fields


class PythonAnalysisOptions:
    """remote.tsが独立した2ソースの解析へ渡す、実行先と生成済み代理クラスの公開名。"""
    target: Literal["esp32", "browser", "cpu"] | None = None  # 省略時は従来どおりESP32の機器APIを使う。
    externalKernels: Sequence[PythonKernelFunction] | None = None  # CPU用生成器から渡す、Python本体を持たない数値カーネルの署名。
    remote: _PythonAnalysisOptionsRemote | None = None  # RPC専用解析の許可。ブラウザ側は空の表、ESP32側は公開定義だけを渡す。
    modulePath: Path | None = None  # 解析対象のファイル。相対importの解決に使う。
    searchPaths: Sequence[Path] = ()  # 利用者の.pyモジュールを探すルート。
    stubPaths: Sequence[Path] = ()  # 自作Python専用の.pyiを追加で探すルート。
    moduleLoader: ModuleLoader | None = None  # 同じimportグラフで共有する読込み所有者。

    def __init__(self, target: Literal["esp32", "browser", "cpu"] | None = None, externalKernels: Sequence[PythonKernelFunction] | None = None, remote: _PythonAnalysisOptionsRemote | None = None, modulePath: Path | None = None, searchPaths: Sequence[Path] = (), stubPaths: Sequence[Path] = (), moduleLoader: ModuleLoader | None = None) -> None:
        """各フィールドの初期値を保持する。

        :param target: 省略時は従来どおりESP32の機器APIを使う。
        :param externalKernels: CPU用生成器から渡す、Python本体を持たない数値カーネルの署名。
        :param remote: RPC専用解析の許可。ブラウザ側は空の表、ESP32側は公開定義だけを渡す。
        :param modulePath: 解析対象のファイル。相対importの解決に使う。
        :param searchPaths: 利用者の.pyモジュールを探すルート。
        :param stubPaths: 自作Python専用の.pyiを追加で探すルート。
        :param moduleLoader: 同じimportグラフで共有する読込み所有者。
        """
        self.target = target
        self.externalKernels = externalKernels
        self.remote = remote
        self.modulePath = modulePath
        self.searchPaths = searchPaths
        self.stubPaths = stubPaths
        self.moduleLoader = moduleLoader


class PythonNumpyCall:
    """NumPy生成の静的情報。既定引数の値は命令列へ追加せず、C++が設定する。"""
    binding: ModuleCallBinding  # 共有宣言から得た関数と引数番号。
    owner: DeviceClass  # 戻り値のdtype・rankを持つ内部クラス。
    shape: builtins.list[Term]  # shape式を各軸へ分けた未評価式。
    dtypeCode: int  # dtype指定がある場合だけ使うVMコード。None=0、float32=1、uint8=2、object=3。

    def __init__(self, binding: ModuleCallBinding, owner: DeviceClass, shape: builtins.list[Term], dtypeCode: int) -> None:
        """各フィールドの初期値を保持する。

        :param binding: 共有宣言から得た関数と引数番号。
        :param owner: 戻り値のdtype・rankを持つ内部クラス。
        :param shape: shape式を各軸へ分けた未評価式。
        :param dtypeCode: dtype指定がある場合だけ使うVMコード。None=0、float32=1、uint8=2、object=3。
        """
        self.binding = binding
        self.owner = owner
        self.shape = shape
        self.dtypeCode = dtypeCode


class PythonArrayOperation:
    """実行時には本体を検証し、静的rankと操作を照合する。shapeは軸の整数を返す操作だけ。"""
    kind: Literal["item", "shape", "length", "size", "ndim", "itemsize"]  # 属性名または添字・長さ。
    owner: DeviceClass  # 対象のndarray型。

    def __init__(self, kind: Literal["item", "shape", "length", "size", "ndim", "itemsize"], owner: DeviceClass) -> None:
        """各フィールドの初期値を保持する。

        :param kind: 属性名または添字・長さ。
        :param owner: 対象のndarray型。
        """
        self.kind = kind
        self.owner = owner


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
    if left is right:
        return True
    if isinstance(left, PythonStaticType) or isinstance(right, PythonStaticType):
        return (isinstance(left, PythonStaticType) and isinstance(right, PythonStaticType)
                and left.name == right.name and left.function is right.function and left.bound == right.bound
                and len(left.typeArguments) == len(right.typeArguments)
                and all(sameType(a, b) for a, b in zip(left.typeArguments, right.typeArguments)))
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
    moduleLoader: ModuleLoader  # import全体のクラスIDとモジュールを管理する所有者。
    importBindings: dict[PythonFunction | None, dict[str, PythonBinding]]  # スコープごとのimport名と宣言。
    exports: dict[str, PythonBinding]  # モジュールから公開する宣言。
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
    arrayParents: dict[int, int]  # 列・配列型の統合先。ModuleLoaderを通してimport全体で共有する。
    nativeFunctions: dict[str, DeviceCallable]  # importなしで解決するAPI関数名と定義の索引。
    scope: PythonFunction | None  # 現在解析中の関数。Noneはモジュール直下。
    changed: bool  # 現在の反復で型が更新されたか。
    checking: bool  # 型の初回収束後にAPIの引数・代入型の適合検査を有効にする。
    module: Module  # この処理が対象とする構文解析済みのモジュール。
    api: DeviceApi  # 検証済みAPI。解析中に追加するクラスとフィールドは各解析が所有する。
    options: PythonAnalysisOptions  # 実行先とRPCの公開定義。構文木や他VMの変数表を含めない。

    def createFunction(self, node: Fn, owner: DeviceClass | None = None, parent: PythonFunction | None = None) -> PythonFunction:
        """関数の束縛と仮引数の共有推論状態を登録する。

        :param node: 元の関数宣言。
        :param owner: メソッドの所属クラス。通常関数ではNone。
        :param parent: 外側の関数。モジュール直下ではNone。
        :return: 宣言順の仮引数と局所表を持つ関数情報。
        """
        name = parent.name + "." + node.name if parent is not None else owner.name + "." + node.name if owner is not None else node.name
        globals = collectScopeGlobals(node.block, node.args, self.fail)
        fn = PythonFunction(name=name, owner=owner, node=node, parameters=[], variables={}, globalNames=globals,
                            resolver=self)
        for index, declaration in enumerate(node.args):
            type = _PythonTypeAlternative2(kind="object", classId=owner.id) if owner is not None and index == 0 else None
            variable = PythonVariable(name=declaration.name, scope="local", slot=-1, declaration=declaration, type=type)
            fn.parameters.append(variable)
            fn.variables[declaration.name] = variable
        fn.parent = parent
        if parent is not None:
            parent.nestedFunctions[node.name] = fn
        self.functions[name] = fn
        self.importBindings[fn] = {}
        if owner is None and parent is None:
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
        key = (name, node if node is not None else self.typeName(element) if element is not None else None)
        owner = self.moduleLoader.containerClasses.get(key)
        if owner is None:
            owner = DeviceClass(id=self.moduleLoader.nextClassId(), name=name + "[" + (self.typeName(element) if element else "?") + "]",
                                kind="record", constructor=None, methods=[], fields=[], container=name, elementType=element)
            self.moduleLoader.containerClasses[key] = owner
            self.moduleLoader.registerClass(owner)
        else:
            owner = self.canonicalOwner(owner)
            self.moduleLoader.containerClasses[key] = owner
        if element is not None:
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
        if name == "getattr":
            if len(args) not in {2, 3}:
                return self.fail(app, "getattrには2～3引数が必要です")
            type = self.expression(args[0])
            if not isinstance(args[1], Str):
                self.expression(args[1])
                return PythonStaticType("object")
            choices = type.typeArguments if isinstance(type, PythonStaticType) and type.name == "Union" else [type] if type is not None else []
            result = None
            for choice in choices:
                owner = self.valueOwner(choice)
                field = self.fieldDefinition(owner, args[1].text) if owner is not None else None
                if field is not None:
                    result = self.merge(result, field.type, app)
                elif len(args) == 3:
                    result = self.merge(result, self.expression(args[2]), app)
                elif self.checking:
                    return self.fail(app, "getattrで指定された属性がありません: " + args[1].text)
            return result
        if name == "super":
            if self.scope is not None and self.scope.owner is not None and self.scope.owner.bases:
                return _PythonTypeAlternative2(kind="object", classId=self.scope.owner.bases[0].id)
            return PythonStaticType("object")
        if name == "type":
            if len(args) != 1:
                return self.fail(app, "typeには1引数が必要です")
            value = self.expression(args[0])
            return PythonStaticType("type", [value]) if value is not None else None
        if name in {"dict", "set", "frozenset"}:
            if not args:
                cached = self.types.get(app)
                if isinstance(cached, PythonStaticType) and cached.name == name:
                    return cached
            positional = [item for item in args if not isinstance(item, KeywordArgument)]
            if len(positional) > 1:
                return self.fail(app, name + "の反復対象には0～1引数を指定してください")
            type = self.expression(positional[0]) if positional else None
            if name == "dict":
                if isinstance(type, PythonStaticType) and type.name == "dict":
                    return type
                element = self.elementType(type)
                values = element.typeArguments if isinstance(element, PythonStaticType) and element.name == "tuple" else []
                result = PythonStaticType("dict", values[:2])
                for item in args:
                    if isinstance(item, KeywordArgument):
                        value = self.expression(item.value)
                        if value is not None:
                            result = PythonStaticType("dict", [strType, value])
                return result
            element = self.elementType(type)
            return PythonStaticType(name, [element] if element is not None else [])
        if any(isinstance(arg, KeywordArgument) for arg in args):
            return self.fail(app, "この組込み関数のキーワード引数は未対応です")
        if name == "range":
            if not 1 <= len(args) <= 3:
                return self.fail(app, "rangeには1～3引数が必要です")
            for argument in args:
                self.requireNumeric(self.expression(argument), argument, True)
            return self.containerType("range", intType, app)
        if name in {"int", "float", "str", "bool"}:
            if len(args) > (2 if name == "int" else 1):
                return self.fail(app, "型変換の引数が多すぎます")
            for argument in args:
                self.expression(argument)
            return {"int": intType, "float": floatType, "str": strType, "bool": intType}[name]
        if name in {"list", "tuple"}:
            if len(args) > 1:
                return self.fail(app, "列の生成には0～1引数を指定してください")
            element = self.elementType(self.expression(args[0])) if args else None
            return self.containerType(name, element, app)
        if len(args) != 1:
            return self.fail(app, name + "には1引数が必要です")
        actual = self.expression(args[0])
        if actual is None:
            return None
        if isinstance(actual, PythonStaticType) and actual.name == "Union":
            return self.unionOperation(app, args[0], actual)
        if name in {"iter", "reversed"}:
            element = self.elementType(actual)
            return PythonStaticType("Iterator", [element]) if element is not None else None
        if name == "sum":
            element = self.elementType(actual)
            if element is None:
                return None
            return element if self.requireNumeric(element, app) else errorType
        if name == "len" and (actual.kind == "str" or isinstance(actual, PythonStaticType) and actual.name in {"dict", "tuple", "set", "frozenset", "bytes"}):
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

    def unionType(self, values: Sequence[PythonType]) -> PythonType:
        """入れ子と重複を除いてUnion型を作る。

        :param values: 合流する型の一覧。
        :return: 単一型またはUnion型。
        """
        result = []
        for value in values:
            items = value.typeArguments if isinstance(value, PythonStaticType) and value.name == "Union" else [value]
            for item in items:
                if not any(sameType(item, existing) for existing in result):
                    result.append(item)
        return result[0] if len(result) == 1 else PythonStaticType("Union", result)

    def aliasType(self, name: str) -> PythonType:
        """型別名またはTypeVarの宣言を解決する。

        :param name: このモジュールで宣言された別名。
        :return: 宣言の型。循環する別名は明示的な前方参照として保持する。
        """
        if name in self.resolvingAliases:
            return PythonStaticType("Forward:" + name)
        self.resolvingAliases.add(name)
        try:
            value = self.typeAliases[name]
            if isinstance(value, App) and value.fncName() == "TypeVar":
                bound = next((item.value for item in value.args if isinstance(item, KeywordArgument) and item.name == "bound"), None)
                return PythonStaticType("TypeVar:" + name, [self.annotationValue(bound)] if bound is not None else [])
            return self.annotationValue(value)
        finally:
            self.resolvingAliases.remove(name)

    def annotationValue(self, term: Term) -> PythonType:
        """TypeAliasの右辺を値として実行せず、型の式として読む。

        :param term: 型名・添字・Union・前方参照の式。
        :return: 型の式が表す型。
        """
        if isinstance(term, Str):
            from .parser import Parser
            from .lex import lexicalAnalysis
            annotation = self.annotationExpressions.get(term)
            if annotation is None:
                annotation = Parser(lexicalAnalysis(term.text)).readAnnotation()
                self.annotationExpressions[term] = annotation
            return self.annotationType(annotation)
        if isinstance(term, RefVar):
            return self.annotationType(self.namedAnnotation(term, term.name))
        if isinstance(term, App):
            if term.fncName() == "|":
                return self.unionType([self.annotationValue(item) for item in term.args])
            if term.fncName() == "." and isinstance(term.args[1], RefVar):
                parts = []
                node = term
                while isinstance(node, App) and node.fncName() == ".":
                    assert isinstance(node.args[1], RefVar), "属性名は名前参照で保持します"
                    parts.insert(0, node.args[1].name)
                    node = node.args[0]
                if isinstance(node, RefVar):
                    return self.annotationType(self.namedAnnotation(term, ".".join([node.name, *parts])))
            if term.fncName() == indexOpr:
                base = term.args[0]
                name = base.name if isinstance(base, RefVar) else base.toString()
                if name.split(".")[-1] == "Literal":
                    return self.unionType([strType if isinstance(item, Str) else intType for item in term.args[1:]])
                values = [self.annotationValue(item) for item in term.args[1:]]
                if name.split(".")[-1] in {"list", "List", "Sequence", "Iterable", "Iterator"}:
                    return self.containerType(name.split(".")[-1].replace("List", "list"), values[0] if values else None)
                return PythonStaticType(name.split(".")[-1], values)
            if term.fncName() in {"[]", ","}:
                return PythonStaticType("parameters", [self.annotationValue(item) for item in term.args])
        return self.fail(term, "型別名には型の式が必要です")

    def registerClassTypes(self) -> None:
        """import後に基底クラスとフィールド注釈を解決する。"""
        for owner in self.userFields:
            assert owner.userClass is not None, "ユーザークラスには構文木が必要です"
            for base in owner.userClass.baseClasses:
                type = self.annotationType(base)
                if type.kind == "object":
                    parent = self.moduleLoader.classById[type.classId]
                    if parent is not owner and parent not in owner.bases:
                        owner.bases.append(parent)
                    owner.enum = owner.enum or parent.enum or parent.name in {"Enum", "IntEnum"}
                    owner.scalarBase = owner.scalarBase or parent.scalarBase
                elif type.kind in {"int", "float", "str"}:
                    owner.scalarBase = type
            for name, declaration in owner.fieldDeclarations.items():
                if isinstance(declaration, TypedDeclarationStatement):
                    type = self.annotationType(declaration.annotation)
                else:
                    assert isinstance(declaration, CallStatement), "フィールドの初期値は代入文で保持します"
                    assert isinstance(declaration.app, App), "フィールドの初期値には代入式が必要です"
                    type = self.expression(declaration.app.args[1])
                if type is not None and not any(item.name == name for item in owner.fields):
                    if owner.enum and isinstance(declaration, CallStatement):
                        type = _PythonTypeAlternative2(kind="object", classId=owner.id)
                    field = DeviceField(id=len(owner.fields) + 1, name=name, type=type, readable=True, writable=True)
                    if isinstance(declaration, TypedDeclarationStatement) and declaration.annotation.name.split(".")[-1] == "Literal":
                        field.literalValues = {item.name.strip("'\"") for item in declaration.annotation.typeArguments}
                    owner.fields.append(field)

    def methodDefinition(self, owner: DeviceClass, name: str, seen: set[DeviceClass] | None = None) -> PythonFunction | None:
        """クラスと基底クラスからメソッドを検索する。

        :param owner: 検索を始めるクラス。
        :param name: メソッド名。
        :param seen: 継承の循環を検出する訪問済みクラス。
        :return: 見つかった宣言。見つからなければNone。
        """
        visited = set() if seen is None else seen
        if owner in visited:
            return None
        visited.add(owner)
        function = (owner.userMethods or {}).get(name)
        if function is not None:
            return function
        for base in owner.bases:
            function = self.methodDefinition(base, name, visited)
            if function is not None:
                return function
        return None

    def elementType(self, type: PythonType | None) -> PythonType | None:
        """反復対象の要素型を取り出す。

        :param type: 文字列・列・辞書・集合等の型。
        :return: 要素型。推論中または反復不能ならNone。
        """
        if type is None:
            return None
        if type.kind in {"str", "error"}:
            return type
        if isinstance(type, PythonStaticType):
            if type.name == "Union":
                values = [self.elementType(item) for item in type.typeArguments]
                return self.unionType([item for item in values if item is not None]) if any(item is not None for item in values) else None
            if type.name == "tuple":
                return self.unionType(type.typeArguments)
            if type.typeArguments and type.name in {"dict", "set", "frozenset", "Iterator", "Iterable"}:
                return type.typeArguments[0]
        if type.kind == "object":
            owner = self.canonicalOwner(self.moduleLoader.classById[type.classId])
            if owner.container is not None:
                return owner.elementType
            if owner.array is not None:
                return owner.array.elementType if owner.array.dtype == "object" else floatType if owner.array.dtype == "float32" else intType
        return None

    def accepts(self, actual: PythonType, expected: PythonType) -> bool:
        """候補型との適合性を診断を増やさず調べる。

        :param actual: 実際の型。
        :param expected: 許可する型。
        :return: 同一型・数値変換・上位型として適合するならTrue。
        """
        if sameType(actual, expected) or actual.kind == "error" or expected.kind == "error":
            return True
        if isinstance(expected, PythonStaticType):
            if expected.name in {"Any", "object"} or expected.name.startswith("TypeVar:"):
                return True
            if isinstance(actual, PythonStaticType) and actual.name == expected.name:
                if not expected.typeArguments:
                    return True
                if len(actual.typeArguments) == len(expected.typeArguments):
                    return all(self.accepts(a, b) for a, b in zip(actual.typeArguments, expected.typeArguments))
            if expected.name == "Union":
                return any(self.accepts(actual, item) for item in expected.typeArguments)
        if actual.kind == "object" and expected.kind in {"int", "float", "str"}:
            owner = self.valueOwner(actual)
            if owner is not None and owner.scalarBase is not None:
                return self.accepts(owner.scalarBase, expected)
        if isinstance(actual, PythonStaticType) and actual.name.startswith("TypeVar:") and actual.typeArguments:
            return self.accepts(actual.typeArguments[0], expected)
        if actual.kind == expected.kind == "object":
            first = self.moduleLoader.classById[actual.classId]
            second = self.moduleLoader.classById[expected.classId]
            if first.container is not None and second.container in {first.container, "Iterable", "Sequence", "Iterator"}:
                return second.elementType is None or first.elementType is not None and self.accepts(first.elementType, second.elementType)
            return self.isSubclass(first, second)
        return actual.kind == "int" and expected.kind == "float"

    def isSubclass(self, owner: DeviceClass, base: DeviceClass, seen: set[DeviceClass] | None = None) -> bool:
        """循環を避けながら継承関係を調べる。

        :param owner: 調べるクラス。
        :param base: 基底クラスの候補。
        :param seen: 訪問済みのクラス。
        :return: 同一または基底クラスならTrue。
        """
        if owner is base:
            return True
        visited = set() if seen is None else seen
        if owner in visited:
            return False
        visited.add(owner)
        return any(self.isSubclass(item, base, visited) for item in owner.bases)

    def comprehension(self, app: App) -> PythonType | None:
        """生成式の反復対象・束縛・条件・要素を局所スコープで解析する。

        :param app: generator形式のApp。
        :return: 反復結果の要素型を持つIterator型。要素が未定ならNone。
        """
        variables: dict[str, PythonVariable] = self.localVariables.setdefault(app, {})
        self.expressionScopes.append(variables)
        previous = self.narrowings
        try:
            self.bindExpressionTarget(app.args[1], self.elementType(self.expression(app.args[2])), variables)
            for clause in app.args[3:]:
                assert isinstance(clause, App), "生成式の後続節はAppで保持します"
                if clause.fncName() == "<filter>":
                    self.truthExpression(clause.args[0])
                    self.narrowings = {**self.narrowings, **self.refinement(clause.args[0], True)}
                else:
                    self.bindExpressionTarget(clause.args[0], self.elementType(self.expression(clause.args[1])), variables)
            value = self.expression(app.args[0])
            return PythonStaticType("Iterator", [value]) if value is not None else None
        finally:
            self.narrowings = previous
            self.expressionScopes.pop()

    def bindExpressionTarget(self, target: Term, type: PythonType | None, variables: dict[str, PythonVariable]) -> None:
        """内包表記の束縛先を外側へ漏らさず登録する。

        :param target: 単一またはアンパックの束縛先。
        :param type: 反復で得られる型。
        :param variables: この式だけに属する名前の表。
        """
        if isinstance(target, RefVar):
            variable = variables.get(target.name)
            if variable is None:
                variable = PythonVariable(name=target.name, scope="local", slot=-1, declaration=target)
                variables[target.name] = variable
            if type is not None:
                variable.type = type
            self.references[target] = _PythonBindingAlternative1(kind="variable", variable=variable)
        elif isinstance(target, App):
            values = type.typeArguments if isinstance(type, PythonStaticType) and type.name == "tuple" else []
            for index, item in enumerate(target.args):
                self.bindExpressionTarget(item, values[index] if index < len(values) else self.elementType(type), variables)

    def fieldDefinition(self, owner: DeviceClass, name: str, seen: set[DeviceClass] | None = None) -> DeviceField | None:
        """クラスと基底クラスから公開フィールドを検索する。

        :param owner: 検索を始めるクラス。
        :param name: フィールド名。
        :param seen: 継承の循環を検出する訪問済みクラス。
        :return: フィールド定義。見つからなければNone。
        """
        visited = set() if seen is None else seen
        if owner in visited:
            return None
        visited.add(owner)
        field = next((item for item in owner.fields if item.name == name), None)
        if field is not None:
            return field
        for base in owner.bases:
            field = self.fieldDefinition(base, name, visited)
            if field is not None:
                return field
        return None

    def bindTypeVariables(self, expected: PythonType | None, actual: PythonType | None, bindings: dict[str, PythonType]) -> None:
        """仮引数のTypeVarを実引数の構造から求める。

        :param expected: 仮引数の型。
        :param actual: 実引数の型。
        :param bindings: この呼出しだけの型変数の表。
        """
        if expected is None or actual is None:
            return
        if isinstance(actual, PythonStaticType) and actual.name == "?":
            return
        if isinstance(expected, PythonStaticType):
            if expected.name.startswith("TypeVar:"):
                previous = bindings.get(expected.name)
                bindings[expected.name] = actual if previous is None else self.unionType([previous, actual])
                return
            if isinstance(actual, PythonStaticType) and expected.name == actual.name:
                for left, right in zip(expected.typeArguments, actual.typeArguments):
                    self.bindTypeVariables(left, right, bindings)
        if expected.kind == "object":
            owner = self.moduleLoader.classById[expected.classId]
            if owner.container is not None:
                self.bindTypeVariables(owner.elementType, self.elementType(actual), bindings)

    def substituteType(self, type: PythonType | None, bindings: dict[str, PythonType]) -> PythonType | None:
        """型変数の対応を戻り値や複合型へ反映する。

        :param type: 置換する型。
        :param bindings: この呼出しで得た型変数の表。
        :return: 置換後の型。型変数や要素型の置換が未定ならNone。
        """
        if isinstance(type, PythonStaticType):
            if type.name in bindings:
                return bindings[type.name]
            if type.name.startswith("TypeVar:"):
                return None
            values = []
            for item in type.typeArguments:
                value = self.substituteType(item, bindings)
                if value is None:
                    return None
                values.append(value)
            if all(value is item for value, item in zip(values, type.typeArguments)):
                return type
            result = PythonStaticType(type.name, values, type.function)
            result.bound = type.bound
            return result
        if type is not None and type.kind == "object":
            owner = self.canonicalOwner(self.moduleLoader.classById[type.classId])
            if owner.container is not None:
                element = self.substituteType(owner.elementType, bindings)
                if element is None and owner.elementType is not None:
                    return None
                return type if element is owner.elementType else self.containerType(owner.container, element)
        return type

    def valueOwner(self, type: PythonType | None) -> DeviceClass | None:
        """組込みの値型またはユーザー型に対応するクラス宣言を得る。

        :param type: メソッドの対象になる値の型。
        :return: クラス宣言。未定または宣言がなければNone。
        """
        if type is None:
            return None
        if isinstance(type, PythonStaticType) and type.typeArguments and (type.name in {"type", "Generic"} or type.name.startswith("TypeVar:")):
            return self.valueOwner(type.typeArguments[0])
        name = type.name if isinstance(type, PythonStaticType) else type.kind
        if type.kind == "object":
            owner = self.canonicalOwner(self.moduleLoader.classById[type.classId])
            if owner.container is None:
                return owner
            name = owner.container
        if self.moduleLoader.builtins is not None:
            binding = self.moduleLoader.builtins.exports.get(name)
            if binding is not None and binding.kind == "class":
                return binding.definition
        return None

    def bindingReference(self, node: AbstractSyntaxNode, name: str) -> RefVar:
        """宣言や束縛先に対応する補助参照を一度だけ作る。

        :param node: 元の宣言・仮引数・文。
        :param name: 参照する名前。
        :return: 反復間で同じ実体を持つ名前参照。
        """
        if isinstance(node, RefVar):
            return node
        ref = self.bindingReferences.get(node)
        if ref is None:
            ref = RefVar(name)
            ref.charPos = node.charPos
            self.bindingReferences[node] = ref
        return ref

    def namedAnnotation(self, term: Term, name: str) -> TypeExpression:
        """型別名の式から作る名前付き注釈を反復間で再利用する。

        :param term: 注釈を作る元の式。
        :param name: 型の名前。
        :return: 元の式に対応する同じ注釈ノード。
        """
        annotation = self.annotationExpressions.get(term)
        if annotation is None:
            annotation = TypeExpression(name)
            annotation.charPos = term.charPos
            self.annotationExpressions[term] = annotation
        return annotation

    def assignmentTerm(self, node: AbstractSyntaxNode, operator: str, args: builtins.list[Term]) -> App:
        """代入の解析に使う補助演算を一度だけ作る。

        :param node: 元の代入式または型付き宣言。
        :param operator: 代入または複合代入を展開した演算子。
        :param args: 元の左辺と右辺。
        :return: 元位置を保持し、反復間で再利用する演算式。
        """
        term = self.assignmentTerms.get(node)
        if term is None:
            term = App(RefVar(operator), args)
            term.charPos = node.charPos
            self.assignmentTerms[node] = term
        return term

    def referenceKey(self, term: Term) -> object | None:
        """同じ変数・属性・固定添字の参照を、構文ノードに依存しないキーにする。

        辞書のget(key)は、同じ固定キーの添字参照へ対応付ける。
        生成式や一般の呼出しの子を先行して参照しない。

        :param term: 型を確認した参照式。
        :return: 変数の宣言または属性・添字の組。固定参照でなければNone。
        """
        if isinstance(term, RefVar):
            binding = self.binding(term)
            return binding.variable if binding.kind == "variable" else None
        if isinstance(term, App) and term.fncName() == "()" and len(term.args) in {2, 3}:
            target = term.args[0]
            if isinstance(target, App) and target.fncName() == "." and isinstance(target.args[1], RefVar) and target.args[1].name == "get" and isinstance(term.args[1], (Str, ConstNum)):
                hasDefault = len(term.args) == 3 and not (isinstance(term.args[2], RefVar) and term.args[2].name == "None")
                receiver = self.expression(target.args[0])
                if not hasDefault and isinstance(receiver, PythonStaticType) and receiver.name == "dict":
                    base = self.referenceKey(target.args[0])
                    if base is not None:
                        value = term.args[1].text if isinstance(term.args[1], Str) else term.args[1].value
                        return (base, "[]", value)
        if isinstance(term, App) and term.fncName() in {".", indexOpr} and term.args:
            base = self.referenceKey(term.args[0])
            if base is None:
                return None
            if term.fncName() == "." and isinstance(term.args[1], RefVar):
                return (base, ".", term.args[1].name)
            if term.fncName() == indexOpr and len(term.args) == 2 and isinstance(term.args[1], (ConstNum, Str)):
                value = term.args[1].value if isinstance(term.args[1], ConstNum) else term.args[1].text
                return (base, "[]", value)
        return None

    def invalidateNarrowing(self, target: Term) -> None:
        """再代入された参照と、その下の属性・添字の絞り込みを取り消す。

        :param target: 書き換えられる変数・属性・添字。
        """
        key = self.referenceKey(target)
        if key is None:
            return
        kept = {}
        for candidate, type in self.narrowings.items():
            parent = candidate
            while parent != key and isinstance(parent, tuple):
                parent = parent[0]
            if parent != key:
                kept[candidate] = type
        self.narrowings = kept

    def assignmentType(self, variable: PythonVariable, type: PythonType | None) -> None:
        """代入直後の型を、全代入を合流した変数型とは別に現在の経路へ記録する。

        :param variable: 代入先の変数。
        :param type: この代入で得られる型。未定の場合は記録しない。
        """
        if type is None:
            return
        if isinstance(type, PythonStaticType) and type.name in {"dict", "set", "frozenset"} and not type.typeArguments:
            type = variable.type or type
        self.narrowings = {**self.narrowings, variable: type}

    def invalidateAssignments(self, node: AbstractSyntaxNode) -> None:
        """分岐や繰返し内で書き換わる参照の古い絞り込みを取り消す。

        関数・クラスの宣言本体は、その宣言時に実行される代入として扱わない。

        :param node: 代入を調べる文または式。
        """
        if isinstance(node, (Fn, ClassDefinition)):
            return
        if isinstance(node, App) and node.isAssignmentApp():
            self.invalidateNarrowing(node.args[0])
        elif isinstance(node, TypedDeclarationStatement):
            self.invalidateNarrowing(node.target if node.target is not None else self.bindingReference(node, node.name))
        for child in node.children():
            self.invalidateAssignments(child)

    def tagRefinement(self, term: Term, value: str, truth: bool) -> dict[object, PythonType]:
        """属性のLiteralタグとの比較から、その属性を持つ型候補を絞り込む。

        :param term: kind等の属性参照。
        :param value: 比較するタグの文字列。
        :param truth: 等しい経路ならTrue、異なる経路ならFalse。
        :return: 属性を所有する参照先と型候補の表。
        """
        if not isinstance(term, App) or term.fncName() != "." or not isinstance(term.args[1], RefVar):
            return {}
        key = self.referenceKey(term.args[0])
        if key is None:
            return {}
        actual = self.expression(term.args[0])
        values = actual.typeArguments if isinstance(actual, PythonStaticType) and actual.name == "Union" else [actual] if actual is not None else []
        selected = []
        for item in values:
            owner = self.valueOwner(item)
            field = self.fieldDefinition(owner, term.args[1].name) if owner is not None else None
            if field is None or field.literalValues is None or ((value in field.literalValues) if truth else field.literalValues != {value}):
                selected.append(item)
        return {key: self.unionType(selected)} if selected else {}

    def refinement(self, condition: Term, truth: bool) -> dict[object, PythonType]:
        """型確認・None比較・タグ比較から、分岐内の名前や属性の型を求める。

        :param condition: 分岐の条件式。
        :param truth: 真側の分岐ならTrue。
        :return: 分岐内で適用する参照先と型の表。
        """
        if not isinstance(condition, App):
            key = self.referenceKey(condition)
            actual = self.expression(condition) if key is not None else None
            if truth and isinstance(actual, PythonStaticType) and actual.name == "Union":
                values = [item for item in actual.typeArguments if item.kind != "none"]
                return {key: self.unionType(values)} if values else {}
            return {}
        operator = condition.fncName()
        if operator == "not":
            return self.refinement(condition.args[0], not truth)
        if operator == "and" and truth or operator == "or" and not truth:
            previous = self.narrowings
            result = {}
            try:
                for item in condition.args:
                    self.narrowings = {**previous, **result}
                    result.update(self.refinement(item, truth))
                return result
            finally:
                self.narrowings = previous
        target = None
        expected = None
        if operator == "isinstance" and len(condition.args) == 2:
            target = condition.args[0]
            value = condition.args[1]
            expected = self.unionType([self.annotationValue(item) for item in value.args]) if isinstance(value, App) and value.fncName() == "," else self.annotationValue(value)
        elif operator == "<compare>" and len(condition.args) == 2 and isinstance(condition.args[0], App) and condition.args[0].fncName() == "type" and len(condition.args[0].args) == 1 and condition.comparisonOperators[0] in {"is", "is not", "==", "!="}:
            target = condition.args[0].args[0]
            expected = self.annotationValue(condition.args[1])
            if condition.comparisonOperators[0] in {"is not", "!="}:
                truth = not truth
        elif operator == "<compare>" and len(condition.args) == 2 and isinstance(condition.args[1], RefVar) and condition.args[1].name == "None" and condition.comparisonOperators[0] in {"is", "is not", "==", "!="}:
            target = condition.args[0]
            expected = noneType
            if condition.comparisonOperators[0] in {"is not", "!="}:
                truth = not truth
        if target is None and operator == "<compare>" and len(condition.args) == 2 and condition.comparisonOperators[0] in {"in", "not in"}:
            values = condition.args[1]
            if isinstance(values, App) and values.fncName() in {"<set>", "[]", ","} and values.args and all(isinstance(item, Str) for item in values.args):
                target = condition.args[0]
                expected = strType
                if condition.comparisonOperators[0] == "not in":
                    truth = not truth
        if target is not None and expected is not None:
            key = self.referenceKey(target)
            if key is None:
                return {}
            actual = self.expression(target)
            if actual is None:
                return {key: expected} if truth else {}
            values = actual.typeArguments if isinstance(actual, PythonStaticType) and actual.name == "Union" else [actual]
            selected = []
            for item in values:
                if truth:
                    if self.accepts(item, expected):
                        selected.append(item)
                    elif self.accepts(expected, item):
                        selected.append(expected)
                elif not self.accepts(item, expected):
                    selected.append(item)
            return {key: self.unionType(selected)} if selected else {key: expected} if truth else {}
        if operator == "<compare>":
            right = condition.args[-1]
            if isinstance(right, Str):
                if len(condition.args) == 2 and condition.comparisonOperators[0] in {"==", "!="}:
                    positive = truth if condition.comparisonOperators[0] == "==" else not truth
                    return self.tagRefinement(condition.args[0], right.text, positive)
                if truth and len(condition.args) > 2 and all(item == "==" for item in condition.comparisonOperators):
                    previous = self.narrowings
                    result = {}
                    try:
                        for left in condition.args[:-1]:
                            self.narrowings = {**previous, **result}
                            result.update(self.tagRefinement(left, right.text, True))
                        return result
                    finally:
                        self.narrowings = previous
        key = self.referenceKey(condition)
        if truth and key is not None:
            actual = self.expression(condition)
            if isinstance(actual, PythonStaticType) and actual.name == "Union":
                values = [item for item in actual.typeArguments if item.kind != "none"]
                return {key: self.unionType(values)} if values else {}
        return {}

    def callValue(self, type: PythonStaticType, app: App, args: builtins.list[Term]) -> PythonType | None:
        """変数やコレクションから取り出した関数値を呼び出しとして解析する。

        :param type: Callable型またはそのUnion。
        :param app: 呼出し元の式。
        :param args: 明示引数の一覧。
        :return: 呼出し結果の型。推論中ではNone。
        """
        if type.name == "Union":
            values = []
            for item in type.typeArguments:
                if not isinstance(item, PythonStaticType) or item.name != "Callable":
                    return self.fail(app, "呼出し可能でない型が含まれています")
                value = self.callValue(item, app, args)
                if value is not None:
                    values.append(value)
            return self.unionType(values) if values else None
        if type.function is not None:
            return self.userArguments(app, args, type.function, 1 if type.bound else 0)
        if len(type.typeArguments) == 2 and isinstance(type.typeArguments[0], PythonStaticType) and type.typeArguments[0].name == "parameters":
            parameters = type.typeArguments[0].typeArguments
            if len(parameters) != len(args):
                return self.fail(app, "Callableの引数の個数が一致しません")
            for argument, expected in zip(args, parameters):
                self.compatible(self.expression(argument), expected, argument)
        else:
            for argument in args:
                self.expression(argument)
        return type.typeArguments[-1] if type.typeArguments else None

    def prepare(self) -> None:
        """公開宣言を先に登録し、循環importと型注釈を解決する。"""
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
        pending = builtins.list(self.functions.values())
        index = 0
        while index < len(pending):
            fn = pending[index]
            index += 1
            nodes = []
            fn.node.block.getAll(nodes)
            for node in nodes:
                if not isinstance(node, Fn):
                    continue
                parent = next((item for item in node.ancestors()[1:] if isinstance(item, Fn)), None)
                if parent is fn.node and node.name not in fn.nestedFunctions:
                    pending.append(self.createFunction(node, parent=fn))
        for statement in self.module.block.statements:
            if isinstance(statement, TypedDeclarationStatement) and statement.annotation.name.split(".")[-1] == "TypeAlias" and statement.value is not None:
                self.typeAliases[statement.name] = statement.value
                self.addVariable(statement.name, statement)
            elif isinstance(statement, CallStatement) and isinstance(statement.app, App) and statement.app.fncName() == "=":
                target, value = statement.app.args
                if isinstance(target, RefVar):
                    self.addVariable(target.name, target)
                    if isinstance(value, App) and value.fncName() == "TypeVar":
                        self.typeAliases[target.name] = value
            elif isinstance(statement, TypedDeclarationStatement) and statement.target is None:
                self.addVariable(statement.name, statement)
        if self.moduleLoader.builtins is None and getattr(self, "moduleName", "") != "builtins":
            self.moduleLoader.load("builtins", self.module.sourcePath)
        self.registerModuleImports()
        for name in self.typeAliases:
            self.globals[name].type = PythonStaticType("type", [self.aliasType(name)])
        self.registerClassTypes()
        self.collect(self.module.block)
        for fn in self.functions.values():
            if self.numericFunction(fn.node):
                continue
            self.scope = fn
            for index, (variable, declaration) in enumerate(zip(fn.parameters, fn.node.args)):
                if fn.owner is not None and index == 0 and declaration.name in {"self", "cls"} and declaration.annotation is None:
                    continue
                if declaration.annotation is not None:
                    variable.type = self.annotationType(declaration.annotation)
                    if declaration.parameterKind == "vararg":
                        variable.type = self.containerType("tuple", variable.type)
                    elif declaration.parameterKind == "kwarg":
                        variable.type = PythonStaticType("dict", [strType, variable.type])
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
        self.moduleName: str = Path(self.module.sourcePath).stem if self.module.sourcePath is not None else "__main__"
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
        self.arrayParents = self.moduleLoader.arrayParents
        self.nativeFunctions = {fn.name: fn for fn in api.functions}
        self.scope = None
        self.changed = False
        self.checking = False
        self.prepared = False
        self.importBindings = {None: {}}
        self.exports = {}
        self.typeAliases: dict[str, Term] = {}
        self.resolvingAliases: set[str] = set()
        self.expressionScopes: builtins.list[dict[str, PythonVariable]] = []
        self.narrowings: dict[object, PythonType] = {}
        self.localVariables: dict[Term, dict[str, PythonVariable]] = {}
        self.bindingReferences: dict[AbstractSyntaxNode, RefVar] = {}
        self.annotationTargets: dict[TypeExpression, Term] = {}
        self.annotationExpressions: dict[Term, TypeExpression] = {}
        self.assignmentTerms: dict[AbstractSyntaxNode, App] = {}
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
        if isinstance(type, PythonStaticType):
            return type.name + ("[" + ", ".join(self.typeName(item) for item in type.typeArguments) + "]" if type.typeArguments else "")
        if type.kind == "object":
            owner = self.moduleLoader.classById.get(type.classId)
            return self.canonicalOwner(owner).name if owner is not None else "不明なクラス"
        return type.kind

    def canonicalOwner(self, owner: DeviceClass) -> DeviceClass:
        """
        合流した列・配列型の代表を得て、IDの統合経路を短縮する。
        :param owner: 対象を所有するクラス。
        :return: 型統合後の代表クラス。
        """
        classId = owner.id
        path = []
        while classId in self.arrayParents:
            path.append(classId)
            classId = self.arrayParents[classId]
        for previous in path:
            self.arrayParents[previous] = classId
        return self.moduleLoader.classById[classId]

    def canonicalType(self, type: PythonType | None) -> PythonType | None:
        """
        参照型のIDを代表へ置き換える。
        :param type: 処理する型。
        :return: 同じ値種別を持つ正規化型。未定ならNone。
        """
        if type is None or type.kind != "object":
            return type
        owner = self.canonicalOwner(self.moduleLoader.classById[type.classId])
        return type if owner.id == type.classId else _PythonTypeAlternative2(kind="object", classId=owner.id)

    def merge(
        self,
        left: PythonType | None,
        right: PythonType | None,
        node: AbstractSyntaxNode,
    ) -> PythonType | None:
        """
        変数・式・戻り値の推論結果を統合し、異なる値型はUnionとして保持する。
        :param left: 比較・統合する左側の型。
        :param right: 比較・統合する右側の型。
        :param node: 対象の構文木ノード。
        :return: 統合した型。両方が未定ならNone、診断依存型ならerror。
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
        if isinstance(left, PythonStaticType) and isinstance(right, PythonStaticType) and left.name == right.name and left.name in {"dict", "tuple", "set", "frozenset", "Iterator"}:
            if not left.typeArguments:
                return right
            if not right.typeArguments:
                return left
            if len(left.typeArguments) == len(right.typeArguments):
                return PythonStaticType(left.name, [self.merge(a, b, node) for a, b in zip(left.typeArguments, right.typeArguments)])
        if left.kind == right.kind == "object":
            first = self.moduleLoader.classById[left.classId]
            second = self.moduleLoader.classById[right.classId]
            if second.id < first.id:
                first, second = second, first
                left, right = right, left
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
        return self.unionType([left, right])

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
        """クラスとメソッドの宣言を登録し、注釈の解決はimport後に行う。"""
        for node in self.module.block.statements:
            if not isinstance(node, ClassDefinition):
                continue
            if node.name in self.classes:
                self.fail(node, "クラス名が重複しています: " + node.name)
                continue
            owner = DeviceClass(id=self.moduleLoader.nextClassId(), name=node.name, kind="record", constructor=None, methods=[], fields=[], userClass=node, userMethods={})
            self.classes[node.name] = owner
            self.moduleLoader.registerClass(owner)
            self.userFields[owner] = {}
            self.exports[node.name] = _PythonBindingAlternative2(kind="class", definition=owner)
        for owner in builtins.list(self.classes.values()):
            if owner not in self.userFields:
                continue
            assert owner.userClass is not None, "ユーザークラスには構文木が必要です"
            assert owner.userMethods is not None, "ユーザークラスにはメソッド表が必要です"
            for statement in owner.userClass.block.statements:
                if isinstance(statement, Fn):
                    decorators = set()
                    for decorator in statement.decorators:
                        if isinstance(decorator, RefVar):
                            decorators.add(decorator.name)
                        else:
                            self.fail(decorator, "デコレーターには単純名を指定してください")
                    if statement.name in owner.userMethods and "overload" not in decorators:
                        self.fail(statement, "メソッド名が重複しています: " + statement.name)
                        continue
                    if not decorators & {"staticmethod", "classmethod"} and (not statement.args or statement.args[0].name != "self"):
                        self.fail(statement, "メソッドの先頭引数はselfにしてください")
                    fn = self.createFunction(statement, owner)
                    owner.userMethods[statement.name] = fn
                    nodes = []
                    statement.block.getAll(nodes)
                    for item in nodes:
                        target = item.args[0] if isinstance(item, App) and item.isAssignmentApp() else item.target if isinstance(item, TypedDeclarationStatement) else None
                        if isinstance(target, App) and target.fncName() == "." and isinstance(target.args[0], RefVar) and target.args[0].name in {"self", "cls"}:
                            assert isinstance(target.args[1], RefVar), "属性名は名前参照で保持します"
                            self.userFields[owner].setdefault(target.args[1].name, target)
                            if isinstance(item, TypedDeclarationStatement):
                                owner.fieldDeclarations[target.args[1].name] = item
                elif isinstance(statement, TypedDeclarationStatement):
                    owner.fieldDeclarations[statement.name] = statement
                elif isinstance(statement, CallStatement) and isinstance(statement.app, App) and statement.app.fncName() == "=" and isinstance(statement.app.args[0], RefVar):
                    owner.fieldDeclarations[statement.app.args[0].name] = statement
                elif not (statement.keyword == "pass" or isinstance(statement, CallStatement) and isinstance(statement.app, Str)):
                    self.fail(statement, "クラス本体はメソッド定義とフィールド宣言にしてください")

    def userArguments(self, app: App, args: builtins.list[Term], fn: PythonFunction,
                      offset: int = 0, receiver: PythonType | None = None) -> PythonType | None:
        """通常・可変長・キーワード引数を照合し、型変数を戻り値へ反映する。

        :param app: 対象の呼出し式。
        :param args: 明示引数の一覧。
        :param fn: 呼出し先の関数。
        :param offset: selfやclsを除くための開始位置。
        :param receiver: 束縛メソッドの対象型。
        :return: 型変数を置換した戻り値型。不正な呼出しではerror。
        """
        declared = fn.node.args[offset:]
        assigned = set()
        bindings = {}
        if receiver is not None and fn.parameters:
            self.bindTypeVariables(fn.parameters[0].type, receiver, bindings)
        position = 0
        valid = True
        unpacked = False
        for argument in args:
            if isinstance(argument, KeywordArgument):
                index = next((i for i, item in enumerate(declared) if item.name == argument.name and item.parameterKind != "vararg"), None)
                if index is None:
                    index = next((i for i, item in enumerate(declared) if item.parameterKind == "kwarg"), None)
                value = argument.value
                actual = self.expression(value)
            else:
                value = argument
                if isinstance(value, App) and value.fncName() in {"*", "**"}:
                    unpacked = True
                    self.expression(value.args[0])
                    continue
                index = position if position < len(declared) and declared[position].parameterKind not in {"keywordOnly", "kwarg"} else None
                if index is not None and declared[index].parameterKind != "vararg":
                    position += 1
                actual = self.expression(value)
            if index is None:
                self.fail(argument, "未知のキーワード引数または位置引数が多すぎます")
                valid = False
                continue
            declaration = declared[index]
            if index in assigned and declaration.parameterKind not in {"vararg", "kwarg"}:
                self.fail(argument, "引数が重複しています: " + declaration.name)
                valid = False
            assigned.add(index)
            parameter = fn.parameters[index + offset]
            expected = parameter.type
            if declaration.parameterKind == "vararg":
                expected = self.elementType(expected)
            elif declaration.parameterKind == "kwarg" and isinstance(expected, PythonStaticType) and len(expected.typeArguments) == 2:
                expected = expected.typeArguments[1]
            self.bindTypeVariables(expected, actual, bindings)
            if declaration.annotation is not None:
                expected = self.substituteType(expected, bindings)
                if isinstance(value, App) and value.fncName() == "<lambda>" and isinstance(expected, PythonStaticType) and expected.name == "Callable" and expected.typeArguments and isinstance(expected.typeArguments[0], PythonStaticType):
                    assert isinstance(value.args[0], App), "lambdaの仮引数は一覧で保持します"
                    variables: dict[str, PythonVariable] = self.localVariables.setdefault(value, {})
                    for parameter, type in zip(value.args[0].args, expected.typeArguments[0].typeArguments):
                        assert isinstance(parameter, (RefVar, KeywordArgument)), "lambdaの仮引数には名前が必要です"
                        self.bindExpressionTarget(self.bindingReference(parameter, parameter.name), type, variables)
                    actual = self.expression(value)
                valid = self.compatible(actual, expected, argument) and valid
            else:
                self.update(parameter, actual, argument)
        for index, declaration in enumerate(declared):
            if index in assigned or declaration.parameterKind in {"vararg", "kwarg"}:
                continue
            if declaration.defaultValue is None:
                if not unpacked:
                    self.fail(app, "必須引数がありません: " + declaration.name)
                    valid = False
            elif not isinstance(declaration.defaultValue, RefVar) or declaration.defaultValue.name != "Ellipsis":
                resolver = fn.resolver or self
                previous = resolver.scope
                resolver.scope = fn.parent
                try:
                    actual = resolver.expression(declaration.defaultValue)
                    if declaration.annotation is None:
                        self.update(fn.parameters[index + offset], actual, declaration)
                    else:
                        self.compatible(actual, fn.parameters[index + offset].type, declaration)
                finally:
                    resolver.scope = previous
        if valid:
            self.validCalls.add(fn)
        else:
            self.invalidCalls.add(fn)
        return self.substituteType(fn.type, bindings) if valid else errorType

    def registerModuleImports(self) -> None:
        """
        絶対・相対importとfrom-importを読み、名前・別名を各スコープへ登録する。

        numpyは既存API定義、通常のモジュールとシステム宣言はModuleLoaderから解決する。
        対象のコードは実行せず、循環先では先に登録した公開宣言を参照する。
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
                if statement.moduleName == "__future__" and all(item.name == "annotations" for item in statement.imports):
                    self.validImports.add(statement)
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
                mappedDtype = {"float32": "float32", "uint8": "uint8", "object_": "object"}.get(dtypeName)
                if mappedDtype is None:
                    self.fail(value, "未対応のdtypeです")
                    dtype = "float32"
                else:
                    dtype = mappedDtype
                dtypeCode = {"float32": 1, "uint8": 2, "object": 3}[dtype]
            elif item.parameter.type != "shape":
                self.expression(item.value)
        key = (dtype, len(axes))
        owner = self.moduleLoader.arrayClasses.get(key)
        if owner is None:
            owner = DeviceClass(id=self.moduleLoader.nextClassId(), name=f"ndarray[{dtype},{len(axes)}]", kind="record", constructor=None, methods=[], fields=[], array=_DeviceClassArray(dtype=dtype, rank=len(axes)))
            self.moduleLoader.arrayClasses[key] = owner
            self.moduleLoader.registerClass(owner)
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
        if variables is self.globals and (self.reserved(name) or name in self.functions) or name in self.importBindings.get(scope, {}):
            self.fail(declaration, "宣言済みの名前には代入できません: " + name)
            self.invalidDeclarations.add(declaration)
            return None
        variable = PythonVariable(name=name, scope="global" if variables is self.globals else "local", slot=-1, declaration=declaration)
        variable.resolver = self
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
                if statement.name in self.typeAliases:
                    continue
                if statement.target is None:
                    variable = self.addVariable(statement.name, statement, scope)
                    if variable is not None:
                        variable.type = self.annotationType(statement.annotation)
            elif isinstance(statement, CallStatement) and isinstance(statement.app, App) and statement.app.isAssignmentApp():
                assignment = statement.app
                while True:
                    self.collectTarget(assignment.args[0], scope)
                    if not isinstance(assignment.args[1], App) or not assignment.args[1].isAssignmentApp():
                        break
                    assignment = assignment.args[1]
            elif isinstance(statement, IfStatement):
                self.collect(statement.ifBlock, scope)
                if statement.elseIf is not None:
                    self.collect(BlockStatement([statement.elseIf]), scope)
                if statement.elseBlock is not None:
                    self.collect(statement.elseBlock, scope)
            elif isinstance(statement, (ForStatement, WhileStatement)):
                if isinstance(statement, ForStatement):
                    self.collectTarget(statement.initializer, scope)
                self.collect(statement.block, scope)
            if statement.bindingName is not None:
                self.addVariable(statement.bindingName, statement, scope)
            for body in statement.blocks:
                self.collect(body, scope)
            for clause in statement.clauses:
                self.collect(BlockStatement([clause]), scope)

    def collectTarget(self, target: Variable | Term, scope: PythonFunction | None) -> None:
        """単一の束縛先とアンパック内の名前を登録する。

        :param target: 代入先またはfor文の束縛先。
        :param scope: 登録先の関数。モジュール直下ではNone。
        """
        if isinstance(target, (Variable, RefVar)):
            self.addVariable(target.name, target, scope)
        elif isinstance(target, App) and target.fncName() in {",", "[]", "*"}:
            for item in target.args:
                self.collectTarget(item, scope)

    def updateTarget(self, target: Variable | Term, type: PythonType | None, node: AbstractSyntaxNode) -> None:
        """反復値やタプルの位置ごとの要素型を束縛先へ反映する。

        :param target: 型を更新する束縛先。
        :param type: 代入される値の型。
        :param node: 診断位置に使う元ノード。
        """
        if isinstance(target, (Variable, RefVar)):
            ref = self.bindingReference(target, target.name)
            ref.charPos = target.charPos
            binding = self.binding(ref)
            if binding.kind == "variable":
                self.invalidateNarrowing(ref)
                self.update(binding.variable, type, node)
                self.assignmentType(binding.variable, type)
                self.remember(ref, self.narrowings.get(binding.variable, binding.variable.type))
        elif isinstance(target, App) and target.fncName() in {",", "[]", "*"}:
            positional = type.typeArguments if isinstance(type, PythonStaticType) and type.name == "tuple" else []
            for index, item in enumerate(target.args):
                element = positional[index] if index < len(positional) else self.elementType(type)
                self.updateTarget(item, element, node)

    def binding(self, ref: RefVar) -> PythonBinding:
        """内包表記・関数の外側・モジュール・組込みの順で名前を解決する。

        :param ref: 解決する名前参照。
        :return: 名前が参照する宣言またはerrorへの束縛。
        """
        binding = None
        if ref.name in {"__name__", "__file__", "__package__"}:
            binding = _PythonBindingAlternative5(kind="constant", name=ref.name, type=strType)
        elif ref.name in {"True", "False", "None", "Ellipsis"}:
            binding = _PythonBindingAlternative5(kind="constant", name=ref.name, type=noneType if ref.name in {"None", "Ellipsis"} else intType)
        for variables in reversed(self.expressionScopes):
            if binding is None and ref.name in variables:
                binding = _PythonBindingAlternative1(kind="variable", variable=variables[ref.name])
        scope = self.scope
        while scope is not None and binding is None:
            if ref.name in scope.globalNames:
                break
            if ref.name in scope.variables:
                binding = _PythonBindingAlternative1(kind="variable", variable=scope.variables[ref.name])
            elif ref.name in self.importBindings.get(scope, {}):
                binding = self.importBindings[scope][ref.name]
            elif ref.name in scope.nestedFunctions:
                binding = _PythonBindingAlternative4(kind="function", definition=scope.nestedFunctions[ref.name])
            scope = scope.parent
        if binding is None:
            if ref.name in self.globals:
                binding = _PythonBindingAlternative1(kind="variable", variable=self.globals[ref.name])
            elif ref.name in self.importBindings[None]:
                binding = self.importBindings[None][ref.name]
            elif ref.name in self.classes:
                binding = _PythonBindingAlternative2(kind="class", definition=self.classes[ref.name])
            elif ref.name in self.functions and self.functions[ref.name].owner is None:
                binding = _PythonBindingAlternative4(kind="function", definition=self.functions[ref.name])
            elif ref.name in self.nativeFunctions:
                binding = _PythonBindingAlternative3(kind="native", definition=self.nativeFunctions[ref.name])
            elif self.moduleLoader.builtins is not None:
                binding = self.moduleLoader.builtins.exports.get(ref.name)
        if binding is None:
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
        if isinstance(type, PythonStaticType) and type.name == "Union":
            return all([self.requireNumeric(item, term, integer) for item in type.typeArguments])
        if type.kind == "object":
            owner = self.valueOwner(type)
            if owner is not None and owner.scalarBase is not None:
                type = owner.scalarBase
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
        if isinstance(actual, PythonStaticType) and actual.name.startswith("TypeVar:") and actual.typeArguments:
            return self.compatible(actual.typeArguments[0], expected, node)
        if actual.kind == "object" and expected.kind in {"int", "float", "str"}:
            owner = self.valueOwner(actual)
            if owner is not None and owner.scalarBase is not None:
                return self.compatible(owner.scalarBase, expected, node)
        if isinstance(expected, PythonStaticType):
            if expected.name in {"object", "Any"} or expected.name.startswith("Forward:"):
                return True
            if expected.name.startswith("TypeVar:"):
                return self.compatible(actual, expected.typeArguments[0], node) if expected.typeArguments else True
            if expected.name == "Union":
                values = actual.typeArguments if isinstance(actual, PythonStaticType) and actual.name == "Union" else [actual]
                return all(any(self.accepts(item, choice) for choice in expected.typeArguments) for item in values)
        if isinstance(actual, PythonStaticType) and actual.name in {"Any", "Never", "NoReturn"}:
            return True
        if isinstance(actual, PythonStaticType) and actual.name == "Union":
            return all(self.compatible(item, expected, node) for item in actual.typeArguments)
        if isinstance(actual, PythonStaticType) and expected.kind == "object":
            other = self.moduleLoader.classById[expected.classId]
            if other.container in {"Iterable", "Iterator", "Sequence", "tuple"}:
                element = self.elementType(actual)
                if element is not None:
                    return self.compatible(element, other.elementType, node)
        if isinstance(actual, PythonStaticType) and isinstance(expected, PythonStaticType) and actual.name == expected.name:
            if expected.name == "Callable":
                return True
            if not actual.typeArguments and expected.typeArguments:
                actual.typeArguments = builtins.list(expected.typeArguments)
                self.changed = True
                return True
            if not expected.typeArguments:
                return True
            if len(actual.typeArguments) == len(expected.typeArguments):
                return all(self.compatible(a, b, node) for a, b in zip(actual.typeArguments, expected.typeArguments))
        if sameType(actual, expected) or actual.kind == "int" and expected.kind == "float" or actual.kind == "none" and expected.kind == "object":
            return True
        if actual.kind == expected.kind == "object":
            owner = self.moduleLoader.classById[actual.classId]
            other = self.moduleLoader.classById[expected.classId]
            if self.isSubclass(owner, other):
                return True
            if owner.container is not None and other.container in {owner.container, "Sequence", "Iterable", "Iterator"}:
                if owner.elementType is None and other.elementType is not None:
                    owner.elementType = other.elementType
                    self.changed = True
                    return True
                if other.elementType is None:
                    return True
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
        return self.canonicalOwner(self.moduleLoader.classById[type.classId]) if type is not None and type.kind == "object" else None

    def arrayItem(self, app: App, write: bool = False) -> PythonType | None:
        """
        列・辞書・タプルの添字とスライス、ndarrayの要素を解決する。
        対象が未定でも添字の参照は解決するが、整数型の制約はまだ課さない。
        :param app: 対象の呼出し式または演算式。
        :param write: 書込み先として検査する指定。
        :return: 要素型またはshapeのint。推論途中はundefined、不正ならerror。
        """
        actual = self.expression(app.args[0])
        if actual is None or actual.kind == "error":
            for index in app.args[1:]:
                self.expression(index)
            return actual
        if isinstance(actual, PythonStaticType) and actual.name == "Union":
            return self.unionOperation(app, app.args[0], actual, write)
        if any(isinstance(item, App) and item.fncName() == "<slice>" for item in app.args[1:]):
            for item in app.args[1:]:
                self.expression(item)
            return actual
        if isinstance(actual, PythonStaticType):
            if actual.name == "dict":
                key = self.expression(app.args[1])
                if len(actual.typeArguments) == 2:
                    self.compatible(key, actual.typeArguments[0], app.args[1])
                    return actual.typeArguments[1]
                return None
            if actual.name == "tuple":
                if isinstance(app.args[1], ConstNum) and isinstance(app.args[1].value, int):
                    index = app.args[1].value
                    if -len(actual.typeArguments) <= index < len(actual.typeArguments):
                        return actual.typeArguments[index]
                return self.elementType(actual)
            if actual.name == "type":
                return actual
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
        if type is not None and type.kind not in {"int", "float", "object", "none", "str", "error", "static"}:
            self.fail(term, "条件として使用できない型です")
        return type

    def field(self, app: App, write: bool = False) -> DeviceField | None:
        """
        recordの公開フィールドを解決し、属性式の型と定義を記録する。
        :param app: 対象の呼出し式または演算式。
        :param write: 書込み先として検査する指定。
        :return: 利用可能なフィールド定義。未定または不正ならundefined。
        """
        owner = self.valueOwner(self.expression(app.args[0]))
        if owner is None:
            return None
        assert isinstance(app.args[1], RefVar), "属性名には名前参照が必要です"
        member = app.args[1].name
        field = self.fieldDefinition(owner, member)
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
        if isinstance(target, RefVar) and target.name == "launch" and target.name not in self.globals and target.name not in self.functions:
            return self.kernelLaunch(app)
        binding = self.qualifiedBinding(target)
        if self.moduleLoader.builtins is not None and binding is not None:
            builtin = None
            if binding.kind == "function" and binding.definition.resolver is not None and getattr(binding.definition.resolver, "moduleName", "") == "builtins":
                builtin = binding.definition.node.name
            elif binding.kind == "class":
                candidate = self.moduleLoader.builtins.exports.get(binding.definition.name)
                if candidate is not None and candidate.kind == "class" and candidate.definition is binding.definition:
                    builtin = binding.definition.name
            if builtin in {"range", "len", "int", "float", "str", "bool", "list", "tuple", "dict", "set", "frozenset", "type", "super", "sum", "getattr", "iter", "reversed"}:
                return self.builtinCall(builtin, app, args)
        if binding is not None and binding.kind == "variable":
            type = self.expression(target)
            if isinstance(type, PythonStaticType) and type.name in {"Callable", "Union"}:
                return self.callValue(type, app, args)
        if binding is not None and binding.kind == "function":
            if binding.definition.resolver is not None and getattr(binding.definition.resolver, "moduleName", "") == "builtins":
                name = binding.definition.node.name
                if name == "zip":
                    types = [self.elementType(self.expression(item)) for item in args]
                    return PythonStaticType("Iterator", [PythonStaticType("tuple", types)]) if all(item is not None for item in types) else None
                if name in {"min", "max"}:
                    positional = [item for item in args if not isinstance(item, KeywordArgument)]
                    if not positional or len(positional) > 1 and any(isinstance(item, KeywordArgument) and item.name == "default" for item in args):
                        return self.fail(app, "min/maxの引数の組合せが不正です")
                    result = self.elementType(self.expression(positional[0])) if len(positional) == 1 else None
                    for item in args:
                        if isinstance(item, KeywordArgument):
                            type = self.expression(item.value)
                            if item.name == "default":
                                result = self.merge(result, type, item)
                        elif len(positional) != 1:
                            result = self.merge(result, self.expression(item), item)
                    return result
            self.calls[app] = _PythonCallAlternative4(kind="function", definition=binding.definition)
            return self.userArguments(app, args, binding.definition)
        if binding is not None and binding.kind == "native":
            self.calls[app] = _PythonCallAlternative3(kind="native", definition=binding.definition)
            valid = self.nativeArguments(app, args, binding.definition)
            return binding.definition.returnType if valid else errorType
        if binding is not None and binding.kind == "class":
            owner = binding.definition
            if owner.userClass is not None:
                fn = self.methodDefinition(owner, "__init__")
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
            assert isinstance(target.args[1], RefVar), "属性名は名前参照で保持します"
            receiver = self.expression(target.args[0])
            if isinstance(receiver, PythonStaticType) and receiver.name == "Union":
                return self.unionOperation(app, target.args[0], receiver)
            container = self.owner(target.args[0])
            if container is not None and container.container == "list" and target.args[1].name in {"append", "extend"} and len(args) == 1:
                value = self.expression(args[0])
                element = self.merge(container.elementType, self.elementType(value) if target.args[1].name == "extend" else value, app)
                if element is not None and (container.elementType is None or not sameType(container.elementType, element)):
                    container.elementType = element
                    self.changed = True
                return noneType
            if isinstance(receiver, PythonStaticType) and receiver.name == "set" and target.args[1].name in {"add", "update"} and len(args) == 1:
                type = self.expression(args[0])
                element = self.elementType(type) if target.args[1].name == "update" else type
                previous = receiver.typeArguments[0] if receiver.typeArguments else None
                merged = self.merge(previous, element, app)
                if merged is not None and (previous is None or not sameType(previous, merged)):
                    receiver.typeArguments = [merged]
                    self.changed = True
                return noneType
            owner = self.valueOwner(receiver)
            if owner is None:
                return None
            assert isinstance(target.args[1], RefVar), "属性名には名前参照が必要です"
            member = target.args[1].name
            fn = self.methodDefinition(owner, member)
            if fn is not None:
                self.calls[app] = _PythonCallAlternative2(kind="userMethod", owner=owner, definition=fn)
                result = self.userArguments(app, args, fn, 0 if any(isinstance(item, RefVar) and item.name == "staticmethod" for item in fn.node.decorators) else 1, receiver)
                if isinstance(receiver, PythonStaticType) and receiver.name == "dict" and len(receiver.typeArguments) == 2 and member in {"get", "setdefault", "pop"} and result is not errorType:
                    default = args[1] if len(args) > 1 else next((item.value for item in args if isinstance(item, KeywordArgument) and item.name == "default"), None)
                    fallback = self.expression(default) if default is not None else noneType if member != "pop" else None
                    return self.merge(receiver.typeArguments[1], fallback, app)
                return result
            method = next((method for method in owner.methods if method.name == member), None)
            if method is not None:
                self.calls[app] = _PythonCallAlternative1(kind="method", owner=owner, definition=method)
                return method.returnType if self.nativeArguments(app, args, method) else errorType
            if self.checking:
                return self.fail(app, "メソッドがありません: " + owner.name + "." + member)
            return None
        type = self.expression(target)
        if isinstance(type, PythonStaticType) and type.name in {"Callable", "Union"}:
            return self.callValue(type, app, args)
        for argument in args:
            self.expression(argument.value if isinstance(argument, KeywordArgument) else argument)
        return self.fail(app, "呼出し可能な関数・クラス・メソッドが必要です")

    def annotationType(self, annotation: TypeExpression) -> PythonType:
        """型注釈を組込み型・複合型・別名・ユーザークラスへ解決する。

        :param annotation: 宣言に付いた型注釈。
        :return: 解決した型。不正な注釈では診断用のerror型。
        """
        name = annotation.name
        short = name.split(".")[-1]
        arguments = annotation.typeArguments
        basic = {"int": intType, "bool": intType, "float": floatType, "str": strType, "None": noneType}
        if name in basic:
            return basic[name] if not arguments else self.fail(annotation, "この型に型引数は指定できません")
        if short in {"Any", "object", "NoReturn", "Never", "TypeAlias"}:
            return PythonStaticType(short)
        if name in self.typeAliases:
            return self.aliasType(name)
        if name == "":
            return PythonStaticType("parameters", [self.annotationType(item) for item in arguments])
        if short == "Literal":
            values = []
            for item in arguments:
                value = item.name
                values.append(noneType if value == "None" else strType if value.startswith(("'", '"')) else floatType if "." in value else intType)
            return self.unionType(values)
        if short in {"Union", "Optional"}:
            values = [self.annotationType(item) for item in arguments]
            if short == "Optional":
                values.append(noneType)
            return self.unionType(values)
        target = self.annotationTargets.get(annotation)
        if target is None:
            parts = name.split(".")
            target = RefVar(parts[0])
            target.charPos = annotation.charPos
            for part in parts[1:]:
                target = App(RefVar("."), [target, RefVar(part)])
                target.charPos = annotation.charPos
            self.annotationTargets[annotation] = target
        binding = self.qualifiedBinding(target) if short not in {"list", "tuple", "dict", "set", "frozenset", "type", "bytes", "..."} else None
        if binding is not None and binding.kind == "variable":
            variable = binding.variable
            while variable.importedFrom is not None:
                variable = variable.importedFrom
            resolver = variable.resolver
            if resolver is not None and variable.name in resolver.typeAliases:
                return resolver.aliasType(variable.name)
            if isinstance(variable.type, PythonStaticType) and variable.type.name == "type":
                return variable.type.typeArguments[0]
        if binding is not None and binding.kind == "class":
            short = binding.definition.name
        values = [self.annotationType(item) for item in arguments if item.name != "..."]
        if short in {"list", "List", "Sequence", "Iterable", "Iterator", "tuple", "Tuple"}:
            if short in {"tuple", "Tuple"} and len(values) > 1:
                return PythonStaticType("tuple", values)
            element = values[0] if values else None
            return self.containerType("tuple" if short in {"tuple", "Tuple"} else "list" if short in {"list", "List"} else short, element)
        if short in {"dict", "Dict", "Mapping", "set", "Set", "frozenset", "Callable", "ClassVar", "Final", "Annotated", "type", "bytes"}:
            if short in {"ClassVar", "Final", "Annotated"} and values:
                return values[0]
            return PythonStaticType({"Dict": "dict", "Set": "set", "Mapping": "dict"}.get(short, short), values)
        if binding is not None and binding.kind == "class":
            result = _PythonTypeAlternative2(kind="object", classId=binding.definition.id)
            return PythonStaticType("Generic", [result, *values]) if values else result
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

    def unionOperation(self, app: App, operand: Term, type: PythonStaticType, write: bool = False) -> PythonType | None:
        """Unionの各候補で同じ操作を解析し、すべての結果を合流する。

        一候補の属性だけでUnion全体を許可しない。未定の候補があれば結果も保留する。

        :param app: 属性・添字・呼出し・演算の式。
        :param operand: Union型を持つ対象式。
        :param type: 対象式のUnion型。
        :param write: 添字を代入先として検査する場合はTrue。
        :return: 各候補の結果を合流した型。候補が未定ならNone。
        """
        previous = self.narrowings
        key = self.referenceKey(operand)
        if key is None:
            key = operand
        values = []
        try:
            for choice in type.typeArguments:
                self.narrowings = {**previous, key: choice}
                result = self.arrayItem(app, True) if write else self.operation(app)
                if result is None:
                    return None
                values.append(result)
            return self.unionType(values) if values else None
        finally:
            self.narrowings = previous

    def operation(self, app: App) -> PythonType | None:
        """
        属性・比較・論理・数値演算を解析し、それ以外は呼出しとして解決する。
        :param app: 対象の呼出し式または演算式。
        :return: 演算結果の型。推論途中はundefined、制約違反はerror。
        """
        operator = app.fncName()
        if app.isAssignmentApp():
            self.assignment(app)
            return self.types.get(app.args[1])
        if operator == "<conditional>":
            self.truthExpression(app.args[1])
            previous = self.narrowings
            try:
                positive = self.refinement(app.args[1], True)
                negative = self.refinement(app.args[1], False)
                self.narrowings = {**previous, **positive}
                left = self.expression(app.args[0])
                self.narrowings = {**previous, **negative}
                right = self.expression(app.args[2])
                return self.merge(left, right, app)
            finally:
                self.narrowings = previous
        if operator == ".":
            assert isinstance(app.args[1], RefVar), "属性名には名前参照が必要です"
            binding = self.qualifiedBinding(app)
            if binding is not None:
                if binding.kind == "variable":
                    variable = binding.variable
                    return variable.type if variable.type is not None else variable.importedFrom.type if variable.importedFrom is not None else None
                if binding.kind == "constant":
                    return binding.type
                if binding.kind == "function":
                    return PythonStaticType("Callable", function=binding.definition)
                if binding.kind == "class":
                    return PythonStaticType("type", [_PythonTypeAlternative2(kind="object", classId=binding.definition.id)])
                return errorType if binding.kind == "error" else PythonStaticType("module")
            receiver = self.expression(app.args[0])
            if isinstance(receiver, PythonStaticType) and receiver.name == "Union":
                return self.unionOperation(app, app.args[0], receiver)
            owner = self.valueOwner(receiver)
            if owner is not None and owner.array is not None and app.args[1].name in {"size", "ndim", "itemsize"}:
                self.arrayOperations[app] = PythonArrayOperation(kind=app.args[1].name, owner=owner)
                return intType
            if owner is not None and owner.array is not None and app.args[1].name == "shape":
                self.arrayOperations[app] = PythonArrayOperation(kind="shape", owner=owner)
                return self.containerType("tuple", intType)
            if owner is not None:
                function = self.methodDefinition(owner, app.args[1].name)
                if function is not None:
                    type = PythonStaticType("Callable", function=function)
                    type.bound = True
                    return type
            field = self.field(app)
            return field.type if field is not None else None
        if operator == indexOpr:
            return self.arrayItem(app)
        if operator == "<generator>":
            return self.comprehension(app)
        if operator == ":":
            values = [self.expression(item) for item in app.args]
            return PythonStaticType("tuple", values) if all(item is not None for item in values) else None
        if operator == "<slice>":
            for item in app.args:
                type = self.expression(item)
                if type is not None and type.kind != "none":
                    self.requireNumeric(type, item, True)
            return PythonStaticType("slice")
        if operator == "<lambda>":
            assert isinstance(app.args[0], App), "lambdaの仮引数は一覧で保持します"
            variables: dict[str, PythonVariable] = self.localVariables.setdefault(app, {})
            self.expressionScopes.append(variables)
            try:
                parameters = []
                for parameter in app.args[0].args:
                    assert isinstance(parameter, (RefVar, KeywordArgument)), "lambdaの仮引数には名前が必要です"
                    ref = self.bindingReference(parameter, parameter.name)
                    default = self.expression(parameter.value) if isinstance(parameter, KeywordArgument) else None
                    self.bindExpressionTarget(ref, default, variables)
                    parameters.append(variables[ref.name].type or PythonStaticType("?"))
                result = self.expression(app.args[1])
                return PythonStaticType("Callable", [PythonStaticType("parameters", parameters), result or PythonStaticType("?")])
            finally:
                self.expressionScopes.pop()
        if operator in {"{}", "<set>"}:
            if not app.args:
                cached = self.types.get(app)
                if isinstance(cached, PythonStaticType) and cached.name == ("dict" if operator == "{}" else "set"):
                    return cached
            key = None
            value = None
            for item in app.args:
                if isinstance(item, App) and item.fncName() == "**":
                    type = self.expression(item.args[0])
                    if isinstance(type, PythonStaticType) and type.name == "dict" and len(type.typeArguments) == 2:
                        key = self.merge(key, type.typeArguments[0], item)
                        value = self.merge(value, type.typeArguments[1], item)
                    continue
                type = self.expression(item)
                if isinstance(item, App) and item.fncName() == "<generator>":
                    type = self.elementType(type)
                if operator == "{}" and isinstance(type, PythonStaticType) and type.name == "tuple" and len(type.typeArguments) == 2:
                    key = self.merge(key, type.typeArguments[0], item)
                    value = self.merge(value, type.typeArguments[1], item)
                else:
                    key = self.merge(key, type, item)
            return PythonStaticType("dict", [key, value]) if operator == "{}" and key is not None and value is not None else PythonStaticType("dict") if operator == "{}" else PythonStaticType("set", [key] if key is not None else [])
        if len(app.args) == 1 and operator in {"*", "**"}:
            return self.expression(app.args[0])
        if operator in {"[]", ","}:
            element = None
            types = []
            for item in app.args:
                type = self.expression(item)
                if isinstance(item, App) and item.fncName() in {"<generator>", "*"}:
                    type = self.elementType(type)
                if type is not None:
                    types.append(type)
                element = self.merge(element, type, item)
            if operator == "," and len(types) == len(app.args):
                return PythonStaticType("tuple", types)
            return self.containerType("list" if operator == "[]" else "tuple", element, app)
        if operator == 'f"':
            return self.formatted(app)
        if operator in {"not", "and", "or", "<compare>"}:
            result = None
            previous = self.narrowings
            try:
                for index, argument in enumerate(app.args):
                    type = self.expression(argument)
                    if operator == "or" and index < len(app.args) - 1 and isinstance(type, PythonStaticType) and type.name == "Union":
                        values = [item for item in type.typeArguments if item.kind != "none"]
                        type = self.unionType(values) if values else None
                    result = self.merge(result, type, argument)
                    if operator in {"and", "or"}:
                        self.narrowings = {**self.narrowings, **self.refinement(argument, operator == "and")}
                return result if operator in {"and", "or"} else intType
            finally:
                self.narrowings = previous
        if operator in {"+", "-", "*", "/", "//", "%", "**", "~", "&", "|", "^", "<<", ">>"}:
            types = [self.expression(argument) for argument in app.args]
            for argument, type in zip(app.args, types):
                if isinstance(type, PythonStaticType) and type.name == "Union":
                    return self.unionOperation(app, argument, type)
            if operator == "+" and len(types) == 2 and all(type is not None and type.kind == "str" for type in types):
                return strType
            if len(types) == 2:
                if operator in {"|", "&", "^", "-"} and all(isinstance(type, PythonStaticType) and type.name in {"set", "frozenset"} for type in types):
                    return self.merge(types[0], types[1], app)
                if operator == "|" and all(isinstance(type, PythonStaticType) and type.name == "dict" for type in types):
                    return self.merge(types[0], types[1], app)
                if operator == "*" and types[0] is not None and types[0].kind == "str":
                    self.requireNumeric(types[1], app.args[1], True)
                    return strType
                if operator == "+" and all(type is not None and self.elementType(type) is not None for type in types):
                    return self.merge(types[0], types[1], app)
                method = {"/": "__truediv__", "+": "__add__", "-": "__sub__", "*": "__mul__"}.get(operator)
                if method is not None and types[0] is not None and types[0].kind == "object":
                    owner = self.moduleLoader.classById[types[0].classId]
                    definition = self.methodDefinition(owner, method)
                    if definition is not None:
                        return self.userArguments(app, [app.args[1]], definition, 1)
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
        式とクラス・関数・メソッドの値を解析して型を記録する。
        :param term: 解析または整形する式。
        :param text: 処理する元の文字列。
        :return: 式の推論型。未定の場合はNone。
        """
        if term in self.narrowings:
            return self.remember(term, self.narrowings[term])
        key = self.referenceKey(term)
        if key in self.narrowings:
            return self.remember(term, self.narrowings[key])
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
                    type = self.narrowings.get(variable, variable.type)
                    if variable.importedFrom is not None and variable.importedFrom.type is not None:
                        self.update(variable, variable.importedFrom.type, term)
                        type = self.narrowings.get(variable, variable.type)
                elif binding.kind == "constant":
                    type = binding.type
                elif binding.kind == "class":
                    name = binding.definition.name
                    value = {"int": intType, "float": floatType, "str": strType, "bool": intType}.get(name)
                    type = PythonStaticType("type", [value or _PythonTypeAlternative2(kind="object", classId=binding.definition.id)])
                elif binding.kind == "function":
                    type = PythonStaticType("Callable", function=binding.definition)
                elif binding.kind == "module":
                    type = PythonStaticType("module")
                else:
                    type = errorType if binding.kind == "error" else self.fail(term, "この名前は値として使用できません")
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
            operation = self.assignmentTerm(app, app.fncName()[:-1], [target, right])
            type = self.operation(operation)
        if target in self.invalidDeclarations:
            return
        self.invalidateNarrowing(target)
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
            self.assignmentType(variable, type)
            self.remember(target, self.narrowings.get(variable, variable.type))
        elif isinstance(target, App) and target.fncName() in {",", "[]", "*"}:
            self.updateTarget(target, type, app)
        elif isinstance(target, App) and target.fncName() == indexOpr:
            container = self.expression(target.args[0])
            if isinstance(container, PythonStaticType) and container.name == "Union":
                self.unionOperation(app, target.args[0], container)
                return
            if isinstance(container, PythonStaticType) and container.name == "dict":
                key = self.expression(target.args[1])
                if key is not None and type is not None:
                    values = container.typeArguments
                    merged = [self.merge(values[0], key, app), self.merge(values[1], type, app)] if len(values) == 2 else [key, type]
                    if len(values) != 2 or any(not sameType(a, b) for a, b in zip(values, merged)):
                        container.typeArguments = merged
                        self.changed = True
                return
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
                    if isinstance(right, Str):
                        definition.literalValues = {right.text}
                    owner.fields.append(definition)
                    self.changed = True
                elif definition is not None:
                    declaration = owner.fieldDeclarations.get(member)
                    if isinstance(declaration, TypedDeclarationStatement):
                        self.compatible(type, definition.type, right)
                    else:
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
            if isinstance(statement, ReturnStatement) or statement.keyword in {"raise", "break", "continue"}:
                return False
            if isinstance(statement, CallStatement):
                type = self.types.get(statement.app)
                if isinstance(type, PythonStaticType) and type.name in {"NoReturn", "Never"}:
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
            if statement.name in self.typeAliases:
                return
            if statement.target is not None:
                if statement.value is not None:
                    self.compatible(self.expression(statement.value), self.annotationType(statement.annotation), statement)
                    self.assignment(self.assignmentTerm(statement, "=", [statement.target, statement.value]))
                return
            variable = (self.scope.variables if self.scope is not None and statement.name not in self.scope.globalNames else self.globals).get(statement.name)
            if statement.value is not None and variable is not None:
                type = self.expression(statement.value)
                self.compatible(type, variable.type, statement.value)
                self.invalidateNarrowing(self.bindingReference(statement, statement.name))
                self.assignmentType(variable, type)
        elif isinstance(statement, CallStatement):
            if isinstance(statement.app, App) and statement.app.fncName() == "=" and isinstance(statement.app.args[0], RefVar) and statement.app.args[0].name in self.typeAliases:
                return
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
            previous = self.narrowings
            positive = self.refinement(statement.condition, True)
            negative = self.refinement(statement.condition, False)
            paths = []
            self.narrowings = {**previous, **positive}
            self.block(statement.ifBlock, True)
            if self.fallsThrough(statement.ifBlock):
                paths.append(self.narrowings)
            self.narrowings = {**previous, **negative}
            alternative = statement.elseIf or statement.elseBlock
            if statement.elseIf is not None:
                self.statement(statement.elseIf)
            elif statement.elseBlock is not None:
                self.block(statement.elseBlock, True)
            if alternative is None or self.fallsThrough(BlockStatement([alternative]) if isinstance(alternative, IfStatement) else alternative):
                paths.append(self.narrowings)
            self.narrowings = previous
            if paths:
                joined = {}
                for key in paths[0]:
                    values = []
                    common = True
                    for path in paths:
                        if key not in path:
                            common = False
                            break
                        values.append(path[key])
                    if common:
                        joined[key] = self.unionType(values)
                self.narrowings = joined
        elif isinstance(statement, WhileStatement):
            self.truthExpression(statement.condition)
            previous = self.narrowings
            self.narrowings = {**previous, **self.refinement(statement.condition, True)}
            self.block(statement.block)
            self.narrowings = previous
            self.invalidateAssignments(statement.block)
        elif isinstance(statement, ForStatement):
            element = self.elementType(self.expression(statement.list))
            previous = self.narrowings
            self.updateTarget(statement.initializer, element, statement)
            self.block(statement.block)
            self.narrowings = previous
            if isinstance(statement.initializer, Variable):
                self.invalidateNarrowing(self.bindingReference(statement.initializer, statement.initializer.name))
            else:
                self.invalidateNarrowing(statement.initializer)
            self.invalidateAssignments(statement.block)
        elif statement.keyword in {"try", "except", "finally", "else", "raise", "assert", "del"}:
            if statement.keyword == "except" and statement.bindingName is not None and statement.terms:
                ref = self.bindingReference(statement, statement.bindingName)
                self.updateTarget(ref, self.annotationValue(statement.terms[0]), statement)
            for term in statement.terms:
                self.expression(term)
            for body in statement.blocks:
                self.block(body)
            if statement.keyword == "assert" and statement.terms:
                self.narrowings = {**self.narrowings, **self.refinement(statement.terms[0], True)}
        elif statement.keyword not in {"pass", "break", "continue"}:
            self.fail(statement, "未対応の文です")
        for clause in statement.clauses:
            self.statement(clause)

    def block(self, block: BlockStatement, preserve: bool = False) -> None:
        """
        ブロック内の文を順に解析する。先行文の意味エラーでも後続文の解析を続ける。
        :param block: 対象の文列。
        :param preserve: Trueならブロック末尾の経路型を呼出し元へ渡す。
        """
        previous = self.narrowings
        try:
            for statement in block.statements:
                self.statement(statement)
        finally:
            if not preserve:
                self.narrowings = previous

    def infer(self, limit: int) -> None:
        """
        モジュールと全関数へ型を伝播する。import全体の収束判定はresolveが行う。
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

    def typeKey(self, type: PythonType | None, seen: set[PythonStaticType] | None = None) -> tuple[object, ...]:
        """型の実体生成やUnionの並び順に依存しない比較用の値を作る。

        クラスは統合先のIDで比較する。循環する複合型は再展開しない。

        :param type: 比較する型。Noneは推論未定。
        :param seen: 現在展開中の複合型。
        :return: 推論の前後で値として比較できる型の表現。
        """
        if type is None:
            return ("unknown",)
        if type.kind == "object":
            return ("object", self.canonicalOwner(self.moduleLoader.classById[type.classId]).id)
        if isinstance(type, PythonStaticType):
            active = set() if seen is None else seen
            if type in active:
                return ("recursive", type.name)
            active.add(type)
            try:
                arguments = [self.typeKey(item, active) for item in type.typeArguments]
                values = frozenset(arguments) if type.name == "Union" else tuple(arguments)
                return ("static", type.name, type.function, type.bound, values)
            finally:
                active.remove(type)
        return (type.kind,)

    def inferenceState(self) -> tuple[object, ...]:
        """import全体で保持する型と式の記録を、収束判定用の値へまとめる。

        一時的な引数検査の変更フラグではなく、実際に保持された推論結果を比較する。

        :return: モジュール・変数・関数・式・クラスの型状態。
        """
        state = []
        for resolver in self.moduleLoader.resolvers:
            state.append(("module", resolver.module))
            groups = [resolver.globals, *[fn.variables for fn in resolver.functions.values()], *resolver.localVariables.values()]
            for variables in groups:
                for variable in variables.values():
                    state.append((variable, self.typeKey(variable.type)))
            for fn in resolver.functions.values():
                state.append((fn, self.typeKey(fn.type)))
            for term, type in resolver.types.items():
                state.append((term, self.typeKey(type)))
        for owner in self.api.classes:
            state.append((owner.id, self.canonicalOwner(owner).id, self.typeKey(owner.elementType), self.typeKey(owner.future)))
            if owner.array is not None:
                state.append((owner.id, "array", self.typeKey(owner.array.elementType)))
            for field in owner.fields:
                state.append((owner.id, field.name, self.typeKey(field.type)))
        return tuple(state)

    def resolve(self) -> PythonAnalysis:
        """
        宣言収集後、保持する型状態が安定するまで推論し、診断とスロット配置を行う。
        :return: 解析状態をまとめたPythonAnalysis。
        """
        self.prepare()
        resolvers = self.moduleLoader.resolvers
        limit = max(32, 4 * sum(len(resolver.globals) + len(resolver.functions) + 1 for resolver in resolvers))
        for iteration in range(limit):
            previous = self.inferenceState()
            for resolver in resolvers:
                resolver.infer(1)
            if self.inferenceState() == previous:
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
