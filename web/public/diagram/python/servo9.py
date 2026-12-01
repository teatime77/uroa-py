# PythonBlockで実行する。Servoとsleepはimportなしで使う。
# CH0・CH1・CH2を角度モード（mode=0）で動かす。
# 現行ファームウェアの角度範囲60〜120度を、10度ずつ2秒間隔で1回進める。
# 3個へ同じ角度を順に指令するため、厳密な同時更新ではない。
# enable()は一度90度で有効化し、その後ループで最小角を指令する。
# 最大角で2秒待って終了する。終了後も角度を保持し、全体Stopで出力を停止する。
def cycle():
    angle = 0.0
    while angle < 2.0 * PI:
        deg = 90.0 + 10.0 * sin(angle)

        LAnkle.set_angle(deg)
        LKnee.set_angle(deg)
        LHip.set_angle(deg)
        LHipYaw.set_angle(deg)

        RAnkle.set_angle(deg)
        RKnee.set_angle(deg)
        RHip.set_angle(deg)
        RHipYaw.set_angle(deg)

        Body.set_angle(deg)

        sleep(interval)
        angle += angle_step

PI = 3.14159265359
angle_step = (2.0 * PI) / 100.0
interval = 0.01

RAnkle = Servo(0, 0)
RKnee = Servo(2, 0)
RHip = Servo(4, 0)
RHipYaw = Servo(6, 0)

LAnkle = Servo(8, 0)
LKnee = Servo(10, 0)
LHip = Servo(12, 0)
LHipYaw = Servo(14, 0)

Body = Servo(15, 0)

LAnkle.enable()
LKnee.enable()
LHip.enable()
LHipYaw.enable()

RAnkle.enable()
RKnee.enable()
RHip.enable()
RHipYaw.enable()

Body.enable()

cycle()
print(f"time {time()}")
cycle()
print(f"time {time()}")
cycle()
print(f"time {time()}")
cycle()
print(f"time {time()}")
cycle()
print(f"time {time()}")
