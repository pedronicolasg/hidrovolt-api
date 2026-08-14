# Contribuindo

Obrigado pelo interesse. Este documento é autossuficiente: cobre o ambiente, como o código está organizado e por quê, as convenções que o projeto segue, e o que o CI vai cobrar do seu PR.

Se você está começando em programação, leia antes a [documentação em `docs/`](docs/) — ela explica os conceitos que este arquivo assume conhecidos.

## Ambiente

Instale o **ESP-IDF v5.0 ou superior** seguindo o [guia oficial](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/). É a única dependência.

Em cada terminal novo, carregue o ambiente:

```bash
. $HOME/esp/esp-idf/export.sh
```

```powershell
. $env:USERPROFILE\esp\esp-idf\export.ps1
```

Sem isso, `idf.py` não existe no PATH e o build reclama de compilador ausente.

### Primeiro build

```bash
idf.py set-target esp32
idf.py build
```

O `set-target` escolhe o chip e regenera o `sdkconfig` a partir do `sdkconfig.defaults`. Ele **apaga** o `sdkconfig` atual — se você tinha ajustes feitos no `menuconfig`, eles se perdem. Ajustes que devem valer para todo mundo vão no `sdkconfig.defaults`, que é versionado.

O primeiro build também baixa o componente `mdns` para `managed_components/`. Nem essa pasta nem o `sdkconfig` nem o `dependencies.lock` vão para o Git.

### Windows

Diferente da versão em Rust deste projeto, aqui **não há problema de caminho longo**: o ESP-IDF gera os artefatos em `build/`, dentro do próprio repositório, com caminhos curtos. Use o "ESP-IDF PowerShell" instalado pelo instalador oficial.

## Organização do código

```
main/
├── main.cpp           app_main: entrypoint; reinicia em falha fatal de boot
├── app.cpp            composition root: monta e injeta tudo
├── config.hpp         ponte única entre o Kconfig e o código
├── state.hpp          estado compartilhado pelos handlers HTTP
├── error.hpp          ApiError + Result<T>
├── Kconfig.projbuild  as opções que aparecem no menuconfig
├── domain/            modelos e portas
│   ├── device.hpp     DeviceIdentity, SystemSnapshot
│   ├── network.hpp    NetworkMode, NetworkStatus, WifiCredentials
│   └── telemetry.hpp  Reading, SensorPort
├── services/          regra de negócio e adaptadores do ESP-IDF
│   ├── wifi.cpp       station com fallback para AP + reconexão
│   ├── mdns.cpp       responder que atende por <hostname>.local
│   ├── storage.cpp    repositório de configuração sobre NVS
│   ├── system.cpp     uptime, heap, MAC, motivo do reset, reboot
│   ├── telemetry.cpp  buffer circular + task de amostragem
│   └── sensors.cpp    implementação simulada de sensor
└── http/              transporte
    ├── server.cpp     construção do httpd e seus limites
    ├── router.cpp     tabela de rotas
    ├── response.cpp   Payload e o dispatch (saída única)
    ├── request.cpp    leitura de corpo e query string
    ├── middleware.cpp guarda de X-Api-Key
    ├── views.cpp      as formas expostas pela API
    ├── index.html     painel embutido no binário
    └── controllers/   health, device, system, telemetry, settings
```

### As camadas

As dependências apontam só para baixo: `http/` pode usar `services/` e `domain/`; `services/` pode usar `domain/`; `domain/` não conhece ninguém.

**`domain/`** é o vocabulário do problema — o que é uma leitura, o que é uma credencial de Wi-Fi. Não inclui nenhum header do ESP-IDF e não sabe que existe HTTP. É a camada mais estável: esses conceitos não mudam porque você trocou de chip ou de protocolo.

**`services/`** é onde as coisas acontecem, e a única camada que fala com o ESP-IDF: conectar no Wi-Fi, gravar na flash, ler o relógio interno, amostrar sensores.

**`http/`** recebe requisições, chama services, devolve JSON. Não decide nada sobre o negócio.

