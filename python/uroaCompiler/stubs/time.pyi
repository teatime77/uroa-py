"""自作Python専用のtime宣言。CPythonは自身のtimeモジュールを使用する。"""

def time() -> float:
    """エポックからの時刻を取得する。

    :return: 秒単位の時刻。
    """
    ...

def monotonic() -> float:
    """単調増加時計の値を取得する。

    :return: 秒単位の値。差分の計測に使う。
    """
    ...

def perf_counter() -> float:
    """処理時間の計測用時計を取得する。

    :return: 秒単位の値。差分の計測に使う。
    """
    ...

def sleep(seconds: float) -> None:
    """指定した秒数だけ実行を待機する。

    :param seconds: 待機する非負の秒数。
    """
    ...
