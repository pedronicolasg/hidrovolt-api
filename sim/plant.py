"""Modelo físico: painel, buck, carregador, bateria de chumbo-ácido e bomba."""
import datetime as dt

STEP_SECONDS = 60
PANEL_RATED_W = 100
PANEL_VMP = 18.0
BATTERY_AH = 60
BUCK_EFFICIENCY = 0.90
OCV_CURVE = [11.31, 11.58, 11.75, 11.90, 12.06, 12.20, 12.32, 12.42, 12.50, 12.62, 12.70]


class Plant:
    def __init__(self, start, weather, pump_w):
        self.start, self.weather, self.pump_w = start, weather, pump_w
        self.elapsed = 5 * 3600  # boot às 05:00, sem sol, para o auto-zero ficar correto
        self.soc = 0.70
        self.step(0)

    def _interpolate(self):
        # O valor horário é a média da hora, então é ancorado no meio dela.
        x = (self.elapsed / 3600 - 0.5) % len(self.weather)
        i, fraction = int(x), x - int(x)
        a, b = self.weather[i], self.weather[(i + 1) % len(self.weather)]
        return a[0] + (b[0] - a[0]) * fraction, a[1] + (b[1] - a[1]) * fraction

    def step(self, seconds=STEP_SECONDS):
        self.elapsed += seconds
        self.irradiance, self.temperature = self._interpolate()
        cell_temperature = self.temperature + self.irradiance * (45 - 20) / 800  # modelo NOCT
        derating = 1 - 0.004 * (cell_temperature - 25)
        self.available_w = max(0.0, PANEL_RATED_W * self.irradiance / 1000 * derating)

        self.now = self.start + dt.timedelta(seconds=self.elapsed % (len(self.weather) * 3600))
        # Bomba ligada 15 min a cada 30 min de dia e a cada 2 h à noite.
        cycle = 30 if 6 <= self.now.hour < 18 else 120
        self.pump_on = (self.now.hour * 60 + self.now.minute) % cycle < 15 and self.soc > 0.20

        n = min(int(self.soc * 10), 9)
        ocv = OCV_CURVE[n] + (OCV_CURVE[n + 1] - OCV_CURVE[n]) * (self.soc * 10 - n)
        max_charge_a = self.available_w * BUCK_EFFICIENCY / max(ocv + 0.6, 12.0)
        pump_a = self.pump_w / ocv if self.pump_on else 0.0

        if self.soc >= 0.995:  # flutuação
            charge_a = min(max_charge_a, pump_a + 0.2)
        elif self.soc > 0.80:  # absorção
            charge_a = min(max_charge_a, 0.3 + (1 - self.soc) / 0.2 * 6)
        else:  # carga plena
            charge_a = max_charge_a

        net_a = charge_a - pump_a
        if charge_a > 0.1 and net_a > 0:
            self.battery_v = min(14.4, ocv + 0.3 + 1.4 * self.soc**3 + 0.05 * net_a)
            if self.soc >= 0.995:
                self.battery_v = 13.8
        else:
            self.battery_v = ocv + 0.05 * net_a

        self.panel_a = charge_a * self.battery_v / BUCK_EFFICIENCY / PANEL_VMP
        self.panel_w = self.panel_a * PANEL_VMP

        coulomb_efficiency = 0.85 if net_a > 0 else 1.0
        delta = net_a * coulomb_efficiency * seconds / 3600 / BATTERY_AH
        self.soc = min(1.0, max(0.0, self.soc + delta))

    def pin_millivolts(self):
        """Divisor 5:1 na tensão; ACS712 (2,5 V + 100 mV/A) com divisor 2:1 na corrente."""
        return self.battery_v / 5 * 1000, (2500 + self.panel_a * 100) / 2