No vocabulário de MVC: o **Model** é `domain/` + `services/`, a **View** é `http/views.cpp` + `http/response.cpp`, e o **Controller** é `http/controllers/`.

### Por que `views.cpp` existe se os modelos já têm os dados

Dúvida comum ao mexer aqui pela primeira vez. `Reading` tem todos os campos, então por que não serializá-lo direto?

Porque **o modelo é interno e a view é contrato público**. No dia em que você renomear um campo do modelo, ou adicionar um campo interno de controle, todo cliente lá fora quebraria junto. Com a view no meio, o modelo muda livremente e o contrato só muda quando você decide mudá-lo.

Há um caso concreto no projeto: `WifiCredentials` tem uma senha. Se a API respondesse o modelo direto, a senha vazaria. A view expõe apenas `wifi_provisioned: true` — o fato de existir, nunca o valor.

### A porta do sensor

`SensorPort` é um contrato: "quem quiser ser fonte de leituras precisa saber entregar uma `Reading` quando perguntado".

```cpp
class SensorPort {
public:
    virtual ~SensorPort() = default;
    virtual std::optional<Reading> sample(uint64_t uptime_ms) = 0;
};
```

A task de amostragem só conhece a porta, nunca a implementação. É isso que faz a troca do sensor custar uma linha, e é isso que mantém o núcleo do firmware neutro em relação ao chip.

### As três regras

**1. Só `services/` fala com o ESP-IDF.**
Se `esp_wifi.h` aparecer num controller, a lógica vira refém do framework. Essa regra é o que permite o mesmo código rodar em 6 chips.

**2. `domain/` não inclui nada do ESP-IDF.**
Se um tipo de domínio precisa do IDF, provavelmente é um serviço disfarçado. Essa regra também é o que torna `domain/` compilável e testável no PC (ver _Testes_).

**3. Nada de GPIO, canal de ADC ou periférico fixo fora de um ponto de extensão explícito.**
Pinagem e canais variam entre ESP32, C3 e S3. Um `GPIO_NUM_4` escrito no meio da lógica funciona num chip e falha em silêncio no seguinte.

### O `app.cpp`

Se as camadas não se conhecem, alguém precisa conectá-las. É o `app.cpp`, o _composition root_: o único arquivo que enxerga tudo e monta as peças na ordem certa.

A decisão "qual sensor usar" é tomada lá e **entregue** a quem vai usá-la, em vez de a task de amostragem criar o próprio sensor e ficar amarrada a ele. Efeito prático: para entender a ordem em que o sistema sobe, basta ler um arquivo.

## Convenções

**Exceções estão desligadas. Use `Result<T>` e `esp_err_t`.**
`CONFIG_COMPILER_CXX_EXCEPTIONS=n` no `sdkconfig.defaults` não é enfeite: exceções custam dezenas de KB de flash e RAM por task. Sem elas, `throw` não existe. Regra prática: se está em `services/` e roda no boot, devolva `esp_err_t`; se está em `http/` e vira resposta, devolva `Result<Payload>`.

**Toda resposta sai pelo `dispatch`.** Não escreva resposta manualmente num controller. O caminho único garante cabeçalhos iguais, envelope de erro igual, uma linha de log por requisição, e — o mais importante — que um erro vire JSON em vez de derrubar a conexão, que é o comportamento padrão do servidor do ESP-IDF e um pesadelo de diagnosticar do lado do cliente.

**Erros do cliente têm código estável.** O campo `code` do envelope é contrato; a `message` é para humanos e pode mudar. Ao adicionar uma variante de `ApiError`, dê a ela um `code` que você não pretenda renomear.

**Todo dado que vem de fora tem limite.** O aparelho tem algumas centenas de KB de RAM: sem teto, uma única requisição esgota a memória e derruba o firmware. Use `request::read_body` com um máximo, e `request::query_size` com faixa para parâmetros numéricos. Trate a rede local como potencialmente hostil.

