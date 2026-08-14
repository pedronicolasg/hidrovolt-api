# 10. Glossário

Termos que aparecem no código e na documentação, em ordem alfabética.

---

**ADC** — *Analog-to-Digital Converter*. Circuito que transforma uma tensão elétrica num número. É como um sensor analógico (de pressão, por exemplo) vira um valor legível pelo programa. Os canais e pinos disponíveis mudam entre chips — motivo de o projeto não fixar nenhum.

**AP (Access Point)** — modo em que o ESP32 **cria** uma rede Wi-Fi, como um roteador. Aqui é o modo de socorro, usado quando não há credenciais válidas.

**API** — conjunto de endpoints que um programa oferece para outros programas. Responde em JSON em vez de páginas.

**app_main** — a função onde o nosso código começa a rodar no ESP-IDF, equivalente à `main` de um programa comum.

**Bootloader** — programa pequeno que roda antes do firmware, encontra a imagem na flash, confere se é válida e a carrega.

**Buffer circular** — estrutura que guarda as últimas N coisas: ao encher, a mais antiga é sobrescrita. Ver [capítulo 7](07-dados-nvs-e-telemetria.md).

**cJSON** — biblioteca em C, incluída no ESP-IDF, para montar e ler JSON.

**clang-format** — ferramenta que formata código C++ segundo regras de um arquivo `.clang-format`. O CI a usa para que estilo nunca seja assunto de revisão.

**CMake** — sistema que decide o que compilar e em que ordem. O ESP-IDF o usa por baixo do `idf.py`.

**Composition root** — o único lugar do programa que enxerga todas as camadas e as conecta. Aqui é o `app.cpp`.

**CORS** — regra dos navegadores que controla se uma página de um endereço pode chamar uma API de outro. Os cabeçalhos que a liberam são adicionados em `response.cpp`.

**DHCP** — protocolo pelo qual o roteador entrega um IP a quem entra na rede. É por ele que o IP do ESP32 pode mudar — e o motivo de o mDNS existir.

**Endpoint** — uma rota da API, como `GET /api/v1/telemetry`.

**Event group** — mecanismo do FreeRTOS em que uma task dorme esperando certos bits serem ligados por outra. Usado para esperar a conexão Wi-Fi inicial.

**esp_err_t** — o tipo de retorno de erro do ESP-IDF. `ESP_OK` significa sucesso; qualquer outro valor é um código de erro, legível com `esp_err_to_name()`.

**ESP-IDF** — *Espressif IoT Development Framework*. O kit oficial de desenvolvimento para ESP32: compilador, bibliotecas, FreeRTOS e a ferramenta `idf.py`.

**Firmware** — programa que roda direto no aparelho, sem sistema operacional embaixo. Ver [capítulo 1](01-conceitos-basicos.md).

**Flash** — memória permanente do chip, onde ficam o firmware e a configuração. Sobrevive ao desligamento; tem número limitado de escritas.

**FreeRTOS** — o escalonador que permite várias tasks rodarem "ao mesmo tempo" no chip. Vem junto com o ESP-IDF.

**GPIO** — *General Purpose Input/Output*. Um pino do chip que pode ser lido ou escrito. A numeração muda entre chips — motivo de nenhum aparecer no código.

**Handler** — função chamada quando algo acontece: uma requisição HTTP chega, ou um evento de Wi-Fi é publicado.

**Heap** — a memória usada por alocações dinâmicas (`new`, `std::string` que cresce). Diferente da pilha, ela pode **fragmentar** com o tempo — motivo de o projeto evitar alocações repetidas.

**Idempotente** — operação que, repetida, dá o mesmo resultado. `GET` é idempotente; `POST /system/reboot` não.

**idf.py** — a ferramenta de linha de comando do ESP-IDF: `set-target`, `build`, `flash`, `monitor`, `menuconfig`.

**Injeção de dependência** — entregar a um objeto o que ele precisa, em vez de deixá-lo criar sozinho. É o que permite trocar o sensor em uma linha. Ver [capítulo 3](03-arquitetura.md).

**JSON** — formato de texto para dados estruturados, entendido por qualquer linguagem.

**Kconfig** — sistema de configuração do ESP-IDF. Define as opções que aparecem em `idf.py menuconfig` e viram macros `CONFIG_*`.

