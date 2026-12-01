def showIMU():
    val = imu.get_value()
    print(f"acc.y = {val.acc.y}")

    dsp.set_cursor(0, 0)
    dsp.print(f"acc.y = {val.acc.y}")
    dsp.display()

imu = IMU()
dsp = Display()

while True:
    showIMU()
    sleep(1.0)