**Nada de alocação sem necessidade em caminho quente.** O buffer de telemetria é alocado uma vez, no boot, e nunca cresce. Um contêiner que cresce sob demanda fragmenta a heap ao longo de semanas ligado, e a falha aparece dias depois, longe da causa.

**Toda alocação do cJSON tem dono.** cJSON é biblioteca C: cada `cJSON_CreateObject` precisa de um `cJSON_Delete`, e cada `cJSON_PrintUnformatted` de um `cJSON_free`. Use os `unique_ptr` com deletor que já existem no topo de `views.cpp` em vez de liberar à mão — os caminhos de erro são justamente onde se esquece.

**Segredos nunca aparecem em log.** Logue o SSID, nunca a senha. `WifiCredentials` não tem função de impressão de propósito, para que ninguém logue a estrutura inteira por acidente. Se você criar um tipo que carregue segredo, faça o mesmo.

**O log é a única janela.** Não há tela nem depurador rodando no aparelho. Quando adicionar um caminho de falha, registre o suficiente para diagnosticá-lo à distância, com a informação que identifica o caso (qual SSID, qual chave, qual rota).

**Falha de componente não derruba o firmware.** Um sensor com defeito registra aviso e a task continua; um mDNS que não sobe vira aviso e o aparelho segue acessível pelo IP; uma NVS ilegível faz o aparelho subir no modo AP. O firmware é a ferramenta que você usaria para diagnosticar o defeito — ele precisa sobreviver ao defeito.

## Receitas

### Adicionando um endpoint

Na ordem:

1. modelo em `domain/`, se for um conceito novo;
2. a lógica em `services/`;
3. a forma da resposta em `http/views.cpp` (e a declaração em `views.hpp`);
4. o controller em `http/controllers/`, retornando `Result<Payload>`;
5. o handler e a linha na tabela `routes[]` de `http/router.cpp`;
6. a linha na tabela de endpoints do `README.md`.

Endpoints que mudam estado chamam `middleware::require_api_key` como primeira linha. Os de leitura não.

**Atenção à ordem no `router.cpp`**: o servidor do ESP-IDF percorre as rotas na ordem de registro e usa a primeira que casar. As rotas curinga `/*` — o preflight CORS e o 404 em JSON — ficam por último de propósito. Registrar uma rota nova depois delas faz com que ela nunca seja alcançada, e o sintoma é um 404 inexplicável num endpoint que "claramente existe".

Se você passar de 16 rotas, aumente `kMaxUriHandlers` em `http/server.cpp` junto — acima do limite, o registro falha e a rota simplesmente não responde.

Se o endpoint aceita corpo, leia com limite:

```cpp
auto body = request::read_body(request, kMaxBody);
if (!body.ok()) {
    return body.error();
}
```

### Trocando o sensor simulado por hardware real

`services/sensors.cpp` traz um `SimulatedSensor` de propósito: um driver real precisaria fixar pino e canal de ADC, e essas coisas mudam entre ESP32, C3 e S3 — quebrando a portabilidade que o resto do firmware sustenta.

Para ler hardware, herde de `SensorPort` e troque a instância em `app.cpp`:

```cpp
services::start_sampler(telemetry,
                        std::make_unique<MeuSensorReal>(ADC_UNIT_1, ADC_CHANNEL_4),
                        config::kTelemetryIntervalMs);
```

Nenhuma outra camada muda. Se o seu driver só funciona em alguns chips, isole-o atrás de `#if CONFIG_IDF_TARGET_ESP32` e mantenha o `SimulatedSensor` como fallback, para que o build continue passando nos demais alvos.

## Verificações

O CI roda dois jobs. Para reproduzir localmente:

```bash
clang-format --dry-run --Werror $(find main -name '*.cpp' -o -name '*.hpp')
```

```bash
idf.py set-target esp32 && idf.py build
```

Para corrigir a formatação em vez de só conferir:

```bash
clang-format -i $(find main -name '*.cpp' -o -name '*.hpp')
```

