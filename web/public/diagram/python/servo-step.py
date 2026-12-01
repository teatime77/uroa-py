# PythonBlockで実行する。Servoとsleepはimportなしで使う。
# CH0・CH1・CH2を角度モード（mode=0）で動かす。
# 現行ファームウェアの角度範囲60〜120度を、10度ずつ2秒間隔で1回進める。
# 3個へ同じ角度を順に指令するため、厳密な同時更新ではない。
# enable()は一度90度で有効化し、その後ループで最小角を指令する。
# 最大角で2秒待って終了する。終了後も角度を保持し、全体Stopで出力を停止する。
def cycle():
    angle = 0.0
    while angle < 2.0 * PI:
        deg = 90.0 + 80.0 * sin(angle)
        servo0.set_angle(deg)
        servo1.set_angle(deg)
        servo2.set_angle(deg)
        servo3.set_angle(deg)
        sleep(interval)
        angle += angle_step

PI = 3.14159265359
angle_step = (2.0 * PI) / 100.0
interval = 0.01

servo0 = Servo(0, 0)
servo1 = Servo(1, 0)
servo2 = Servo(2, 0)
servo3 = Servo(3, 0)

servo0.enable()
servo1.enable()
servo2.enable()
servo3.enable()

cycle()
cycle()
cycle()
