# 2. Mapa do projeto

Este capítulo percorre **cada arquivo**, dizendo o que faz e por que existe. Use-o como referência: você não precisa ler tudo de uma vez.

## Visão geral

```
hidrovolt-apicpp/
├── CMakeLists.txt          receita de build do projeto
├── sdkconfig.defaults      configurações do ESP-IDF
├── partitions.csv          mapa da memória flash (referência)
├── .clang-format           regras de formatação do código
├── main/                   TODO o código-fonte
├── docs/                   esta documentação
└── .github/workflows/      automação (compilar e testar na nuvem)
```

Todo o código está em `main/`. No ESP-IDF, um projeto é feito de "componentes"; `main` é o componente principal e, num projeto deste tamanho, o único necessário.

## Arquivos da raiz

### `CMakeLists.txt`

O CMake é o sistema que decide **o que compilar e em que ordem**. Este arquivo é curto de propósito: ele só declara a versão do firmware e chama a infraestrutura do ESP-IDF.

A linha que mais importa:

```cmake
set(PROJECT_VER "0.1.0")
```

O ESP-IDF grava essa string no cabeçalho da imagem, e o firmware a lê em tempo de execução com `esp_app_get_description()->version`. É por isso que a versão **não** aparece escrita à mão em nenhum `.cpp` — um lugar só para mudar.

### `sdkconfig.defaults`

Configurações do ESP-IDF que valem para todo mundo: tamanho das partições, tamanho das pilhas das tasks, se exceções de C++ estão ligadas, nível de log.

No primeiro build, o `idf.py` lê este arquivo e gera um `sdkconfig` — que é **local da sua máquina** e não vai para o Git. A fonte da verdade compartilhada é o `.defaults`.

Se você mudar algo pelo `idf.py menuconfig` e quiser que valha para todos, copie a linha para cá.

### `partitions.csv`

Um mapa de como os megabytes da flash são divididos: uma parte para a configuração (`nvs`), uma para calibração do rádio (`phy_init`), uma para o programa (`factory`).

**O build não lê este arquivo.** Ele usa uma tabela embutida escolhida no `sdkconfig.defaults`. Este CSV existe para ferramentas externas e para você conseguir consultar os offsets sem abrir o menuconfig. Se você trocar a tabela, atualize os dois.

### `.clang-format`

Regras de formatação: quantas colunas, onde quebrar linha, como indentar. Existe para que "estilo" nunca vire assunto de revisão de código — o CI roda a ferramenta e a máquina decide.

## `main/` — a raiz do código

### `main.cpp`

O ponto de entrada. Num programa de PC a função inicial é a `main`; no ESP-IDF é a **`app_main`**, chamada depois que o bootloader carregou a imagem e o FreeRTOS já está rodando.

Ela faz três coisas:

1. chama `hidrovolt::app::run()`;
2. se der erro fatal, loga e reinicia após 5 segundos;
3. se der certo, **termina**.

O ponto 3 costuma assustar quem vem de programação de PC: "o programa acabou?". Não. Tudo que importa já está rodando em outras tasks — o servidor HTTP, a amostragem, os eventos de Wi-Fi. O FreeRTOS apenas apaga a task principal e devolve a memória da pilha dela. Um laço infinito vazio ali só gastaria CPU.

O `extern "C"` na declaração é necessário porque quem chama `app_main` é código C, e o C++ modifica os nomes das funções internamente. Sem ele, o linker não encontraria a função.

### `app.cpp` / `app.hpp`

O **composition root**: o único arquivo que enxerga todas as camadas e as conecta.

A ideia por trás: se as camadas não se conhecem entre si (e não devem), alguém precisa apresentá-las. Este arquivo constrói cada peça, decide qual implementação concreta usar — qual sensor, por exemplo — e as monta na ordem certa.

Efeito prático: **para entender como o sistema sobe, basta ler um arquivo.**

### `config.hpp`

A ponte única entre as opções do `menuconfig` (macros `CONFIG_HV_*`) e o código.

Nenhum outro arquivo lê essas macros. Assim, renomear uma opção quebra um lugar só, e você consegue ver todas as configurações do projeto numa tela.

### `Kconfig.projbuild`

Declara as opções que aparecem em `idf.py menuconfig`, no menu "Hidrovolt": hostname, credenciais, chave de API, intervalo de amostragem.

Cada opção tem um texto de ajuda que aparece no próprio menu — é documentação que vive onde a pessoa está mexendo.

### `error.hpp` / `error.cpp`

Define `ApiError` (um erro que sabe virar resposta HTTP) e `Result<T>` (um valor **ou** um erro).

Este arquivo existe porque **exceções estão desligadas**. Sem `throw`, uma função que pode falhar precisa devolver as duas possibilidades, e `Result<T>` é como isso é representado. O [capítulo 5](05-camada-http.md) mostra o padrão em uso.

### `state.hpp`

O `AppState`: o pacote com tudo que os handlers HTTP precisam — identidade do aparelho, telemetria, configuração e Wi-Fi.

Os membros são **referências**, não cópias: `AppState` não é dono de nada. Os objetos reais vivem em `app.cpp` e duram enquanto o aparelho estiver ligado.

## `main/domain/` — o vocabulário do problema

Esta pasta descreve **o que as coisas são**, sem nenhuma menção a hardware, rede ou HTTP. Nenhum arquivo aqui inclui um header do ESP-IDF — e essa regra é verificável só de olhar os `#include`.

### `device.hpp`

