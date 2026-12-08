# Arquitetura

## Camadas

| Camada | Pasta | Responsabilidade |
| --- | --- | --- |
| Domínio | `main/domain/` | Tipos de leitura, rede e dispositivo; contrato `SensorPort` |
| Hardware | `main/hal/` | Um componente por peça física, derivado de `Component` |
| Serviços | `main/services/` | Planta, telemetria, Wi-Fi, mDNS, NVS e sistema |
| HTTP | `main/http/` | Rotas, controllers, views (JSON), PWA e painel |

## Boot

1. Inicializa a NVS e abre as configurações.
2. Conecta ao Wi-Fi salvo; sem credenciais ou sem sucesso, sobe o ponto de acesso
   `Hidrovolt-Setup-XXXXXX`.
3. Anuncia o dispositivo por mDNS.
4. Monta a planta e inicia a task de amostragem.
5. Sobe o servidor HTTP e registra as rotas.

Uma falha fatal reinicia o dispositivo após 5 segundos.

## Telemetria

A task de amostragem consulta a `SensorPort` a cada `HV_TELEMETRY_INTERVAL_MS` (2 s) e grava em um
buffer circular de `HV_TELEMETRY_HISTORY` amostras (60), mantido apenas em RAM.

`SensorPort` tem duas implementações: `PowerPlant` (ADC real) e `SimulatedPlant`, um gerador
interno ativado por `HV_SIMULATE_SENSORS`. A simulação com dados reais de `sim/` usa a
`PowerPlant` com o ADC emulado.

## Decisões

- **Falhas isoladas:** um sensor que não inicializa é marcado como não-pronto e suas leituras
  saem como `null`.
- **Views separadas do domínio:** os nomes do JSON são um contrato público e não mudam junto com
  os tipos internos.
- **PWA restrito:** o aplicativo só é instalável por `http://<nome>.local` e em modo station, para
  não guardar um endereço temporário.

## Limitações conhecidas

- A potência é calculada com a tensão da bateria, não a do painel, e por isso subestima a geração.
- Não há sensor de consumo: a planta real não estima autonomia.
- A carga estimada pela tensão só é precisa com a bateria em repouso.
