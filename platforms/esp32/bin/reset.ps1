<#
.SYNOPSIS
ESP32のシリアルポートをリセットし、切断時の自動再接続付きで出力を表示する。
.DESCRIPTION
ESP32-S3内蔵のUSB Serial/JTAG向けに、Windowsのusbser.sysでRTS変更が反映されるよう
RTS設定直後にDTR=Falseを再送してソフトリセットを行う。
物理RSTボタンやUSB抜き差しで切断された場合はポートの再出現を待機して自動再接続する。
監視中は r キーで再リセット、Ctrl+Cで終了できる。
.PARAMETER Port
接続先のポート名（例: COM6）。省略時は接続中のESP32ポートを自動検出する。
.PARAMETER BaudRate
シリアル通信速度。既定値は115200。
.PARAMETER NoReset
初回接続時の自動リセットを行わずに監視を開始する。
.EXAMPLE
D:\usr\prj\uroa-py\platforms\esp32\bin\reset.ps1
.EXAMPLE
D:\usr\prj\uroa-py\platforms\esp32\bin\reset.ps1 -Port COM6
.EXAMPLE
D:\usr\prj\uroa-py\platforms\esp32\bin\reset.ps1 -Port COM6 -NoReset
#>
[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()]
    [string]$Port,

    [ValidateRange(300, 3000000)]
    [int]$BaudRate = 115200,

    [switch]$NoReset
)

$ErrorActionPreference = 'Stop'

try {
    # PlatformIOの仮想環境に含まれるPython（pyserial同梱）を優先して使用する。
    $pythonPath = Join-Path $env:USERPROFILE '.platformio\penv\Scripts\python.exe'
    if (-not (Test-Path -LiteralPath $pythonPath -PathType Leaf)) {
        $pioCommand = Get-Command pio, platformio -CommandType Application -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($null -ne $pioCommand) {
            $candidate = Join-Path (Split-Path -Path $pioCommand.Source -Parent) 'python.exe'
            if (Test-Path -LiteralPath $candidate -PathType Leaf) {
                $pythonPath = $candidate
            }
        }
    }
    if (-not (Test-Path -LiteralPath $pythonPath -PathType Leaf)) {
        throw 'PlatformIO Python not found. Install PlatformIO extension or add pio to PATH.'
    }

    $targetPort = if ($PSBoundParameters.ContainsKey('Port')) { $Port } else { 'auto' }
    $resetOnFirstConnect = if ($NoReset) { '0' } else { '1' }

    # PowerShell 5.1の引数エスケープ問題を避けるため、Pythonコード内ではシングルクォートのみを使用する。
    $pythonScript = @'
import codecs
import msvcrt
import sys
import time
import serial
from serial.tools import list_ports

ESPRESSIF_VID = 0x303A
UART_BRIDGE_VIDS = (0x303A, 0x10C4, 0x1A86, 0x0403)

if hasattr(sys.stdout, 'reconfigure'):
    sys.stdout.reconfigure(errors='replace')

requested_port = '' if sys.argv[1].lower() == 'auto' else sys.argv[1]
baudrate = int(sys.argv[2])
reset_on_first_connect = sys.argv[3] == '1'
poll_interval = 0.05


def find_port(preferred):
    ports = list(list_ports.comports())
    if requested_port:
        for info in ports:
            if info.device.upper() == requested_port.upper():
                return info.device, None
        return None, None
    if preferred:
        for info in ports:
            if info.device.upper() == preferred.upper():
                return info.device, None
    espressif_ports = [p.device for p in ports if p.vid == ESPRESSIF_VID]
    if len(espressif_ports) == 1:
        return espressif_ports[0], None
    if len(espressif_ports) > 1:
        return None, espressif_ports
    known_ports = [p.device for p in ports if p.vid in UART_BRIDGE_VIDS]
    if len(known_ports) == 1:
        return known_ports[0], None
    if len(known_ports) > 1:
        return None, known_ports
    if len(ports) == 1:
        return ports[0].device, None
    if len(ports) > 1:
        return None, [p.device for p in ports]
    return None, None


def pulse_reset(ser):
    ser.rts = True
    ser.dtr = False
    time.sleep(0.2)
    ser.rts = False
    ser.dtr = False


def read_key():
    if not sys.stdin.isatty():
        return None
    if not msvcrt.kbhit():
        return None
    ch = msvcrt.getwch()
    if ch in ('\x00', '\xe0'):
        if msvcrt.kbhit():
            msvcrt.getwch()
        return None
    return ch


def wait_for_port(preferred, waiting_message):
    announced = False
    while True:
        key = read_key()
        if key == '\x03':
            raise KeyboardInterrupt
        device, multiple = find_port(preferred)
        if multiple:
            joined = ', '.join(multiple)
            sys.stderr.write('Multiple ports found (' + joined + '). Specify -Port.\n')
            sys.exit(1)
        if device:
            return device, announced
        if not announced:
            print(waiting_message, flush=True)
            announced = True
        time.sleep(poll_interval)


preferred_port = requested_port
first_connect = True

try:
    while True:
        label = preferred_port if preferred_port else 'ESP32 serial port'
        wait_msg = '--- waiting for ' + label + ' (Ctrl+C to quit) ---'
        port_name, waited = wait_for_port(preferred_port, wait_msg)
        preferred_port = port_name
        ser = serial.Serial()
        ser.port = port_name
        ser.baudrate = baudrate
        ser.timeout = poll_interval
        ser.dtr = False
        ser.rts = False
        try:
            ser.open()
        except (serial.SerialException, OSError):
            time.sleep(poll_interval)
            continue

        decoder = codecs.getincrementaldecoder('utf-8')('replace')
        try:
            should_reset = first_connect and reset_on_first_connect and (not waited)
            first_connect = False
            if should_reset:
                pulse_reset(ser)
                print('--- connected ' + port_name + ' (' + str(baudrate) + ' bps), reset sent [r: reset, Ctrl+C: quit] ---', flush=True)
            else:
                print('--- connected ' + port_name + ' (' + str(baudrate) + ' bps) [r: reset, Ctrl+C: quit] ---', flush=True)

            while True:
                key = read_key()
                if key == '\x03':
                    raise KeyboardInterrupt
                if key in ('r', 'R', '\x12'):
                    print('\n--- sending reset ---', flush=True)
                    pulse_reset(ser)
                waiting = ser.in_waiting
                data = ser.read(waiting if waiting > 0 else 1)
                if data:
                    text = decoder.decode(data)
                    if text:
                        sys.stdout.write(text)
                        sys.stdout.flush()
        except (serial.SerialException, OSError):
            tail = decoder.decode(b'', final=True)
            if tail:
                sys.stdout.write(tail)
                sys.stdout.flush()
            print('\n--- disconnected ' + port_name + ', waiting for reconnect... ---', flush=True)
        finally:
            try:
                ser.close()
            except Exception:
                pass
            time.sleep(poll_interval)
except KeyboardInterrupt:
    print('\n--- closed ---', flush=True)
'@

    & $pythonPath -c $pythonScript $targetPort $BaudRate $resetOnFirstConnect
    exit $LASTEXITCODE
}
catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
}
