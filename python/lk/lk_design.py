"""FormalのLK証明器のクラス・インターフェース設計案。

既存のTerm、App、RefVarを論理式と項に共用する。Formula等の別の式クラスは作らない。
既存の字句解析・構文解析・名前解決・型推論を利用する。
命題論理を先に実装し、量化子と変数だけを項とする述語論理を後から追加する。
本ファイルは宣言のみであり、メソッド本体の ``...`` は未実装を表す。
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Literal, Mapping, Sequence, TypeAlias

from .syntax import App, RefVar, Term
from .semantic import PythonAnalysis, PythonBinding, PythonType


LKRule: TypeAlias = Literal[
    'axiom', 'trueL', 'trueR', 'falseL', 'falseR',
    'notL', 'notR', 'andL', 'andR', 'orL', 'orR',
    'forallL', 'forallR', 'existsL', 'existsR',
]
LKStatus: TypeAlias = Literal['PROVED', 'DISPROVED', 'UNKNOWN']


@dataclass(frozen=True)
class Sequent:
    """LKのシークエント（左辺は連言、右辺は選言）。

    格納には順序付きのtupleを用いるが、論理的には集合として扱う。
    交換・縮約は暗黙に扱い、式の構造的等価性によって比較する。
    空の左辺はTrue、空の右辺はFalseに相当する。
    格納されたTermは変更せず、parentも設定し直さない。

    :ivar left: 前提となる論理式の列。
    :ivar right: 結論となる論理式の列。
    """

    left: tuple[Term, ...]
    right: tuple[Term, ...]

    def toString(self) -> str:
        """Python形式の論理式を使ってシークエントを表示する。

        :returns: 左辺と右辺を⊢で区切った文字列。
        """
        ...


@dataclass(frozen=True)
class Proof:
    """一つのLK推論規則の適用を表す証明木のノード。

    :ivar rule: 適用した推論規則。
    :ivar conclusion: 推論規則の下段。
    :ivar principal: 下段の左辺または右辺での主論理式の添字。公理ではNone。
    :ivar premises: 上段の証明木。公理等では空。
    :ivar term: 量化規則で代入する項。初期の述語論理ではRefVarに限定する。
    """

    rule: LKRule
    conclusion: Sequent
    principal: int | None = None
    premises: tuple[Proof, ...] = ()
    term: RefVar | None = None


class LKContext:
    """既存の意味解析結果と証明中に生成した式の情報を管理する。

    ソースの構文木およびPythonAnalysisは変更しない。
    既存の束縛情報から宣言の同一性を識別する。新しい変数にも一意のIDを与える。
    量化子を導入する段階では束縛変数のIDと型を管理する。
    証明探索側が登録した情報を無条件に信頼せず、検査時に型とスコープを確認する。

    :ivar analysis: 既存の名前解決・型推論の結果。
    :ivar references: 証明用に参照を補った束縛表。
    :ivar types: 証明用に生成した式を含む型情報。
    :ivar symbolIds: 参照ノードから宣言の一意なIDへの対応。
    :ivar nextSymbolId: 新規変数に割り当てる次のID。
    """

    analysis: PythonAnalysis
    references: dict[RefVar, PythonBinding]
    types: dict[Term, PythonType]
    symbolIds: dict[RefVar, int]
    nextSymbolId: int

    def __init__(self, analysis: PythonAnalysis) -> None:
        """意味解析結果から証明用の情報を準備する。

        :param analysis: 診断のない解析結果。
        :raises ValueError: 解析結果に診断がある場合。
        """
        ...

    def prepareFormula(self, term: Term) -> Term:
        """解析済み条件式をLKで扱える既存Termの形式に整える。

        CPython AST経路の式は必要に応じてApp、RefVar等に整える。
        bool型の論理演算だけを受理し、bool同士の==は同値として展開する。
        副作用・例外・非停止の可能性を型だけで安全と判定しない。
        同一状態での純粋な論理式として扱えるものに限定する。

        :param term: 解析済み条件式。
        :returns: 証明用に整えたTerm。元の式は変更しない。
        :raises ValueError: 未対応の構文、型、または安全性の条件を満たさない式。
        """
        ...

    def typeOf(self, term: Term) -> PythonType:
        """既存の型推論結果または証明中に確定した型を取得する。

        :param term: 型を調べる項または論理式。
        :returns: 対象の型。
        :raises ValueError: 型が確定していない場合。
        """
        ...

    def equalTerm(self, left: Term, right: Term) -> bool:
        """項または論理式の構造的な同一性を判定する。

        変数名やオブジェクトの同一性だけでは比較しない。
        宣言のIDを比較し、量化子では束縛変数の名前の違いを無視する（α同値）。
        論理的に同値なだけの別の構造を同一とみなさない。

        :param left: 比較対象の式。
        :param right: 比較対象の式。
        :returns: 構造的に同一ならTrue。
        """
        ...

    def equalSequent(self, left: Sequent, right: Sequent) -> bool:
        """左右それぞれを論理式の集合として比較する。

        :param left: 比較対象のシークエント。
        :param right: 比較対象のシークエント。
        :returns: 交換・縮約を除いて同一ならTrue。
        """
        ...

    def freeVariables(self, term: Term) -> set[int]:
        """論理式または項に含まれる自由変数の宣言IDを求める。

        :param term: 走査対象の式。
        :returns: 自由変数のIDの集合。
        """
        ...

    def newVariable(self, type: PythonType, name: str = 'a') -> RefVar:
        """量化規則で使用する型付きの新しい論理変数を生成する。

        :param type: 新しい変数の型。
        :param name: 表示名の候補。一意性はIDによって保証する。
        :returns: 一意の宣言IDを持つRefVar。
        """
        ...

    def substitute(self, term: Term, variable: RefVar, value: Term) -> Term:
        """自由な変数参照を指定した項で置換する。

        変数捕獲を回避し、置換後の型と束縛情報を保持する。
        元の構文木は変更しない。

        :param term: 置換対象の式。
        :param variable: 置換する変数。
        :param value: 代入する項。
        :returns: 置換結果のTerm。
        :raises ValueError: 代入する項の型が一致しない場合。
        """
        ...


class LK:
    """カットなしLKの推論規則と独立した証明検査器。

    自動証明器・GUI・AIに依存しない。未証明の補題を公理として認めない。
    推論規則の実装を信頼基盤とし、適用条件と上下段の関係を厳密に検査する。

    :ivar context: 信頼する入力の型・束縛情報と式の操作。
    """

    context: LKContext

    def __init__(self, context: LKContext) -> None:
        """証明検査器を初期化する。

        :param context: 証明対象の論理式を管理するコンテキスト。
        """
        ...

    def applicable(self, sequent: Sequent, rule: LKRule,
                   principal: int | None = None,
                   term: RefVar | None = None) -> bool:
        """規則の適用条件を検査する。

        量化規則では型、固有変数条件、束縛とスコープを検査する。
        forallL・existsRで新しいパラメータを使う場合は非空ソートを前提とする。

        :param sequent: 規則の下段。
        :param rule: 適用する規則。
        :param principal: 規則の対象側における主論理式の添字。
        :param term: 量化規則で代入する変数。
        :returns: 適用可能ならTrue。
        """
        ...

    def applyRule(self, sequent: Sequent, rule: LKRule,
                  principal: int | None = None,
                  term: RefVar | None = None) -> tuple[Sequent, ...]:
        """推論規則を逆向きに適用し、上段の部分課題を生成する。

        axiom・trueR・falseLは空の部分課題列を返す。
        forallL・existsRは反復具体化のため元の量化式を保持する規則とする。
        いずれの規則も元のTermを変更しない。

        :param sequent: 規則の下段。
        :param rule: 適用する規則。
        :param principal: 規則の対象側における主論理式の添字。
        :param term: 量化規則で代入する変数。
        :returns: 生成された上段のシークエントの列。
        :raises ValueError: 規則の適用条件を満たさない場合。
        """
        ...

    def checkRule(self, proof: Proof) -> bool:
        """証明木の一ノードの正しさを検査する。

        規則名、主論理式、型、固有変数条件、上段の個数と内容を照合する。

        :param proof: 検査対象の証明ノード。
        :returns: ノードの推論が正しければTrue。
        """
        ...

    def checkProof(self, proof: Proof, goal: Sequent) -> bool:
        """指定された目標に対する証明木全体を検査する。

        入力の目標との一致、全規則、全葉の閉鎖、変数のスコープを検査する。
        循環する証明木や不正な証明データは拒否する。

        :param proof: 自動証明器等が生成した証明木。
        :param goal: 信頼する入力として指定した証明課題。
        :returns: 正しい有限の証明ならTrue。
        """
        ...


@dataclass(frozen=True)
class ProofResult:
    """自動証明の結果。

    :ivar status: PROVEDは検査済み、DISPROVEDは確認済み反例あり、UNKNOWNは未証明。
    :ivar proof: 検査済みの証明木。PROVED以外ではNone。
    :ivar counterexample: 命題論理の反例。原子式の参照と真偽値の列。反例なしならNone。
    :ivar reason: 探索打切り・未対応等の説明。必要な場合だけ設定する。
    """

    status: LKStatus
    proof: Proof | None = None
    counterexample: tuple[tuple[Term, bool], ...] | None = None
    reason: str | None = None


class LKProver:
    """LKの推論規則を逆向きに適用する自動証明器。

    命題論理では非分岐規則を優先し、すべての枝を閉じる。
    量化子導入後は変数の選択と反復具体化を上限付きで探索する。
    探索失敗を反証とみなさない。成功時はLK.checkProofで再検査する。

    :ivar lk: 推論規則の適用と証明検査を行うLK。
    :ivar maxNodes: 探索ノード数の上限。Noneなら制限なし。
    :ivar maxInstantiations: 一探索枝の量化子具体化回数の上限。
    """

    lk: LK
    maxNodes: int | None
    maxInstantiations: int

    def __init__(self, lk: LK, maxNodes: int | None = None,
                 maxInstantiations: int = 100) -> None:
        """探索条件を設定する。

        :param lk: 共通の推論規則・証明検査器。
        :param maxNodes: 探索ノード数の上限。Noneなら制限なし。
        :param maxInstantiations: 一探索枝の量化子具体化回数の上限（仮の既定値）。
        """
        ...

    def selectRules(self, goal: Sequent) -> Sequence[tuple[LKRule, int | None]]:
        """適用候補を優先順位順に列挙する。

        公理、非分岐規則、固有変数を導入する規則、分岐規則、具体化規則を優先する。
        量化規則の変数候補は別途選択する。

        :param goal: 現在の証明課題。
        :returns: 推論規則名と主論理式の添字の組の列。
        """
        ...

    def candidateTerms(self, goal: Sequent, rule: LKRule,
                       principal: int) -> Sequence[RefVar]:
        """量化規則の代入候補となる型付き変数を列挙する。

        forallR・existsLでは新しい固有変数を、forallL・existsRでは適切な既存変数等を選ぶ。
        :param goal: 現在の証明課題。
        :param rule: 適用する量化規則。
        :param principal: 主論理式の添字。
        :returns: 探索する代入候補の列。
        """
        ...

    def prove(self, goal: Sequent) -> ProofResult:
        """シークエントを自動証明する。

        命題論理の開いた原子式の枝から反例を作る場合は、元の課題に対して確認する。
        述語論理の探索上限到達はUNKNOWNとする。

        :param goal: 証明したいシークエント。
        :returns: 検査済み証明、確認済み反例、または未証明の結果。
        """
        ...
