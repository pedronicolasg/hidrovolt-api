# Hidrovolt API (C++)

Firmware/API HTTP para ESP32 em **C++17 sobre ESP-IDF**, com descoberta na rede local via mDNS — o dispositivo responde em **`http://hidrovolt.local`**, sem precisar do IP.

O mesmo código compila para qualquer variante de ESP32 com Wi-Fi: `esp32`, `esp32s2`, `esp32s3`, `esp32c2`, `esp32c3`, `esp32c6`. Nenhum GPIO, canal de ADC ou periférico específico de chip aparece no código.

> Começando em programação? A pasta [`docs/`](docs/) explica o projeto inteiro do zero — o que é firmware, o que cada arquivo faz e por que cada decisão foi tomada.

---

## Requisitos

Apenas o ESP-IDF **v5.0 ou superior** ([guia de instalação oficial](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/)). Não há mais nada para instalar: o `mdns` é baixado sozinho do registro de componentes no primeiro build.

Em cada terminal novo, carregue o ambiente do IDF:

```bash
. $HOME/esp/esp-idf/export.sh
```

```powershell
. $env:USERPROFILE\esp\esp-idf\export.ps1
```

## Compilar e gravar

```bash
idf.py set-target esp32c6
idf.py build
idf.py -p COM5 flash monitor
```

O `set-target` é necessário uma vez por chip; ele regenera o `sdkconfig` a partir do `sdkconfig.defaults`. Trocar de chip depois é só rodá-lo de novo.

Diferente da versão em Rust deste mesmo projeto, aqui **não existe variável de ambiente para dizer qual é o chip**: o ESP-IDF já sabe, e o firmware lê essa informação de `CONFIG_IDF_TARGET`.

| Chip      | Arquitetura | Suportado                |
| --------- | ----------- | ------------------------ |
| `esp32`   | Xtensa      | sim                      |
| `esp32s2` | Xtensa      | sim                      |
| `esp32s3` | Xtensa      | sim                      |
| `esp32c2` | RISC-V      | sim                      |
| `esp32c3` | RISC-V      | sim                      |
| `esp32c6` | RISC-V      | sim                      |
| `esp32h2` | RISC-V      | **não** — não tem Wi-Fi  |

## Configuração

Tudo é opcional — o firmware sobe sem configurar nada. Use `idf.py menuconfig`, menu **Hidrovolt**:

| Opção                     | Efeito                                          |
| ------------------------- | ----------------------------------------------- |
| `HV_HOSTNAME`             | nome mDNS (padrão `hidrovolt`)                  |
| `HV_WIFI_SSID` / `_PASSWORD` | credenciais embutidas no binário             |
| `HV_API_KEY`              | exige `X-Api-Key` nos endpoints de escrita      |
| `HV_AP_PASSWORD`          | senha do AP de setup (padrão `hidrovolt`)       |
| `HV_TELEMETRY_INTERVAL_MS`| intervalo entre amostras (padrão 2000)          |
| `HV_TELEMETRY_HISTORY`    | amostras guardadas em RAM (padrão 60)           |

## Provisionamento

Ordem de resolução das credenciais no boot: **NVS → embutidas no binário → AP de setup**.

Sem credenciais válidas, o dispositivo sobe o AP `Hidrovolt-Setup-XXXXXX` (sufixo = últimos 6 dígitos do MAC). Conecte nele e envie:

```bash
curl -X PUT http://hidrovolt.local/api/v1/config/wifi \
  -H "Content-Type: application/json" \
  -d '{"ssid":"minha-rede","password":"minha-senha"}'
```

```bash
curl -X POST http://hidrovolt.local/api/v1/system/reboot
```

O mDNS e o servidor HTTP ficam no ar nos dois modos, então o dispositivo nunca fica sem interface de administração.

## Endpoints

| Método | Rota                                 | Descrição                                            |
| ------ | ------------------------------------ | ---------------------------------------------------- |
| `GET`  | `/`                                  | painel HTML mínimo com telemetria ao vivo            |
| `GET`  | `/api/v1/health`                     | liveness (uptime, modo de rede)                      |
| `GET`  | `/api/v1/device`                     | identidade + estado de rede                          |
| `GET`  | `/api/v1/system`                     | heap, núcleos, motivo do último reset, versão do IDF |
| `GET`  | `/api/v1/telemetry`                  | leitura mais recente                                 |
| `GET`  | `/api/v1/telemetry/history?limit=20` | buffer circular (até 60 amostras)                    |
| `GET`  | `/api/v1/config`                     | configuração efetiva (sem a senha)                   |
| `PUT`  | `/api/v1/config/wifi`                | grava credenciais 🔒                                 |
| `PUT`  | `/api/v1/config/device`              | troca o hostname mDNS 🔒                             |
| `POST` | `/api/v1/system/reboot`              | reinicia 🔒                                          |

