"""Liga o modelo físico ao firmware e guarda o histórico."""
import collections
import threading

from firmware import FirmwareProcess
from plant import STEP_SECONDS

HISTORY_SIZE = 60  # igual ao CONFIG_HV_TELEMETRY_HISTORY
CURVE_SIZE = 288


class Simulation:
    def __init__(self, binary, plant):
        self.plant = plant
        self.boot = plant.elapsed
        self.lock = threading.Lock()
        self.history = collections.deque(maxlen=HISTORY_SIZE)
        self.curve = collections.deque(maxlen=CURVE_SIZE)
        self.firmware = FirmwareProcess(binary)
        self.hardware = self._exchange()

    def uptime_ms(self):
        return int((self.plant.elapsed - self.boot) * 1000)

    def _exchange(self):
        return self.firmware.exchange(*self.plant.pin_millivolts(), self.uptime_ms())

    def advance(self, seconds):
        for _ in range(max(1, round(seconds / STEP_SECONDS))):
            self.plant.step()
        reading = self._exchange()
        with self.lock:
            self.history.append(reading)
            self.curve.append({"irradiance": self.plant.irradiance, "panel_w": self.plant.panel_w,
                               "soc": self.plant.soc * 100})
        return reading

    def readings(self):
        with self.lock:
            return list(self.history)

    def snapshot(self):
        plant = self.plant
        with self.lock:
            return {
                "time": f"{plant.now:%d/%m/%Y %H:%M}", "irradiance": plant.irradiance,
                "temperature": plant.temperature, "available_w": plant.available_w,
                "panel_w": plant.panel_w, "soc": plant.soc * 100, "pump_on": plant.pump_on,
                "curve": list(self.curve),
            }
