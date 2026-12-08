"""Compila o código do firmware para o PC e conversa com o processo resultante."""
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

SIM_DIR = Path(__file__).resolve().parent
MAIN_DIR = SIM_DIR.parent / "main"
BUILD_DIR = SIM_DIR / "build"

# Padrões do Kconfig com duas diferenças necessárias para o circuito funcionar:
# sensores no ADC1 e divisor 2:1 na saída do ACS712.
SDKCONFIG = {
    "IDF_TARGET_ESP32": 1,
    "HV_VOLTAGE_SENSOR_GPIO": 34,
    "HV_VOLTAGE_DIVIDER_RATIO": '"5.0"',
    "HV_VOLTAGE_CORRECTION": '"1.0"',
    "HV_CURRENT_SENSOR_GPIO": 35,
    "HV_CURRENT_MV_PER_AMP": '"100.0"',
    "HV_CURRENT_ZERO_MV": '"2500.0"',
    "HV_CURRENT_DIVIDER_RATIO": '"2.0"',
    "HV_CURRENT_AUTO_ZERO": 1,
    "HV_BATTERY_CAPACITY_AH": 60,
    "HV_BATTERY_USABLE_PERCENT": 50,
    "HV_PANEL_RATED_W": 100,
    "HV_BUCK_OUTPUT_MV": 15000,
    "HV_BUCK_EFFICIENCY_PERCENT": 90,
    "HV_CHARGER_BULK_MV": 14400,
    "HV_CHARGER_FLOAT_MV": 13800,
}


def compile_firmware(schema_pins=False):
    config = dict(SDKCONFIG)
    if schema_pins:
        config.update(HV_VOLTAGE_SENSOR_GPIO=25, HV_CURRENT_SENSOR_GPIO=26)
    header = "".join(f"#define CONFIG_{key} {value}\n" for key, value in config.items())

    sources = [SIM_DIR / "host/firmware_host.cpp", MAIN_DIR / "domain/power.cpp",
               MAIN_DIR / "services/sensors.cpp", *sorted((MAIN_DIR / "hal").glob("*.cpp"))]
    inputs = [*sources, *sorted(MAIN_DIR.rglob("*.hpp")), *sorted((SIM_DIR / "host").rglob("*.h"))]
    digest = hashlib.sha1(header.encode() + b"".join(f.read_bytes() for f in inputs)).hexdigest()[:10]

    # O hash no nome evita recompilar à toa e regravar um .exe em execução no Windows.
    binary = BUILD_DIR / f"firmware_{digest}{'.exe' if sys.platform == 'win32' else ''}"
    if binary.exists():
        return binary

    compiler = shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        sys.exit("É preciso um compilador C++ (g++ ou clang++) no PATH.")

    config_dir = BUILD_DIR / digest
    config_dir.mkdir(parents=True, exist_ok=True)
    (config_dir / "sdkconfig.h").write_text(header)
    static = ["-static"] if sys.platform == "win32" else []
    subprocess.run([compiler, "-std=c++17", "-O1", *static, f"-I{config_dir}",
                    f"-I{SIM_DIR / 'host/stubs'}", f"-I{MAIN_DIR}", *map(str, sources),
                    "-o", str(binary)], check=True)
    return binary


class FirmwareProcess:
    def __init__(self, binary):
        self.process = subprocess.Popen([str(binary)], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, text=True, encoding="utf-8")

    def exchange(self, voltage_pin_mv, current_pin_mv, uptime_ms):
        self.process.stdin.write(f"{voltage_pin_mv:.2f} {current_pin_mv:.2f} {uptime_ms}\n")
        self.process.stdin.flush()
        return json.loads(self.process.stdout.readline())