**Linker** — etapa final da compilação, que junta os pedaços compilados num binário. É ele que cria os símbolos `_binary_index_html_start` do painel embutido.

**MAC** — endereço único de fábrica da interface de rede. Aqui vira o número de série do aparelho.

**mDNS** — *multicast DNS*. DNS sem servidor: o aparelho responde por `hidrovolt.local` quando alguém pergunta na rede. Ver [capítulo 6](06-rede-wifi-e-mdns.md).

**menuconfig** — a interface de texto (`idf.py menuconfig`) onde se configuram as opções do Kconfig.

**Middleware** — código que roda entre a chegada da requisição e o controller. Aqui, a guarda da chave de API.

**Multicast** — envio de uma mensagem para vários destinatários de uma vez. O mDNS depende dele, e algumas redes o bloqueiam.

**Mutex** — *mutual exclusion*. Trava que garante que só uma task por vez entre num trecho de código. Necessário quando duas tasks mexem no mesmo dado.

**MVC** — *Model–View–Controller*. Forma de organizar código separando dados, apresentação e coordenação. Ver [capítulo 3](03-arquitetura.md).

**NVS** — *Non-Volatile Storage*. Área da flash onde o ESP32 guarda pares chave/valor que sobrevivem a reinícios. Ver [capítulo 7](07-dados-nvs-e-telemetria.md).

**OTA** — *Over-The-Air*. Atualizar o firmware pela rede, sem cabo. **Não implementado** neste projeto: exigiria duas partições de app.

**Partição** — divisão da flash com finalidade própria: `nvs` para configuração, `factory` para o programa. Ver `partitions.csv`.

**Payload** — no código, a resposta pronta: código HTTP + corpo JSON. Em HTTP em geral, o conteúdo de uma mensagem.

**Pilha (stack)** — memória que cada task usa para variáveis locais e chamadas de função. Tamanho definido na criação da task; estourá-la trava o aparelho.

**Porta (port)** — no sentido de arquitetura, uma interface que define um contrato sem dizer como cumpri-lo. `SensorPort` é a porta do sensor.

**Preflight** — requisição `OPTIONS` que o navegador envia antes de um `PUT` com cabeçalho customizado, perguntando se pode.

**Repositório (repository)** — objeto que esconde onde os dados são guardados. `SettingsRepository` esconde a NVS.

**RISC-V** — arquitetura de processador aberta, usada nos ESP32 mais novos (C2, C3, C6, H2).

**RTTI** — *Run-Time Type Information*. Recurso de C++ que permite descobrir o tipo de um objeto em tempo de execução (`dynamic_cast`). Desligado aqui por custo de tamanho.

**Serial (comunicação)** — o cabo USB pelo qual o firmware é gravado e o log é lido. `idf.py monitor` abre esse canal.

**SNTP** — protocolo para sincronizar o relógio com um servidor de tempo. Não usado; ver [capítulo 9](09-decisoes.md).

**SSID** — o nome de uma rede Wi-Fi.

**Station (STA)** — modo em que o ESP32 **entra** numa rede Wi-Fi existente, como um celular. Modo normal de operação.

**Task** — unidade de execução do FreeRTOS, equivalente a uma thread. Ver [capítulo 1](01-conceitos-basicos.md).

**TXT record** — metadados que acompanham um serviço anunciado por mDNS. Aqui carregam versão de firmware, chip e serial.

**unique_ptr** — ponteiro de C++ que libera sozinho a memória quando sai de escopo. Usado no projeto para garantir que as alocações do cJSON sejam liberadas, inclusive nos caminhos de erro.

**Uptime** — tempo desde que o aparelho ligou.

**View** — a forma pública de um dado, separada do modelo interno. Ver [capítulo 3](03-arquitetura.md).

**Watchdog** — mecanismo que reinicia o chip se uma task travar e parar de ceder tempo às outras.

**WPA2** — padrão de segurança de Wi-Fi. Exige senha de 8 a 63 caracteres — limite que aparece em `WifiCredentials::validate()`.

**Xtensa** — arquitetura de processador usada nos ESP32 mais antigos (esp32, S2, S3).

---

Anterior: [9. Decisões](09-decisoes.md) · [Voltar ao índice](README.md)
