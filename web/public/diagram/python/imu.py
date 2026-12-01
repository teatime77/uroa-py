def showIMU():
    val = imu.get_value()
    print(f"acc.y = {val.acc.y}")

imu = IMU()

while True:
    showIMU()
    sleep(1.0)