**A versão do clang-format importa.** Versões diferentes formatam o mesmo arquivo de jeitos ligeiramente diferentes. O CI usa a **22.1.8**, fixada em `ci.yml`. Se o seu `clang-format --version` divergir e o CI reprovar um arquivo que passa localmente, instale a mesma:

```bash
pip install clang-format==22.1.8
```

O job de build cobre `esp32` (Xtensa) e `esp32c3` (RISC-V). Os outros chips com Wi-Fi compartilham uma dessas duas cadeias de compilação e o mesmo código-fonte — incluí-los triplicaria o tempo de CI sem cobrir código diferente.

A contrapartida: uma diferença específica de chip que só apareça em, digamos, `esp32s2` passaria batido. Se a sua mudança mexer em algo específico de chip, compile para o alvo afetado localmente e diga isso no PR. O workflow de release compila todos os seis.

### Orçamento de flash

A partição `factory` tem 1500K (`0x177000`), da tabela embutida `CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE`, que cabe em módulos com apenas 2 MB de flash.

Se o binário passar do limite, a gravação falha. O CI verifica e falha com mensagem clara, mas confira localmente antes de abrir o PR se a sua mudança adicionou dependências:

```bash
idf.py size
```

O número que importa é o tamanho de `build/hidrovolt.bin` comparado a 1.536.000 bytes.

### Se precisar de mais espaço

Troque a opção no `sdkconfig.defaults` por outra tabela embutida do IDF e **atualize o `partitions.csv` para espelhá-la**, já que ferramentas externas usam o arquivo e os dois precisam concordar. Lembre também do `LIMIT` nos dois workflows.

Qualquer mudança aí muda a compatibilidade de hardware do projeto — registre no PR o que se ganha e o que se perde.

## Testes

**Não há testes automatizados no CI hoje**, e a razão é a de sempre em firmware: quase todo arquivo inclui headers do ESP-IDF, que só compilam para os alvos ESP. Não dá para rodar `main/` inteiro no PC.

Mas `domain/` é puro por regra, e partes de `services/` quase puras. Essas dá para compilar e testar no PC com um `g++` comum, e vale muito a pena: o buffer circular de telemetria, a validação de `WifiCredentials` e o `sanitize_hostname` são lógica com casos de borda, que roda em milissegundos fora do hardware.

Os candidatos naturais para uma suíte de host, se você quiser montá-la:

- `TelemetryStore` — índices do buffer circular ao dar a volta;
- `WifiCredentials::validate` — limites de tamanho do SSID e da senha;
- `sanitize_hostname` — hífen nas pontas, caracteres inválidos, caixa alta.

O caminho é criar um alvo CMake separado, fora do build do IDF, que compile só esses arquivos com stubs mínimos para `esp_log.h` e afins. PRs nessa direção são bem-vindos.

Enquanto isso, a validação é manual: rode no hardware e descreva no PR o que testou e em qual chip.

## Commits e PRs

- Um assunto por PR. Mudança de arquitetura e correção de bug em PRs separados.
- Descreva **o que foi testado e em qual chip** — é a informação que falta com mais frequência em PR de firmware.
- Se a mudança afeta o contrato da API, atualize a tabela de endpoints do `README.md` no mesmo PR.
- Se a mudança altera uma decisão estrutural (partições, camadas, dependências), explique no PR o que se ganha e o que se perde. Nenhuma delas é neutra.
- Não commite `sdkconfig`, `build/`, `managed_components/` nem `dependencies.lock`.

## Segurança

A API é HTTP puro e assume rede local confiável. A `HV_API_KEY`, quando compilada, protege contra acesso casual na LAN — **não** contra quem consegue capturar o tráfego, que a verá em texto puro. Para exposição além da rede local, o caminho é um proxy TLS na frente ou habilitar o `esp_https_server`.

Se você encontrar algo que permita, a partir da rede, escrever configuração ou reiniciar o dispositivo contornando o `X-Api-Key`, abra um Security advisory privado em vez de um PR público.
