# 1. Conceitos básicos

Este capítulo explica as ideias que o resto da documentação assume conhecidas. Se você já sabe o que é firmware e o que é um ESP32, pode pular para o [capítulo 2](02-mapa-do-projeto.md).

## O que é firmware

Um programa comum roda **sobre** um sistema operacional: você abre o Windows, e o Windows executa o navegador. O navegador não sabe ligar a placa de rede — ele pede ao sistema.

Firmware é o programa que roda **direto no aparelho**, sem ninguém embaixo. Quando o ESP32 liga, o firmware é a primeira e única coisa que existe. É ele que:

- liga o rádio Wi-Fi,
- fala com a memória flash,
- responde às requisições da rede.

Não há sistema para pedir nada. Se o firmware travar, o aparelho para.

Uma consequência prática que aparece o tempo todo neste projeto: **não existe "fechar o programa"**. O firmware roda até faltar energia. Um vazamento de memória que num aplicativo de PC seria resolvido ao fechar a janela, aqui derruba o aparelho depois de algumas semanas ligado.

## O que é um ESP32

É um **microcontrolador**: um chip que junta processador, memória e rádio Wi-Fi num componente só, do tamanho de uma unha, custando poucos dólares.

Para dar noção de escala, comparando com um computador comum:

| Recurso        | PC típico          | ESP32                          |
| -------------- | ------------------ | ------------------------------ |
| Memória (RAM)  | 8–32 **GB**        | 320–520 **KB**                 |
| Armazenamento  | 500 GB ou mais     | 2–16 **MB** de flash           |
| Processador    | 3 GHz, 8 núcleos   | 160–240 MHz, 1 ou 2 núcleos    |

A RAM é o número que mais dói: um ESP32 tem cerca de **vinte mil vezes menos memória** que um PC. É por isso que este projeto se preocupa tanto com limites de tamanho e com evitar alocações — coisas que ninguém pensaria ao escrever um site.

"ESP32" é uma família, não um chip só. Existem variantes (`esp32`, `esp32s2`, `esp32s3`, `esp32c3`, `esp32c6`...) com processadores de arquiteturas diferentes: as antigas usam **Xtensa** e as novas usam **RISC-V**. Este firmware roda em todas as que têm Wi-Fi — o [capítulo 8](08-build-e-portabilidade.md) explica como.

## O que é o ESP-IDF

É o kit de desenvolvimento oficial da Espressif, fabricante do chip. Ele fornece:

- o **compilador** que transforma C++ em instruções que aquele chip entende;
- as **bibliotecas** para usar o hardware (Wi-Fi, flash, temporizadores);
- o **FreeRTOS**, que organiza a execução de várias coisas ao mesmo tempo;
- a ferramenta **`idf.py`**, que compila, grava e monitora.

Você pode pensar nele como "o Android do ESP32": não é um sistema operacional completo, mas é a base sobre a qual tudo é construído.

### FreeRTOS e tasks

O ESP32 precisa fazer várias coisas ao mesmo tempo: responder HTTP, ler sensores, monitorar o Wi-Fi. Quem organiza isso é o **FreeRTOS**, um escalonador minúsculo que vem junto com o ESP-IDF.

A unidade de trabalho dele se chama **task** — o equivalente a uma "thread". Cada task tem sua própria pilha de memória, e o FreeRTOS reveza entre elas rápido o bastante para parecer simultâneo.

Neste projeto existem quatro tasks importantes:

| Task           | O que faz                                    | Onde nasce                     |
| -------------- | -------------------------------------------- | ------------------------------ |
| `main`         | executa o boot inteiro e depois se encerra   | criada pelo ESP-IDF            |
| do servidor    | atende as requisições HTTP                   | criada por `httpd_start()`     |
| `telemetry`    | amostra o sensor a cada 2 segundos           | `services/telemetry.cpp`       |
| de eventos     | avisa quando o Wi-Fi conecta ou cai          | criada pelo ESP-IDF            |

Quando duas tasks mexem no mesmo dado, é preciso coordenar — senão uma pode ler algo pela metade enquanto a outra escreve. A ferramenta para isso é o **mutex** ("exclusão mútua"), uma trava que garante que só uma task por vez entre num trecho de código. Você o verá em `TelemetryStore` e em `SettingsRepository`.

