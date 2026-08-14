# 9. Decisões

Cada escolha estrutural do projeto, com a alternativa que foi descartada e o que se ganha e se perde. Nenhuma delas é neutra.

Este capítulo existe para que, daqui a um ano, ninguém precise adivinhar por que as coisas estão como estão — inclusive você.

---

## ESP-IDF nativo, e não Arduino

**Alternativa:** o core Arduino para ESP32, com `WiFi.h` e `WebServer.h`.

**Por quê:** Arduino é mais simples de começar, mas esconde o que está acontecendo. `WebServer` monta respostas em `String`, que fragmenta a heap; não há controle sobre pilha de task nem sobre limites de requisição; e a camada de compatibilidade adiciona flash e RAM que este projeto não quer gastar.

O ESP-IDF dá acesso direto ao que importa: tamanho de pilha, número de sockets, política de reconexão.

**Custo:** curva de aprendizado maior, e mais código para fazer o mesmo. Um servidor HTTP em Arduino são 5 linhas; aqui são `server.cpp` + `router.cpp` + `response.cpp`.

---

## C++ com exceções desligadas

**Alternativa:** C puro, ou C++ com exceções ligadas.

**Por quê:** C++ traz três coisas que valem muito aqui — destrutores (que garantem liberação de memória e destravamento de mutex nos caminhos de erro), `std::string`/`std::vector` (que eliminam uma classe inteira de bugs de buffer) e `std::optional` (que torna "pode não haver valor" explícito).

Exceções, porém, custam dezenas de KB de flash e memória extra em cada task. Num aparelho com 1500 KB de partição e algumas centenas de KB de RAM, isso é caro demais para o benefício.

**Custo:** sem `throw`, todo ponto de falha precisa ser checado à mão. É a razão de existir o `Result<T>`, e de o código ter mais `if (!x.ok()) return x.error();` do que teria com exceções.

---

## `Result<T>` em vez de códigos de erro

**Alternativa:** devolver `esp_err_t` em tudo, com o valor saindo por parâmetro de saída.

**Por quê:** com `esp_err_t` e parâmetro de saída, nada obriga quem chama a checar o retorno — e um valor não inicializado passa adiante silenciosamente. `Result<T>` guarda o valor **ou** o erro, nunca os dois, e obriga a passar por `ok()` para chegar ao valor.

**Custo:** um tipo próprio que quem chega precisa aprender. E ele carrega dois `std::optional`, o que gasta alguns bytes a mais que um código de erro puro — irrelevante nas dezenas de chamadas por segundo que a API recebe, mas seria relevante num laço apertado.

**Onde não usamos:** no boot. Lá, todo erro tem o mesmo destino (logar e decidir se continua), então `esp_err_t` do próprio IDF basta e mantém o código parecido com os exemplos oficiais.

---

## cJSON em vez de uma biblioteca C++ moderna

**Alternativa:** `nlohmann/json`, `ArduinoJson`.

**Por quê:** cJSON já vem no ESP-IDF (zero dependências novas), é C simples e ocupa poucos KB. `nlohmann/json` é muito mais agradável de usar, mas usa templates pesados, exceções (que estão desligadas) e alocação intensa.

**Custo:** API verbosa e gerenciamento manual de memória. Mitigamos com os `unique_ptr` de deletor customizado no topo de `views.cpp` — mas o risco de vazamento existe se alguém criar um `cJSON*` cru e esquecer.

---

## Buffer circular de tamanho fixo

**Alternativa:** uma lista que cresce conforme chegam amostras.

**Por quê:** alocar e liberar continuamente por semanas fragmenta a heap; uma alocação futura falha mesmo havendo bytes livres somados, e o sintoma aparece dias depois, longe da causa. Com tamanho fixo, o pior caso de memória é conhecido na hora de compilar.

**Custo:** o histórico é curto — 60 amostras a 2 s cobrem 2 minutos. Quem precisa de série longa tem que buscar periodicamente e guardar em outro lugar.

---

## Reconexão por eventos, não por laço de supervisão

**Alternativa:** uma task perguntando "ainda estou conectado?" a cada N segundos.

**Por quê:** o driver já publica um evento quando o link cai. Reagir a ele é imediato e não custa CPU enquanto nada acontece. Um laço gastaria ciclos para, na maior parte do tempo, descobrir que está tudo bem.

