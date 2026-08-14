# 4. Fluxo de boot

Este capítulo acompanha o que acontece **do instante em que o aparelho recebe energia até a API responder**.

## Visão geral

```mermaid
flowchart TD
    A["Energia<br/>ROM bootloader"] --> B["Bootloader do ESP-IDF<br/>carrega a partição factory"]
    B --> C["FreeRTOS inicia<br/>cria a task main"]
    C --> D["app_main()<br/>main.cpp"]
    D --> E["app::run()<br/>app.cpp"]
    E --> F["NVS"]
    F --> G["Identidade<br/>MAC + hostname"]
    G --> H["Wi-Fi"]
    H --> I["mDNS"]
    I --> J["Task de telemetria"]
    J --> K["Servidor HTTP + rotas"]
    K --> L["app_main termina<br/>as demais tasks seguem"]
```

As três primeiras caixas são responsabilidade do ESP-IDF; você não escreve código para elas. O nosso começa em `app_main()`.

## Antes do nosso código

Quando o ESP32 liga, um programa gravado de fábrica dentro do chip (o *ROM bootloader*) procura na flash um segundo bootloader e o executa. Esse segundo verifica a tabela de partições, encontra a partição `factory`, confere se a imagem é válida e a carrega para a memória.

Só então o FreeRTOS é iniciado, e ele cria a primeira task: a **`main`**, que chama `app_main()`.

Se algo der errado antes disso — imagem corrompida, flash com problema — o aparelho entra em ciclo de reinício e o log serial mostra o motivo. É por isso que `idf.py monitor` é a primeira ferramenta a usar quando um aparelho "não liga".

## `app_main()` — `main.cpp`

```cpp
extern "C" void app_main(void) {
    const esp_err_t err = hidrovolt::app::run();

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha fatal no boot ...");
        vTaskDelay(pdMS_TO_TICKS(kRebootDelayMs));
        esp_restart();
    }
    ...
}
```

Duas decisões aqui:

**Reiniciar em falha fatal.** Um aparelho instalado numa parede não tem quem clique em "tentar de novo". Se o boot falhou por algo transitório — o roteador ainda estava iniciando, por exemplo — reiniciar resolve. Se for permanente, o ciclo de reinício é um sintoma visível, melhor do que um aparelho ligado que não faz nada.

**Esperar 5 segundos antes.** Serve para dois fins: dá tempo de a mensagem de erro sair pela serial, e evita um ciclo tão rápido que ninguém consegue ler o log nem gravar um firmware novo.

## `app::run()` — `app.cpp`, passo a passo

### 1. NVS

```cpp
esp_err_t err = nvs_flash_init();
if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    err = nvs_flash_init();
}
```

A NVS vem primeiro porque tudo depois dela depende do que está gravado: qual rede conectar, qual hostname anunciar.

O tratamento de erro merece explicação. Os dois casos capturados são recuperáveis:

- `NO_FREE_PAGES` — a partição encheu;
- `NEW_VERSION_FOUND` — os dados foram gravados por uma versão mais nova do formato.

Nos dois, apagar e recomeçar funciona. Perder a configuração é ruim — o aparelho voltará ao modo AP e precisará ser reconfigurado — mas **não conseguir dar boot é pior**. Este é um exemplo da regra "falha de componente não derruba o firmware".

### 2. Objetos de longa duração

```cpp
static services::SettingsRepository settings;
static services::WifiService wifi;
static services::TelemetryStore telemetry;
```

Estes objetos vivem enquanto o aparelho estiver ligado.

São `static` dentro da função, e não variáveis globais, por dois motivos. Primeiro, a construção acontece aqui, numa ordem que você lê de cima para baixo — com globais espalhadas por arquivos, a ordem de construção entre eles é indefinida em C++, e isso gera bugs difíceis. Segundo, o endereço permanece válido para o `AppState`, que guarda referências a eles.

### 3. Identidade

```cpp
const auto identity = services::system::device_identity(settings.hostname());
```

O hostname sai da NVS (ou do padrão de fábrica) e define tanto o nome mDNS quanto a URL que o aparelho anuncia sobre si mesmo.

Dentro de `device_identity`, o MAC do rádio Wi-Fi é lido e vira o número de série. Como ele é único de fábrica, dois aparelhos nunca colidem.

Logo em seguida vem a primeira linha útil do log:

```
I (512) app: Hidrovolt A1B2C3 | chip esp32 | fw 0.1.0 | idf v5.3.2
```

