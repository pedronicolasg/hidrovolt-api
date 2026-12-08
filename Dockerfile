FROM python:3.13-slim

RUN apt-get update \
    && apt-get install -y --no-install-recommends g++ \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY main ./main
COPY sim ./sim
COPY web ./web

# Compila e baixa o clima na construção, para o serviço acordar mais rápido.
RUN python sim/sim.py --preparar

ENV HOST=0.0.0.0 PORT=10000 PYTHONUNBUFFERED=1
EXPOSE 10000
CMD ["python", "sim/sim.py"]
