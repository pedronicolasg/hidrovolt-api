"""Irradiância (W/m²) e temperatura (°C) horárias do NASA POWER, com cache em disco."""
import datetime as dt
import json
import sys
import urllib.request

from firmware import BUILD_DIR

API_URL = "https://power.larc.nasa.gov/api/temporal/hourly/point"


def load_weather(lat, lon, start, days):
    first_day = dt.datetime.strptime(start, "%Y%m%d")
    last_day = first_day + dt.timedelta(days=days - 1)
    cache = BUILD_DIR / f"nasa_{lat}_{lon}_{start}_{days}.json"

    if cache.exists():
        payload = json.loads(cache.read_text())
    else:
        url = (f"{API_URL}?parameters=ALLSKY_SFC_SW_DWN,T2M&community=RE&format=JSON"
               f"&time-standard=LST&latitude={lat}&longitude={lon}"
               f"&start={start}&end={last_day:%Y%m%d}")
        print("Baixando dados do NASA POWER:", url, flush=True)
        with urllib.request.urlopen(url, timeout=90) as response:
            payload = json.load(response)

    series = payload["properties"]["parameter"]
    hours = [(series["ALLSKY_SFC_SW_DWN"][h], series["T2M"][h]) for h in sorted(series["T2M"])]
    if any(irradiance < -900 or temperature < -900 for irradiance, temperature in hours):
        sys.exit("O NASA POWER ainda não tem dados completos para esse período. "
                 "Use um --inicio mais antigo.")

    BUILD_DIR.mkdir(exist_ok=True)
    cache.write_text(json.dumps(payload))
    return first_day, hours
