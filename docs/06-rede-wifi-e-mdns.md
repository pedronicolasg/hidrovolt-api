# 6. Rede: Wi-Fi e mDNS

Este capítulo explica como o aparelho entra na rede e por que ele responde por `hidrovolt.local` em vez de um IP.

## Os dois modos

O rádio de um ESP32 sabe fazer duas coisas diferentes:

**Station (STA)** — ele entra numa rede existente, como um celular se conecta ao Wi-Fi de casa. É o modo normal de operação.

**Access Point (AP)** — ele **cria** uma rede, como um roteador. É o modo de socorro: serve para você conectar-se diretamente a ele e configurá-lo.

O firmware usa station sempre que possível, e cai para AP quando não consegue.

```mermaid
flowchart TD
    A["Boot"] --> B{"Há credenciais?<br/>NVS ou build"}
    B -->|não| E["Modo AP<br/>Hidrovolt-Setup-XXXXXX"]
    B -->|sim| C["Tenta conectar<br/>até 5 tentativas / 20 s"]
    C -->|sucesso| D["Modo station<br/>IP do roteador"]
    C -->|falha| E
    D -->|link cai| F["Reconecta<br/>indefinidamente"]
    F --> D
```

O ponto central desse desenho: **o aparelho nunca fica inacessível por falta de Wi-Fi.** Se a rede sumiu, se a senha mudou, se o roteador foi trocado — ele sobe o próprio AP e continua administrável.

## De onde vêm as credenciais

Ordem de precedência, implementada em `SettingsRepository::wifi_credentials()`:

1. **NVS** — o que foi gravado pela API;
2. **embutido no build** — o que foi configurado no `menuconfig`;
3. **nada** — e aí entra o modo AP.

Essa ordem existe para que uma configuração feita em campo sempre vença a que veio de fábrica. Um lote de aparelhos pode ser gravado com a rede do laboratório e depois reconfigurado na casa de cada cliente, sem regravar firmware.

## Conexão dirigida por eventos

O ESP-IDF avisa sobre a rede por **eventos**: pequenas mensagens que o driver publica quando algo acontece. O firmware registra um tratador e reage.

```cpp
void WifiService::event_handler(void* arg, esp_event_base_t base, int32_t id, void* data) {
    auto* self = static_cast<WifiService*>(arg);

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
        return;
    }
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        self->on_disconnected();
        return;
    }
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        self->on_got_ip(data);
        return;
    }
    ...
}
```

A função é `static` porque o ESP-IDF é C e só aceita função livre, sem objeto. A instância viaja no argumento `arg`, que foi registrado junto com o tratador — o mesmo truque do `user_ctx` do servidor HTTP.

**Por que eventos e não um laço.** A alternativa seria uma task perguntando "ainda estou conectado?" a cada N segundos. Isso gastaria CPU sem necessidade e reagiria com atraso de até N segundos. Com eventos, a reação é imediata e o custo é zero enquanto nada acontece.

### Esperar a conexão inicial

O boot precisa saber se a conexão deu certo antes de decidir entre station e AP. Mas quem descobre isso é o tratador de eventos, rodando em outra task. Como uma task espera por algo que acontece noutra?

Com um **event group**: um conjunto de bits que uma task pode ficar aguardando, sem gastar CPU.

```cpp
const EventBits_t bits = xEventGroupWaitBits(events_, kConnectedBit | kFailedBit,
                                             pdFALSE, pdFALSE, kConnectTimeout);
```

O tratador liga `kConnectedBit` quando o IP chega, ou `kFailedBit` quando desiste. A task principal dorme até um dos dois aparecer — ou até o tempo esgotar.

O **timeout de 20 segundos não é opcional**: um roteador que aceita a associação mas nunca entrega IP deixaria o boot travado para sempre. Com ele, o aparelho desiste e sobe o AP.

### Tentativas: limitadas no boot, infinitas depois

```cpp
void WifiService::on_disconnected() {
    ...
    if (retries_ < kMaxRetries) {
        ++retries_;
        esp_wifi_connect();
        return;
    }
    xEventGroupSetBits(events_, kFailedBit);
}
```

E em `on_got_ip`:

```cpp
retries_ = 0;
```

Essa única linha muda o comportamento do sistema inteiro. Durante o boot, o contador limita as tentativas para que o aparelho **possa desistir** e subir o AP. Depois que a conexão vingou uma vez, o contador é zerado e o mesmo código passa a tentar **indefinidamente**.

É o comportamento certo para um aparelho instalado: se ele já conectou naquela rede antes, o roteador provavelmente só reiniciou — desistir e subir um AP seria pior do que continuar tentando.

## O modo de configuração

```cpp
const std::string ssid = std::string(config::kSetupApSsid) + "-" + ap_suffix;
```

O sufixo são os últimos 6 dígitos do MAC, o que evita que dois aparelhos na mesma bancada subam APs com nome idêntico.

A senha padrão é `hidrovolt`, configurável no menuconfig. Há uma proteção:

