# 3. Arquitetura

Este capítulo explica **por que o código está dividido do jeito que está**, e o que cada camada pode ou não fazer.

## O problema que as camadas resolvem

Imagine que todo o firmware estivesse num arquivo só. Ele funcionaria — projetos assim existem aos montes. Os problemas aparecem depois:

- para trocar o sensor simulado por um real, você precisa achar as leituras no meio do código de rede;
- para entender por que um endpoint responde 400, precisa ler o arquivo inteiro;
- para rodar no `esp32c3` em vez do `esp32`, descobre que o número do GPIO está no meio da função que monta JSON.

Dividir em camadas é uma aposta: **paga-se um pouco mais de cerimônia agora para que cada mudança futura fique contida num lugar só.**

## As três camadas

```mermaid
flowchart TD
    H["http/<br/>controllers, views, router"]
    S["services/<br/>wifi, mdns, storage, telemetry, sensors"]
    D["domain/<br/>Reading, WifiCredentials, DeviceIdentity"]
    I["ESP-IDF<br/>esp_wifi, nvs, httpd"]

    H --> S
    H --> D
    S --> D
    S --> I
```

As setas apontam só para baixo. Isso significa:

- `http/` **pode** usar `services/` e `domain/`;
- `services/` **pode** usar `domain/`;
- `domain/` **não conhece ninguém**.

E, crucialmente: só `services/` toca no ESP-IDF.

### `domain/` — o vocabulário

É onde estão os conceitos do problema: o que é uma leitura, o que é uma credencial de Wi-Fi, o que é a identidade do aparelho.

Esta camada não inclui nenhum header do ESP-IDF e não sabe que existe HTTP. É a mais estável do projeto: esses conceitos não mudam porque você trocou de chip ou de protocolo.

Um teste rápido de que a regra está sendo seguida: abra qualquer arquivo de `domain/` e olhe os `#include`. Só deve haver coisas da biblioteca padrão do C++ (`<string>`, `<optional>`, `<cstdint>`).

Isso tem um benefício concreto: `domain/` **compila no seu PC**, com um `g++` comum. É a única parte do firmware que dá para testar sem hardware.

### `services/` — onde as coisas acontecem

É a camada que faz: conecta no Wi-Fi, grava na flash, lê o relógio interno, amostra sensores.

E é a **única** que fala com o ESP-IDF. Essa regra é o que permite o mesmo código rodar em seis chips diferentes — toda a dependência de plataforma está concentrada aqui.

### `http/` — o transporte

Recebe requisições, chama services, devolve JSON. Não decide nada sobre o negócio.

Se você encontrar uma regra de negócio dentro de um controller (por exemplo, "senha precisa ter 8 caracteres"), ela está no lugar errado — pertence a `domain/`.

## Como isso mapeia para MVC

O projeto se descreve como MVC, que é o vocabulário mais conhecido. A correspondência:

| MVC            | Aqui                                     |
| -------------- | ---------------------------------------- |
| **Model**      | `domain/` + `services/`                  |
| **View**       | `http/views.cpp` + `http/response.cpp`   |
| **Controller** | `http/controllers/`                      |

O Model está partido em dois porque um firmware tem dois tipos de "modelo": os **dados** (`domain/`) e as **operações** sobre eles (`services/`). Juntá-los daria arquivos que fazem duas coisas.

Um detalhe que diferencia do MVC de aplicações web: aqui a **View não gera HTML**, gera JSON. A página em `/` é um arquivo estático embutido no binário, que busca os dados pela própria API. O aparelho não monta HTML dinamicamente — isso gastaria RAM que ele não tem.

## Por que a View existe se o Model já tem os dados

Esta é a dúvida mais comum ao mexer no projeto pela primeira vez. `Reading` já tem todos os campos. Por que não serializá-lo direto e pular `views.cpp`?

Porque **o modelo é interno e a view é contrato público**.