- **`DeviceIdentity`** — quem é este aparelho: nome, hostname, URL, serial, MAC, chip, versão. Montado uma vez no boot e nunca alterado.
- **`SystemSnapshot`** — um retrato do sistema no instante da consulta: memória livre, uptime, motivo do último reset. Ao contrário da identidade, cada campo muda com o tempo, por isso é montado a cada requisição.

### `network.hpp` / `network.cpp`

- **`NetworkMode`** — os dois modos possíveis: `kStation` (entra na sua rede, como um celular) e `kAccessPoint` (cria a própria rede, modo de socorro).
- **`NetworkStatus`** — modo, SSID, IP, conectado ou não.
- **`WifiCredentials`** — SSID e senha, com a função `validate()`.

A validação mora aqui, e não no controller, porque as regras (SSID até 32 bytes, senha WPA2 de 8 a 63 caracteres) vêm do padrão 802.11 — valem independentemente de terem chegado por HTTP.

Repare no que este tipo **não** tem: nenhuma função de impressão. É de propósito, para que ninguém logue a estrutura inteira por acidente e vaze a senha.

### `telemetry.hpp`

- **`Reading`** — uma amostra com todos os canais medidos no mesmo instante. É um tipo trivial de propósito: cabe em 32 bytes e pode ser copiado sem alocar memória.
- **`SensorPort`** — a **porta**: o contrato "sei entregar uma leitura quando perguntado".

`SensorPort` é uma classe com método virtual puro, o que em C++ significa "quem herdar disto é obrigado a implementar". A task de amostragem conhece só o contrato, nunca a implementação — é isso que permite trocar o sensor simulado por hardware real mexendo em uma linha.

## `main/services/` — onde as coisas acontecem

A única camada que fala com o ESP-IDF.

### `system.cpp`

Informações e controle do chip: uptime, memória livre, número de núcleos, motivo do último reset, MAC, versão do IDF, e o reinício agendado.

O reinício tem um atraso de 500 ms de propósito: sem ele, o chip reiniciaria antes de terminar de enviar a resposta HTTP, e quem chamou veria a conexão cair em vez de uma confirmação.

O MAC merece atenção: ele é único de fábrica, o que o torna a base natural para o número de série do aparelho. Os últimos 6 dígitos viram o sufixo que distingue dois Hidrovolts na mesma bancada.

### `storage.cpp`

O repositório de configuração sobre a **NVS** (a área da flash que sobrevive a reinícios).

O resto do código pede "as credenciais" e não sabe que existe flash, chave ou namespace por trás. A ordem de precedência está aqui: NVS → embutido no build → nada.

Também mora aqui o `sanitize_hostname`, que normaliza e valida um nome de host. As regras vêm do DNS: um nome fora delas simplesmente não seria resolvido, e o aparelho ficaria inacessível pelo `.local`.

### `wifi.cpp`

A conexão. Tenta entrar na rede configurada; se não conseguir em 5 tentativas ou 20 segundos, cria a própria rede para você configurá-lo.

A reconexão é **dirigida por eventos**: o driver avisa quando o link cai, e o tratador manda reconectar. Não há laço perguntando de tempos em tempos.

### `mdns.cpp`

O responder que dá ao aparelho o nome `hidrovolt.local`. Detalhado no [capítulo 6](06-rede-wifi-e-mdns.md).

### `telemetry.cpp`

Duas peças: o **buffer circular** que guarda as últimas N amostras, e a **task** que pergunta ao sensor de tempos em tempos.

O buffer é alocado uma vez, no construtor, e nunca cresce — decisão explicada no [capítulo 7](07-dados-nvs-e-telemetria.md).

### `sensors.cpp`

O `SimulatedSensor`, que gera leituras plausíveis oscilando em torno de valores típicos de uma bomba d'água.

Ele é simulado **de propósito**, não por preguiça: um driver real precisa fixar um GPIO e um canal de ADC, e esses números mudam entre ESP32, C3 e S3. Fixar um aqui quebraria a portabilidade que o resto do firmware sustenta.

## `main/http/` — o transporte

### `server.cpp`

Sobe o servidor e define seus **limites de recursos**: quanta pilha, quantos sockets, quantas rotas cabem.

Separado do `router.cpp` de propósito: aqui ficam decisões sobre recursos, lá ficam decisões sobre contrato. São coisas que mudam por motivos diferentes.

### `router.cpp`

A tabela de rotas: um lugar só para responder "quais endpoints existem?".

Também é onde o painel HTML embutido é servido. **A ordem de registro importa** — explicado no [capítulo 5](05-camada-http.md).

### `response.cpp`

O caminho único de saída. Define `Payload` (código HTTP + corpo) e `dispatch`, por onde toda resposta passa.

### `request.cpp`

Leitura segura do que vem de fora: corpo, querystring, cabeçalhos — sempre com limite.

### `middleware.cpp`

A guarda da chave de API. Chamada como primeira linha de todo controller que muda estado.

### `views.cpp`

As formas que a API expõe ao mundo, montadas com cJSON.

### `controllers/`

Um arquivo por área: `health`, `device`, `system`, `telemetry`, `settings`. Cada controller recebe a requisição, chama um serviço e devolve uma view.

### `index.html`

O painel, embutido no binário pelo CMake. Cada byte aqui ocupa flash, então não há framework, imagem nem fonte externa — só HTML, um punhado de CSS e ~30 linhas de JavaScript que consomem a própria API.

---

Anterior: [1. Conceitos básicos](01-conceitos-basicos.md) · Próximo: [3. Arquitetura](03-arquitetura.md)