```cpp
if (password.size() >= 8) {
    wifi_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
} else {
    ESP_LOGW(TAG, "senha do AP tem menos de 8 caracteres; subindo rede aberta");
    wifi_config.ap.authmode = WIFI_AUTH_OPEN;
}
```

WPA2 exige 8 caracteres. Se alguém configurar uma senha curta, subir a rede aberta é melhor do que não subir AP nenhum — sem ele, o aparelho ficaria sem nenhuma via de configuração.

Conectado ao AP, o aparelho responde em `192.168.4.1` (o padrão do ESP-IDF) e também por `hidrovolt.local`, já que o mDNS funciona nos dois modos.

## Por que as credenciais não ficam na flash do driver

```cpp
ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
```

O ESP-IDF, por padrão, guarda a configuração do rádio na própria NVS. Este projeto desliga isso de propósito: quem persiste credenciais aqui é a `SettingsRepository`, com o formato que o projeto controla.

Dois lugares guardando a mesma coisa é fonte garantida de divergência — o driver reconectaria numa rede antiga enquanto a API mostra outra, e ninguém entenderia por quê.

## mDNS: por que `hidrovolt.local`

### O problema

O roteador entrega um IP ao ESP32 por DHCP, e esse IP **pode mudar** a cada reinício ou quando o contrato de aluguel expira. Decorar o IP não funciona; descobri-lo exige entrar na interface do roteador ou varrer a rede.

### A solução

mDNS ("multicast DNS") é um DNS **sem servidor**. Quando alguém na rede quer saber quem é `hidrovolt.local`, ele grita a pergunta para todos (multicast) e o próprio aparelho responde: "sou eu, estou em 192.168.0.42".

É o mesmo mecanismo que faz impressoras aparecerem sozinhas na rede. Windows 10+, macOS, iOS, Linux com Avahi e Android 12+ entendem `.local` sem instalar nada.

### Como o firmware anuncia

```cpp
mdns_init();
mdns_hostname_set(identity.hostname.c_str());   // "hidrovolt"
mdns_instance_name_set(identity.name.c_str());  // "Hidrovolt A1B2C3"

mdns_txt_item_t txt[] = {
    {"path", "/api/v1"},
    {"fw", identity.firmware_version.c_str()},
    {"chip", identity.chip.c_str()},
    {"serial", identity.serial.c_str()},
};
mdns_service_add(nullptr, "_http", "_tcp", config::kHttpPort, txt, 4);
```

Três coisas acontecem:

**O nome.** `mdns_hostname_set("hidrovolt")` faz o aparelho atender por `hidrovolt.local` — o sufixo `.local` é acrescentado pelo protocolo.

**O serviço.** `_http._tcp` anuncia "tem um servidor HTTP aqui, na porta 80". É isso que faz o aparelho aparecer em ferramentas de descoberta de rede sem ninguém digitar nada.

**Os metadados (TXT).** Um cliente que varre a rede consegue distinguir os aparelhos e saber a versão de firmware de cada um **sem abrir conexão**. Num galpão com 30 Hidrovolts, isso é a diferença entre uma varredura instantânea e 30 requisições HTTP.

### O componente vem de fora do IDF

Desde o ESP-IDF v5.0, o `mdns` **não faz mais parte do IDF**: ele foi movido para o registro de componentes. É por isso que existe o arquivo `main/idf_component.yml`:

```yaml
dependencies:
    espressif/mdns: "^1.2.0"
```

Essa entrada é o que faz `#include "mdns.h"` existir. Removê-la quebra o build e, com ele, o `.local`. O `idf.py` baixa o componente sozinho no primeiro build.

### Quando o mDNS não funciona

Ele depende de tráfego multicast, e nem toda rede o permite:

- roteadores com **isolamento de clientes** ligado bloqueiam a comunicação entre dispositivos;
- muitas **redes corporativas** filtram multicast por política;
- **VPNs** costumam não repassar multicast;
- **Android abaixo da versão 12** não resolve `.local` nativamente.

Em todos esses casos o aparelho continua acessível pelo IP, que aparece no log serial e em `GET /api/v1/device`. Por isso a falha do mDNS é apenas um aviso no boot, e não um erro fatal.

### Trocando o nome

```bash
curl -X PUT http://hidrovolt.local/api/v1/config/device \
  -H "Content-Type: application/json" \
  -d '{"hostname":"bomba-01"}'
```

Depois de reiniciar, o aparelho passa a responder em `http://bomba-01.local`. Útil quando há vários na mesma rede — sem isso, dois aparelhos disputariam o mesmo nome.

O nome passa por `sanitize_hostname()`, que aceita apenas letras, dígitos e hífen (sem hífen nas pontas), até 32 caracteres, normalizando para minúsculas. As regras vêm do DNS: um nome fora delas simplesmente não seria resolvido, e o aparelho ficaria inacessível pelo `.local` até alguém regravá-lo pela serial.

---

Anterior: [5. Camada HTTP](05-camada-http.md) · Próximo: [7. Dados: NVS e telemetria](07-dados-nvs-e-telemetria.md)
