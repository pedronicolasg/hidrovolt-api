"""Roda o período inteiro em passos de 1 min e compara o físico com o medido."""
import collections
import csv

from firmware import BUILD_DIR


def run_report(sim, days):
    totals = collections.OrderedDict()
    path = BUILD_DIR / "relatorio.csv"

    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(["hora", "irradiancia_wm2", "painel_w", "medido_w", "bateria_v",
                         "soc_real", "soc_firmware"])
        for _ in range(days * 1440):
            reading = sim.advance(60)
            plant = sim.plant
            measured_w = reading["solar_power_w"] or 0
            writer.writerow([plant.now.isoformat(), round(plant.irradiance, 1),
                             round(plant.panel_w, 2), measured_w, reading["battery_voltage_v"],
                             round(plant.soc * 100, 1), reading["battery_soc_pct"]])
            day = totals.setdefault(plant.now.date(), [0, 0, 0, 100])
            day[0] += plant.irradiance / 60 / 1000
            day[1] += plant.panel_w / 60
            day[2] += measured_w / 60
            day[3] = min(day[3], plant.soc * 100)

    print("\ndia         sol kWh/m²  painel Wh  firmware Wh  carga mínima")
    for date, (sun, panel, measured, minimum) in list(totals.items())[:days]:
        print(f"{date}  {sun:10.2f}  {panel:9.0f}  {measured:11.0f}  {minimum:11.0f}%")
    print("\nCSV:", path)