> Esta é uma diferença deliberada em relação à [versão em Rust](https://github.com/pedronicolasg/hidrovolt-api) deste projeto, que usa um laço de supervisão a cada 5 segundos. A API nativa de eventos do ESP-IDF torna o laço desnecessário aqui.

**Custo:** o fluxo fica espalhado entre o tratador de eventos e a função de start, o que é mais difícil de ler do que um laço linear. E o estado da rede precisa de mutex, já que é escrito por uma task e lido por outra.

---

## Tentativas limitadas no boot, infinitas depois

**Alternativa:** sempre limitado, ou sempre infinito.

**Por quê:** são situações diferentes. No boot, o aparelho precisa **poder desistir** para subir o AP de configuração — senão uma senha errada o deixaria inacessível para sempre. Depois que a conexão vingou uma vez, desistir seria errado: o roteador provavelmente só reiniciou.

A implementação é uma linha: `retries_ = 0` quando o IP chega.

**Custo:** o comportamento depende do histórico, o que é sutil. Um leitor desatento pode achar que há um limite fixo.

---

## Modo AP como fallback, não como configuração inicial obrigatória

**Alternativa:** exigir provisionamento pelo AP sempre, mesmo com credenciais embutidas.

**Por quê:** para um lote de aparelhos que vai para a mesma instalação, gravar as credenciais no build economiza uma etapa manual por unidade. O fallback continua existindo para quando a rede muda.

**Custo:** credenciais embutidas ficam no binário em texto puro. Quem tiver o `.bin` as extrai. Por isso o padrão é vazio e a documentação recomenda provisionar pela API em builds distribuídas.

---

## Chave de API opcional, e HTTP puro

**Alternativa:** HTTPS com `esp_https_server`, ou exigir chave sempre.

**Por quê:** TLS num ESP32 custa ~40 KB de RAM por conexão e exige gerenciar certificados — para um aparelho que fala com o app na mesma casa, o custo supera o ganho. A chave opcional cobre o caso "não quero que qualquer um na rede reinicie meu aparelho" sem atrapalhar quem só quer ligar e usar.

**Custo, e isto precisa ficar claro:** a chave viaja em texto puro. Ela protege contra **acesso casual**, não contra quem consegue capturar o tráfego. Para exposição além da rede local, o caminho é um proxy TLS na frente ou habilitar o `esp_https_server`.

---

## Views separadas dos modelos

**Alternativa:** serializar os structs de `domain/` diretamente.

**Por quê:** o modelo é interno e a view é contrato público. Sem a separação, renomear um campo interno quebraria todos os clientes. E há um caso concreto de segurança: `WifiCredentials` tem uma senha, que vazaria em `GET /api/v1/config` se o modelo fosse serializado direto.

**Custo:** duplicação aparente. Os campos da view repetem os do modelo, e quem adiciona um campo precisa lembrar dos dois lugares.

---

## Tabela de partições embutida

**Alternativa:** uma tabela customizada em `partitions.csv`.

**Por quê:** `SINGLE_APP_LARGE` dá 1500 KB ao aplicativo e cabe em módulos de 2 MB — o menor que se encontra em placas comuns. Usar a tabela embutida elimina um arquivo que pode divergir do build.

O `partitions.csv` da raiz **espelha** a tabela embutida e serve a ferramentas externas; o build não o lê. Se você trocar a tabela, atualize os dois e o `LIMIT` dos dois workflows.

**Custo:** sem espaço para OTA (atualização pelo ar), que exigiria duas partições de app. Adicionar OTA significa trocar a tabela e perder compatibilidade com módulos de 2 MB.

---

## `app_main` termina em vez de entrar em laço

**Alternativa:** um `while (true) { vTaskDelay(...); }` no fim.

**Por quê:** não há nada para fazer nesse laço. Todas as tasks que importam já estão rodando. Terminando, o FreeRTOS devolve a memória da pilha da task principal — alguns KB que ficam disponíveis para o resto.

**Custo:** surpreende quem vem de programação de PC e acha que o programa acabou. Por isso há um comentário explicando, e uma linha de log dizendo exatamente isso.

---

## Sem testes automatizados no CI

**Alternativa:** montar uma suíte de testes de host.

**Por quê:** quase todo arquivo inclui headers do ESP-IDF, que só compilam para os alvos ESP. Não dá para rodar `main/` inteiro no PC, e testes no hardware exigiriam uma placa conectada ao runner.

**Custo, e é real:** a lógica que tem casos de borda — o buffer circular, `validate()`, `sanitize_hostname()` — não tem rede de segurança automática. Uma regressão ali passaria pelo CI.

**Mitigação:** essas funções vivem em `domain/` e em partes puras de `services/`, justamente para que **possam** ser testadas fora do hardware. O caminho está descrito na seção _Testes_ do [CONTRIBUTING.md](../CONTRIBUTING.md), e PRs nessa direção são bem-vindos.

---

## CI compila dois chips, release compila seis

**Por quê:** `esp32` e `esp32c3` cobrem Xtensa e RISC-V. Os outros compartilham uma dessas cadeias e o mesmo código-fonte — incluí-los triplicaria o tempo de CI sem cobrir código diferente. O release roda raro e produz o que as pessoas gravam, então lá vale compilar todos.

**Custo:** uma diferença específica de, digamos, `esp32s2` só apareceria no release. Se a sua mudança mexer em algo específico de chip, compile o alvo afetado localmente.

---

## Sem relógio sincronizado

**Alternativa:** SNTP, sincronizando com um servidor de tempo.

**Por quê:** o projeto assume que só a rede local existe. SNTP traria dependência de internet para uma funcionalidade que a maioria dos usos não precisa.

**Custo:** `uptime_ms` não serve para comparar dados entre aparelhos nem para saber quando algo aconteceu em termos absolutos.

**Se você precisar:** habilite SNTP em um serviço novo, adicione um campo `epoch_ms` à `Reading` e à view — mantendo `uptime_ms`, para não quebrar clientes existentes.

---

Anterior: [8. Build e portabilidade](08-build-e-portabilidade.md) · Próximo: [10. Glossário](10-glossario.md)