## O papel do C++ aqui

C++ é a linguagem em que este firmware é escrito. O ESP-IDF é escrito em C, e C++ conversa com C sem nenhuma ponte — por isso dá para chamar `esp_wifi_init()` diretamente de um arquivo `.cpp`.

Usamos C++ e não C puro por três recursos concretos:

**Classes com destrutor.** Quando um objeto sai de escopo, seu destrutor roda sozinho. É isso que garante que o mutex seja destravado e que a memória do cJSON seja liberada mesmo nos caminhos de erro — em C, seria preciso lembrar de fazer isso à mão em cada `return`.

**`std::string` e `std::vector`.** Cuidam do tamanho e da memória sozinhos. Em C, trabalhar com texto significa `char[]`, `strlen`, `strcpy` e a chance permanente de estourar um buffer.

**`std::optional<T>`.** Diz explicitamente "pode não haver valor aqui". Em C isso vira um ponteiro nulo ou um valor mágico como `-1`, que ninguém é obrigado a checar.

O que **não** usamos, de propósito:

- **exceções** (`throw`/`catch`) — custam dezenas de KB de flash e memória extra em cada task. Estão desligadas na configuração, e é por isso que o projeto tem um tipo `Result<T>` (explicado no [capítulo 5](05-camada-http.md));
- **RTTI** (`dynamic_cast`) — mesmo motivo, e não precisamos.

## As bibliotecas usadas

O projeto usa quatro coisas de fora, todas mínimas:

| Biblioteca         | Para que serve                        | De onde vem                  |
| ------------------ | ------------------------------------- | ---------------------------- |
| `esp_wifi`         | conectar e criar redes Wi-Fi          | ESP-IDF                      |
| `esp_http_server`  | receber requisições HTTP              | ESP-IDF                      |
| `nvs_flash`        | guardar configuração na flash         | ESP-IDF                      |
| `cJSON`            | montar e ler JSON                     | ESP-IDF                      |
| `mdns`             | responder por `hidrovolt.local`       | registro de componentes      |

Repare que quase tudo já vem no ESP-IDF. A única dependência externa é o `mdns`, e o [capítulo 6](06-rede-wifi-e-mdns.md) explica por que ela precisa ser declarada à parte.

**Por que cJSON e não uma biblioteca mais moderna?** Porque ele já vem no ESP-IDF, é escrito em C simples e ocupa poucos KB. Alternativas populares em C++ (como `nlohmann/json`) são elegantes mas pesadas: usam templates, exceções e alocação intensa — exatamente o que não cabe aqui. O preço do cJSON é ter que liberar memória à mão, e o projeto resolve isso com `unique_ptr` (veja `http/views.cpp`).

## O que é uma API HTTP

HTTP é o protocolo do navegador. Quando você digita um endereço, o navegador envia uma mensagem como:

```
GET /api/v1/telemetry HTTP/1.1
Host: hidrovolt.local
```

…e recebe de volta um código de status (`200` para "deu certo", `404` para "não existe") mais um conteúdo.

Uma **API** é a mesma coisa, mas com respostas feitas para programas em vez de pessoas: em vez de uma página bonita, vem **JSON**, um formato de texto que qualquer linguagem sabe ler:

```json
{ "reading": { "flow_lpm": 12.4, "pressure_bar": 2.3 } }
```

Este firmware oferece as duas coisas: uma página simples em `/` para você olhar, e endpoints em `/api/v1/...` para programas consumirem.

Os pedaços de uma requisição que aparecem no código:

- **método** — `GET` (ler), `PUT` (atualizar), `POST` (executar ação);
- **rota** — o caminho, como `/api/v1/telemetry`;
- **querystring** — parâmetros depois do `?`, como `?limit=20`;
- **cabeçalhos** — informações extras, como `X-Api-Key`;
- **corpo** — o conteúdo enviado, em JSON, nos métodos de escrita.

---

Próximo: [2. Mapa do projeto](02-mapa-do-projeto.md) — o que cada arquivo faz.
