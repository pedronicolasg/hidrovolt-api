#!/usr/bin/env python3
"""Simulação do Hidrovolt: clima real (NASA POWER), hardware emulado e firmware real."""
import argparse
import os
import time

from firmware import compile_firmware
from plant import Plant
from report import run_report
from server import serve
from simulation import Simulation
from weather import load_weather


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    add = parser.add_argument
    add("--lat", type=float, default=-3.73, help="latitude (padrão: Fortaleza)")
    add("--lon", type=float, default=-38.52, help="longitude")
    add("--inicio", default="20260801", help="primeiro dia, AAAAMMDD")
    add("--dias", type=int, default=7, help="quantidade de dias")
    add("--velocidade", type=float, default=float(os.environ.get("SIM_SPEED", 300)),
        help="segundos simulados por segundo real")
    add("--bomba", type=float, default=20, help="potência da bomba em W")
    add("--host", default=os.environ.get("HOST", "127.0.0.1"), help="endereço de escuta")
    add("--porta", type=int, default=int(os.environ.get("PORT", 8080)), help="porta HTTP")
    add("--pinos-schema", action="store_true", help="usa GPIO25/26 e mostra a falha do ADC2")
    add("--relatorio", action="store_true", help="imprime o resumo diário e sai")
    add("--compilar", action="store_true", help="só compila o firmware e sai")
    add("--preparar", action="store_true", help="compila, baixa os dados e sai")
    return parser.parse_args()


def main():
    args = parse_args()
    binary = compile_firmware(args.pinos_schema)
    if args.compilar:
        return
    start, weather = load_weather(args.lat, args.lon, args.inicio, args.dias)
    if args.preparar:
        return

    sim = Simulation(binary, Plant(start, weather, args.bomba))
    if args.relatorio:
        run_report(sim, args.dias)
        return

    sim.advance(60)
    serve(sim, args.host, args.porta)
    print(f"Painel em http://localhost:{args.porta}  (Ctrl+C para sair)", flush=True)
    try:
        while True:
            time.sleep(2)
            sim.advance(2 * args.velocidade)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
