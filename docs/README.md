# Documentação do Hidrovolt (C++)

Esta pasta explica **como o projeto funciona e por que cada decisão foi tomada**. Foi escrita supondo que você está começando em programação: os conceitos são explicados antes de serem usados, e nada é dado como óbvio.

Se algum trecho parecer difícil, provavelmente falta um conceito — o [glossário](10-glossario.md) tem os termos, e o [capítulo 1](01-conceitos-basicos.md) tem os fundamentos.

## Por onde começar

**Nunca mexeu com microcontrolador?** Leia na ordem: 1 → 2 → 3.

**Já programa, quer entender este projeto?** Comece pelo 3 (arquitetura) e depois o 4 (o que acontece quando liga).

**Só quer compilar e gravar?** Vá direto ao [README principal](../README.md); o capítulo 8 explica o que aqueles comandos fazem por baixo.

**Vai contribuir?** O [CONTRIBUTING.md](../CONTRIBUTING.md) tem as regras práticas; o capítulo 9 explica o raciocínio por trás delas.

## Capítulos

| #   | Documento                                            | O que responde                                                              |
| --- | ---------------------------------------------------- | --------------------------------------------------------------------------- |
| 1   | [Conceitos básicos](01-conceitos-basicos.md)         | O que é firmware, ESP32, ESP-IDF, o papel do C++ aqui e de cada biblioteca   |
| 2   | [Mapa do projeto](02-mapa-do-projeto.md)             | O que cada arquivo faz, um por um                                           |
| 3   | [Arquitetura](03-arquitetura.md)                     | Por que o código é dividido em camadas e o que cada uma pode fazer          |
| 4   | [Fluxo de boot](04-fluxo-de-boot.md)                 | O que acontece do momento em que liga até a API responder                   |
| 5   | [Camada HTTP](05-camada-http.md)                     | Como uma requisição vira resposta                                           |
| 6   | [Rede: Wi-Fi e mDNS](06-rede-wifi-e-mdns.md)         | Como ele conecta e por que responde em `hidrovolt.local`                    |
| 7   | [Dados: NVS e telemetria](07-dados-nvs-e-telemetria.md) | Onde a configuração é guardada e como as leituras são coletadas          |
| 8   | [Build e portabilidade](08-build-e-portabilidade.md) | Como compila e por que o mesmo código roda em vários chips                  |
| 9   | [Decisões](09-decisoes.md)                           | Cada escolha do projeto, com alternativas e consequências                   |
| 10  | [Glossário](10-glossario.md)                         | Termos técnicos explicados                                                  |

## Em uma frase

O Hidrovolt é um **firmware** — um programa que roda dentro de um chip ESP32 — que se conecta ao Wi-Fi, se anuncia na rede como `hidrovolt.local` e oferece uma **API HTTP** para consultar leituras de sensores e configurar o aparelho.

```mermaid
flowchart LR
    S["Sensores<br/>(hoje simulados)"] --> ESP["ESP32<br/>firmware Hidrovolt"]
    ESP -->|Wi-Fi| R((Roteador))
    R --> C["Navegador / app<br/>http://hidrovolt.local"]
```

## Sobre a versão em Rust

Existe um projeto irmão, o [hidrovolt-api](https://github.com/pedronicolasg/hidrovolt-api), que faz **a mesma coisa em Rust**. Os dois expõem a mesma API e seguem a mesma arquitetura em camadas.

Este aqui é a versão em C++ nativo, usando o ESP-IDF direto, sem camada intermediária. Onde as duas diferem por causa da linguagem ou do ecossistema, o capítulo [9 — Decisões](09-decisoes.md) registra o porquê.
