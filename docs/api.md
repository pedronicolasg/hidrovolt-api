# API

Base: `http://hidrovolt.local/api/v1`. Respostas em JSON.

## Rotas

| Método | Rota | Descrição | Na simulação |
| --- | --- | --- | --- |
| GET | `/health` | Estado, uptime e rede | sim |
| GET | `/device` | Identificação e rede | sim |
| GET | `/system` | Chip, memória e último reset | sim |
| GET | `/hardware` | Prontidão e pinagem dos componentes | sim |
| GET | `/telemetry` | Última leitura | sim |
| GET | `/telemetry/history?limit=20` | Histórico (até 60) | sim |
| GET | `/config` | Hostname e Wi-Fi (sem a senha) | não |
| PUT | `/config/wifi` | `{"ssid": "...", "password": "..."}` | não |
| PUT | `/config/device` | `{"hostname": "..."}` | não |
| POST | `/system/reboot` | Reinicia o dispositivo | não |

As rotas de escrita respondem `202` e exigem o cabeçalho `X-Api-Key` quando `HV_API_KEY` está
definida. O corpo é limitado a 512 bytes.

## Leitura de telemetria

```json
{
  "reading": {
    "uptime_ms": 60000,
    "battery_voltage_v": 12.42,
    "battery_soc_pct": 70.6,
    "solar_current_a": 0.0,
    "solar_power_w": 0.0,
    "autonomy_h": null,
    "charging": false,
    "charge_stage": "idle",
    "voltage_valid": true,
    "current_valid": true
  },
  "samples_stored": 1,
  "interval_ms": 2000
}
```

`charge_stage`: `idle`, `bulk`, `absorption` ou `float`. Campos sem leitura válida saem como `null`.

## Erros

```json
{ "error": { "code": "bad_request", "message": "requisição inválida: json inválido" } }
```

Códigos: `bad_request` (400), `unauthorized` (401), `not_found` (404),
`payload_too_large` (413) e `internal_error` (500).
