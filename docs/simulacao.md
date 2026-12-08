# Simulação e implantação

## O que é real

| Parte | Origem |
| --- | --- |
| Irradiância e temperatura | NASA POWER (satélite e reanálise, não é uma estação no local) |
| `main/hal`, `main/domain`, `services/sensors.cpp` | Código do firmware, sem alteração |
| ADC | Emulado: 12 bits, ruído, 0 a 3,1 V |
| Painel, buck, carregador, bateria e bomba | Modelo simplificado em `sim/plant.py` |
| Wi-Fi, NVS e servidor HTTP do ESP-IDF | Não executam; `sim/server.py` imita as rotas de leitura |

Os resultados são estimativas, não medições. Premissas: painel de 100 W (18 V), bateria de 60 Ah,
bomba de 20 W (15 min a cada 30 min de dia, a cada 2 h à noite), GPIO34/35 e divisor 2:1 na corrente.

## Equipamentos da horta

O painel traz uma lista fictícia (bombas de circulação, aerador, dosador, ventilador e luz LED) e
permite cadastrar outros com potência e horário de acionamento. O cadastro fica no `localStorage`
do navegador: não aciona relés, não passa pela API e não altera o modelo físico da simulação.
As duas bombas padrão seguem o mesmo ciclo da bomba usada em `sim/plant.py`.

## Uso

```bash
python sim/sim.py                  # painel em http://localhost:8080
python sim/sim.py --relatorio      # resumo diário e sim/build/relatorio.csv
python sim/sim.py --pinos-schema   # reproduz a falha do ADC2
```

Outras opções: `--lat`, `--lon`, `--inicio AAAAMMDD`, `--dias`, `--velocidade`, `--bomba`,
`--host` e `--porta`. As variáveis `HOST`, `PORT` e `SIM_SPEED` definem os mesmos valores.

## Implantação

| Serviço | Papel | Arquivos |
| --- | --- | --- |
| Render | API e simulação ao vivo (Docker) | `Dockerfile`, `render.yaml` |
| Vercel | Painel estático que consome a API | `vercel.json`, `web/build.mjs` |

A Vercel encaminha `/api/*` para o Render por meio de um `rewrite`. Se a URL do serviço mudar,
atualize `destination` em `vercel.json`.

No plano gratuito do Render o serviço dorme após um período sem acesso; a simulação recomeça
quando ele acorda, e todos os visitantes veem a mesma execução.
