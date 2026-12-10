"""自作Python専用のmath宣言。ModuleLoaderが読む機能だけを列挙する。"""

pi: float
e: float
tau: float

def sin(x: float) -> float:
    """角度の正弦を求める。

    :param x: ラジアン単位の角度。
    :return: 正弦の値。
    """
    ...

def cos(x: float) -> float:
    """角度の余弦を求める。

    :param x: ラジアン単位の角度。
    :return: 余弦の値。
    """
    ...

def tan(x: float) -> float:
    """角度の正接を求める。

    :param x: ラジアン単位の角度。
    :return: 正接の値。
    """
    ...

def sqrt(x: float) -> float:
    """平方根を求める。

    :param x: 対象の非負の数。
    :return: 平方根。
    """
    ...

def exp(x: float) -> float:
    """自然対数の底を使う指数関数を求める。

    :param x: 指数。
    :return: 指数関数の値。
    """
    ...

def log(x: float) -> float:
    """自然対数を求める。

    :param x: 対象の正の数。
    :return: 自然対数。
    """
    ...

def tanh(x: float) -> float:
    """双曲線正接を求める。

    :param x: 引数。
    :return: 双曲線正接の値。
    """
    ...

def floor(x: float) -> int:
    """値以下の最大の整数を求める。

    :param x: 切り下げる値。
    :return: 切り下げた整数。
    """
    ...

def ceil(x: float) -> int:
    """値以上の最小の整数を求める。

    :param x: 切り上げる値。
    :return: 切り上げた整数。
    """
    ...

def isfinite(x: float) -> bool:
    """有限値かを判定する。

    :param x: 検査する値。
    :return: 有限値ならTrue。
    """
    ...
