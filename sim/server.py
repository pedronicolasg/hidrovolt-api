"""Imita as rotas de leitura da API do firmware e serve o painel."""
import json
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

from firmware import MAIN_DIR
from simulation import HISTORY_SIZE

WEB_DIR = MAIN_DIR.parent / "web"
ASSETS = {
    "/icon-192.png": "image/png",
    "/icon-512.png": "image/png",
    "/manifest.webmanifest": "application/manifest+json",
    "/sw.js": "application/javascript",
}
INTERVAL_MS = 2000


def dashboard_html():
    html = (MAIN_DIR / "http/index.html").read_text(encoding="utf-8")
    return html.replace("</body>", '<script src="preview.js"></script></body>')


def api_response(sim, path, query, port):
    uptime_s = sim.uptime_ms() // 1000
    readings = sim.readings()

    if path == "/api/sim":
        return sim.snapshot()
    if path == "/api/v1/telemetry":
        return {"reading": readings[-1] if readings else None, "samples_stored": len(readings),
                "interval_ms": INTERVAL_MS}
    if path == "/api/v1/telemetry/history":
        value = parse_qs(query).get("limit", [""])[0]
        limit = min(int(value), HISTORY_SIZE) if value.isdecimal() else 20
        selected = readings[-limit:] if limit else []
        return {"count": len(selected), "interval_ms": INTERVAL_MS, "readings": selected}
    if path == "/api/v1/hardware":
        return {"simulated": False, "components": sim.hardware,
                "all_ready": all(c["ready"] for c in sim.hardware)}
    if path == "/api/v1/device":
        return {
            "device": {"name": "Hidrovolt (emulado)", "hostname": "hidrovolt",
                       "url": "http://hidrovolt.local", "serial": "SIM", "mac": "00:00:00:00:00:00",
                       "chip": "esp32 emulado", "firmware_version": "host"},
            "network": {"mode": "station", "ssid": "rede-emulada", "ip": f"127.0.0.1:{port}",
                        "connected": True},
        }
    if path == "/api/v1/system":
        return {"chip": "esp32 emulado", "cores": 2, "uptime_s": uptime_s, "heap_free_bytes": 0,
                "heap_min_free_bytes": 0, "reset_reason": "simulação", "idf_version": "host",
                "firmware_version": "host"}
    if path == "/api/v1/health":
        return {"status": "ok", "uptime_s": uptime_s, "firmware_version": "host",
                "hostname": "hidrovolt", "network_mode": "station", "connected": True}
    return None


def serve(sim, host, port):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def send(self, body, content_type="application/json", status=200):
            data = body if isinstance(body, bytes) else body.encode()
            self.send_response(status)
            self.send_header("Content-Type", f"{content_type}; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            url = urlsplit(self.path)
            if url.path == "/":
                return self.send(dashboard_html(), "text/html")
            if url.path == "/preview.js":
                return self.send((WEB_DIR / "preview.js").read_text(encoding="utf-8"),
                                 "application/javascript")
            if url.path in ASSETS:
                return self.send((MAIN_DIR / "http" / url.path[1:]).read_bytes(), ASSETS[url.path])
            body = api_response(sim, url.path, url.query, port)
            if body is None:
                return self.send(json.dumps({"error": {"code": "not_found",
                                 "message": "rota não emulada"}}), status=404)
            self.send(json.dumps(body))

    server = ThreadingHTTPServer((host, port), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