Se o aparelho travar depois disso, você já sabe qual é, qual chip e qual versão.

### 4. Wi-Fi

```cpp
err = wifi.start(settings.wifi_credentials(), identity.hostname, identity.short_id());
```

A rede vem antes do servidor porque sem ela não há a quem servir. O detalhamento está no [capítulo 6](06-rede-wifi-e-mdns.md); em resumo: tenta a rede configurada e, falhando, sobe o AP de socorro.

Esta é a etapa mais demorada do boot — até 20 segundos no pior caso, esperando o roteador.

### 5. mDNS

```cpp
if (services::mdns::start(identity) != ESP_OK) {
    ESP_LOGW(TAG, "mDNS indisponivel; use o IP para acessar o aparelho");
}
```

Repare: falha aqui **não** interrompe o boot. O aparelho continua acessível pelo IP, que aparece no log e em `GET /api/v1/device`. Perder a comodidade do `.local` é um aborrecimento; não subir a API por causa disso seria muito pior.

### 6. Task de telemetria

```cpp
services::start_sampler(telemetry,
                        std::make_unique<services::SimulatedSensor>(),
                        config::kTelemetryIntervalMs);
```

Esta linha é o ponto de extensão do projeto: é **aqui** que se troca o sensor simulado por um driver real.

A partir daqui existe uma segunda task rodando em paralelo, acordando a cada 2 segundos para amostrar. Se ela falhar ao ser criada, o log avisa e a API sobe assim mesmo — sem telemetria, mas respondendo.

### 7. Servidor HTTP

```cpp
static AppState state{identity, telemetry, settings, wifi};

httpd_handle_t server = nullptr;
http::start_server(&server);
http::router::register_routes(server, &state);
```

O `AppState` é montado com referências às peças já construídas e entregue ao roteador, que o guarda em cada rota. Quando uma requisição chega, o handler recupera esse ponteiro e tem acesso a tudo.

`httpd_start()` cria a própria task. Quando a função retorna, o servidor já está atendendo.

### 8. Fim do boot

```
I (2841) app: API no ar em http://hidrovolt.local/ e em http://192.168.0.42/
```

`app::run()` retorna, `app_main` loga e termina, e o FreeRTOS apaga a task principal.

**O sistema continua rodando** nas outras tasks: servidor HTTP, telemetria e eventos de Wi-Fi. É o funcionamento normal, não um encerramento.

## Ordem e por que ela é essa

| Etapa       | Depende de              | Se falhar                       |
| ----------- | ----------------------- | ------------------------------- |
| NVS         | —                       | fatal (reinicia)                |
| Identidade  | NVS (hostname)          | usa MAC zerado, segue           |
| Wi-Fi       | NVS (credenciais)       | fatal só se nem o AP subir      |
| mDNS        | Wi-Fi, identidade       | avisa e segue                   |
| Telemetria  | —                       | avisa e segue                   |
| HTTP        | Wi-Fi                   | fatal (reinicia)                |

A coluna da direita resume a filosofia do projeto: **é fatal apenas o que impede o aparelho de ser administrado**. Sem NVS não há configuração; sem rede nem servidor não há como falar com ele. Todo o resto degrada.

## Lendo o log de um boot real

```
I (312) app: Hidrovolt A1B2C3 | chip esp32 | fw 0.1.0 | idf v5.3.2
I (318) wifi: conectando em 'minha-rede'
I (2104) wifi: conectado, ip 192.168.0.42
I (2108) mdns: ativo em http://hidrovolt.local/
I (2115) telemetry: amostragem iniciada a cada 2000 ms
I (2120) server: escutando na porta 80
I (2124) app: API no ar em http://hidrovolt.local/ e em http://192.168.0.42/
I (2130) main: boot concluido; a task principal encerra e o sistema segue nas demais
```

O número entre parênteses é o tempo em milissegundos desde o boot. Este aparelho ficou pronto em 2,1 segundos — e o gasto está quase todo entre "conectando" e "conectado", que é a negociação com o roteador.

Um boot que cai no modo de configuração:

```
W (318) wifi: sem credenciais provisionadas
W (402) wifi: modo de configuracao: conecte-se a rede 'Hidrovolt-Setup-A1B2C3' e acesse http://192.168.4.1/
```

---

Anterior: [3. Arquitetura](03-arquitetura.md) · Próximo: [5. Camada HTTP](05-camada-http.md)