🔒 = exige `X-Api-Key` quando o firmware foi compilado com `HV_API_KEY`.

Erros usam sempre o mesmo envelope, com um `code` estável para o cliente tratar sem depender do texto:

```json
{ "error": { "code": "bad_request", "message": "..." } }
```

### Postman

A pasta [`postman/`](postman/) traz a collection e o environment prontos:

| Arquivo | O que é |
| --- | --- |
| `hidrovolt-apicpp.postman_collection.json` | todos os endpoints, com testes |
| `hidrovolt-local.postman_environment.json` | `base_url`, `api_key` e credenciais |

Importe os dois, selecione o environment **Hidrovolt — rede local** e ajuste `base_url` se o mDNS não resolver na sua rede.

A collection roda inteira no Collection Runner como smoke test — **exceto a pasta Sistema**, que reinicia o aparelho. A pasta Diagnóstico confere o contrato de erro (404, 400, 401, 413 e o preflight de CORS) sem causar efeito colateral.

## Arquitetura

```
main/
├── main.cpp           app_main: entrypoint; reinicia em falha fatal de boot
├── app.cpp            composition root: monta e injeta tudo
├── config.hpp         ponte única entre o Kconfig e o código
├── state.hpp          estado compartilhado pelos handlers
├── error.hpp          ApiError + Result<T> (exceções estão desligadas)
├── domain/            MODEL — tipos de negócio e portas, sem HTTP nem hardware
│   ├── device.hpp     DeviceIdentity, SystemSnapshot
│   ├── network.hpp    NetworkStatus, WifiCredentials
│   └── telemetry.hpp  Reading + interface SensorPort
├── services/          regra de negócio e adaptadores do ESP-IDF
│   ├── wifi.cpp       station com fallback para AP + reconexão por eventos
│   ├── mdns.cpp       responder .local
│   ├── storage.cpp    repositório sobre NVS
│   ├── system.cpp     chip info, uptime, reboot
│   ├── telemetry.cpp  buffer circular + task de amostragem
│   └── sensors.cpp    ADAPTER — implementação simulada
└── http/              CONTROLLER + VIEW
    ├── router.cpp     tabela de rotas
    ├── server.cpp     construção do httpd e seus limites
    ├── response.cpp   pipeline único de saída (dispatch)
    ├── request.cpp    leitura de corpo e query string, com limites
    ├── middleware.cpp guarda de API key
    ├── views.cpp      VIEW — formas expostas pela API
    ├── index.html     painel embutido no binário
    └── controllers/   requisição -> serviço -> view
```

Regra que mantém a portabilidade: **só `services/` fala com o ESP-IDF.**

### Plugando sensores reais

`services/sensors.cpp` traz um `SimulatedSensor` de propósito — ADC, pinagem e canais mudam entre ESP32, C3 e S3, e fixar um GPIO ali quebraria a portabilidade que o resto do firmware mantém.

Para ler hardware de verdade, herde de `SensorPort` e troque a instância em `app.cpp`. Nenhuma outra camada muda:

```cpp
services::start_sampler(telemetry,
                        std::make_unique<MeuSensorReal>(ADC_UNIT_1, ADC_CHANNEL_4),
                        config::kTelemetryIntervalMs);
```

## Contribuindo

Setup, regras de camada, convenções, receitas para adicionar endpoint ou sensor real, e o que o CI cobra estão em [CONTRIBUTING.md](CONTRIBUTING.md).

## Notas e limitações

- **`esp32h2` não é suportado** — não tem rádio Wi-Fi. O build falha ao ligar o `esp_wifi`, que é o comportamento desejado: erro claro em vez de um firmware que sobe e nunca conecta.
- **O componente mDNS vem de fora do IDF.** Desde o ESP-IDF v5.0 o `mdns` mora no registro de componentes; a entrada em `main/idf_component.yml` é o que faz `mdns.h` existir. Removê-la quebra o `.local`.
- **mDNS não funciona em toda rede.** Alguns roteadores com isolamento de clientes ou redes corporativas bloqueiam multicast; nesses casos use o IP, que aparece no log serial e em `/api/v1/device`.
- **A API é HTTP puro.** A `HV_API_KEY` protege contra acesso casual na LAN, não contra quem captura o tráfego. Para exposição além da rede local, coloque um proxy TLS na frente ou habilite `esp_https_server`.
- **Partições:** o build usa a tabela embutida do IDF (`CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE`), com app de 1500K, que cabe em módulos de 2 MB. O `partitions.csv` da raiz espelha essa tabela para ferramentas externas — o build não o lê. Não há OTA implementado.
- O horário das amostras é `uptime_ms` (ms desde o boot); o dispositivo não sincroniza relógio. Se precisar de timestamp absoluto, adicione SNTP.

## Licença

Apache 2.0 — veja [LICENSE](LICENSE).