No dia em que você renomear `flow_lpm` para `vazao` no modelo, todo cliente lá fora quebraria junto — o app no celular, o painel, o script de alguém. Com a view no meio, o modelo muda livremente e o contrato só muda quando você **decide** mudá-lo.

Há um caso concreto e mais grave neste projeto:

```cpp
struct WifiCredentials {
    std::string ssid;
    std::string password;   // <- segredo
};
```

Se `GET /api/v1/config` respondesse o modelo direto, a senha do Wi-Fi do usuário iria para a rede em texto puro. A view expõe apenas:

```json
{ "wifi_ssid": "minha-rede", "wifi_provisioned": true }
```

O fato de existir uma configuração é público. O valor, nunca.

## A porta do sensor

`SensorPort` é o mecanismo que mantém o firmware independente de hardware:

```cpp
class SensorPort {
public:
    virtual ~SensorPort() = default;
    virtual std::optional<Reading> sample(uint64_t uptime_ms) = 0;
};
```

Isso é um **contrato**: "quem quiser ser fonte de leituras precisa saber entregar uma `Reading` quando perguntado". O `= 0` significa que a classe não implementa o método — quem herdar é obrigado a fazê-lo.

A task de amostragem recebe um `SensorPort` e nunca sabe qual é:

```cpp
const auto reading = context->sensor->sample(system::uptime_ms());
```

Trocar o sensor simulado por um driver real é uma linha em `app.cpp`. A task, o buffer, os controllers e as views não mudam.

Esse padrão tem nome — **inversão de dependência** — e a intuição é: em vez de a task de amostragem depender de um sensor específico, os dois dependem de um contrato no meio. Quem escolhe a implementação é quem monta o sistema, não quem a usa.

## O composition root

Se as camadas não se conhecem, alguém precisa apresentá-las. É o `app.cpp`.

Ele é o único arquivo que enxerga tudo, e sua função é montar as peças na ordem certa e **entregá-las** a quem vai usá-las:

```cpp
services::start_sampler(telemetry,
                        std::make_unique<services::SimulatedSensor>(),
                        config::kTelemetryIntervalMs);
```

Repare que a task de amostragem **recebe** o sensor pronto, em vez de criá-lo. Se ela o criasse, ficaria amarrada àquele tipo, e trocar o sensor exigiria editar a task.

Essa técnica se chama **injeção de dependência**, e o resultado prático é que a ordem em que o sistema sobe cabe em um arquivo que você lê de cima para baixo.

## As três regras

Se você lembrar de três coisas deste capítulo, que sejam estas:

**1. Só `services/` fala com o ESP-IDF.**
Se `esp_wifi.h` aparecer num controller, a lógica vira refém do framework.

**2. `domain/` não inclui nada do ESP-IDF.**
Se um tipo de domínio precisa do IDF, provavelmente é um serviço disfarçado.

**3. Nada de GPIO ou canal de ADC fora de um ponto de extensão explícito.**
Pinagem varia entre chips. Um `GPIO_NUM_4` no meio da lógica funciona num chip e falha em silêncio no seguinte.

## Onde a arquitetura custa caro

Nenhuma decisão é de graça, e vale dizer o preço desta:

- **Mais arquivos.** Um endpoint novo toca 4 ou 5 arquivos. Num projeto de arquivo único seriam 10 linhas num lugar só.
- **Indireção.** Para seguir uma requisição do começo ao fim você pula entre router, dispatch, controller, service e view.
- **Cerimônia em coisas simples.** `GET /api/v1/health` passa por toda a estrutura para devolver seis campos.

A aposta é que isso se paga quando o projeto cresce: quando houver sensores reais, mais endpoints e mais gente mexendo. Para um firmware que só pisca um LED, seria exagero — e a honestidade exige dizer isso.

---

Anterior: [2. Mapa do projeto](02-mapa-do-projeto.md) · Próximo: [4. Fluxo de boot](04-fluxo-de-boot.md)
