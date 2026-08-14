# 8. Build e portabilidade

Este capítulo explica o que os comandos de build fazem por baixo, e por que o mesmo código roda em seis chips diferentes.

## Os comandos

```bash
idf.py set-target esp32c6
idf.py build
idf.py -p COM5 flash monitor
```

### `set-target`

Escolhe o chip. Roda uma vez por chip; trocar depois é só rodá-lo de novo.

Por baixo, ele:

1. apaga o `sdkconfig` atual e o gera de novo a partir do `sdkconfig.defaults`;
2. seleciona a cadeia de compilação certa (Xtensa ou RISC-V);
3. define a macro `CONFIG_IDF_TARGET` com o nome do chip.

**Atenção**: ele apaga o `sdkconfig`. Se você tinha ajustes feitos no `menuconfig`, eles se perdem. Ajustes que devem valer para todo mundo vão no `sdkconfig.defaults`, que é versionado.

### `build`

Compila tudo e produz `build/hidrovolt.bin` — a imagem que vai para a partição `factory`.

No primeiro build ele também baixa o componente `mdns` do registro para `managed_components/`.

### `flash monitor`

`flash` grava na placa; `monitor` abre o terminal serial para ver o log. Juntos no mesmo comando, você vê o boot logo após a gravação.

Para sair do monitor: `Ctrl+]`.

## O que o CMake faz

O ESP-IDF organiza código em **componentes**. Cada um tem um `CMakeLists.txt` que se declara com `idf_component_register`. Neste projeto há um componente só, o `main`:

```cmake
idf_component_register(
    SRCS "main.cpp" "app.cpp" ...
    INCLUDE_DIRS "."
    EMBED_TXTFILES "http/index.html"
    REQUIRES esp_wifi esp_http_server nvs_flash json ...
)
```

**`SRCS`** — todo `.cpp` precisa estar listado. Se você criar um arquivo novo e esquecer de adicioná-lo, ele simplesmente não é compilado, e o erro aparece como "undefined reference" no fim do build. É o tropeço mais comum de quem começa no ESP-IDF.

**`INCLUDE_DIRS "."`** — permite `#include "services/wifi.hpp"` a partir de qualquer arquivo, sempre relativo a `main/`. Sem isso, seriam caminhos como `"../../services/wifi.hpp"`, que quebram ao mover um arquivo.

**`REQUIRES`** — os componentes do IDF que usamos. O `mdns` não aparece porque vem do `idf_component.yml`, e o gerenciador o injeta sozinho.

### Embutindo o painel HTML

```cmake
EMBED_TXTFILES "http/index.html"
```

O arquivo é transformado em bytes dentro do binário. O linker cria dois símbolos apontando para o começo e o fim:

```cpp
extern "C" {
extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
}
```

`extern "C"` é necessário porque esses símbolos vêm do mundo C, sem os nomes decorados que o C++ usa.

O tamanho é `end - start - 1`; o `-1` descarta o `\0` final que `TXTFILES` acrescenta.

Isso evita precisar de um sistema de arquivos só para servir uma página — menos flash, menos código, menos coisa para dar errado.

## Configuração: Kconfig

As opções do projeto vivem em `main/Kconfig.projbuild` e aparecem em `idf.py menuconfig`, no menu "Hidrovolt".

```
config HV_HOSTNAME
    string "Nome mDNS do dispositivo"
    default "hidrovolt"
    help
        Nome anunciado na rede local...
```

Isso vira a macro `CONFIG_HV_HOSTNAME` no `sdkconfig.h`, lida em `config.hpp`:

```cpp
inline constexpr const char* kDefaultHostname = CONFIG_HV_HOSTNAME;
```

**Por que Kconfig e não um header editado à mão.** O menuconfig valida tipo e faixa, documenta cada opção no próprio menu, e a mudança de qualquer valor invalida o cache do build automaticamente. Um header editado à mão vira conflito de merge toda vez que duas pessoas gravam com credenciais diferentes.

## Portabilidade: um código, seis chips

| Chip      | Arquitetura | Suportado               |
| --------- | ----------- | ----------------------- |
| `esp32`   | Xtensa      | sim                     |
| `esp32s2` | Xtensa      | sim                     |
| `esp32s3` | Xtensa      | sim                     |
| `esp32c2` | RISC-V      | sim                     |
| `esp32c3` | RISC-V      | sim                     |
| `esp32c6` | RISC-V      | sim                     |
| `esp32h2` | RISC-V      | **não** — não tem Wi-Fi |

O que torna isso possível:

**1. Nenhum periférico específico aparece no código.** Não há GPIO, canal de ADC, nem I2C em lugar nenhum. Esses números mudam entre chips, e um deles no meio da lógica funcionaria num e falharia no seguinte.

É por isso que `SimulatedSensor` existe: um driver real precisaria fixar pino e canal. A porta `SensorPort` é o ponto onde essa escolha entra, e ela é feita em `app.cpp`, isolada de todo o resto.

**2. Só `services/` fala com o ESP-IDF.** Toda dependência de plataforma está concentrada numa pasta.

**3. O chip se identifica sozinho.**

```cpp
inline constexpr const char* kChip = CONFIG_IDF_TARGET;
```

O `set-target` define essa macro. O firmware sabe em qual chip está rodando sem nenhuma variável de ambiente, sem argumento de linha de comando e sem chance de errar.

> Se você conhece a [versão em Rust](https://github.com/pedronicolasg/hidrovolt-api) deste projeto, esta é uma diferença notável: lá é preciso manter em sincronia uma variável `MCU` e o *target triple* do compilador, porque `esp32c2` e `esp32c3` compartilham o mesmo triple e ele sozinho não identifica o chip. No ESP-IDF nativo, o problema não existe.

### Por que `esp32h2` não entra

Ele não tem rádio Wi-Fi — foi feito para Thread e Zigbee. O build falha ao tentar ligar o `esp_wifi`, o que é o comportamento desejado: erro claro na hora de compilar, em vez de um firmware que sobe e nunca conecta.

## Tamanho do binário

A partição `factory` tem **1500 KB** (`0x177000`), da tabela `CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE`. Escolhemos essa tabela porque cabe em módulos com apenas 2 MB de flash — o menor que se encontra em placas ESP32 comuns.

Se o binário passar do limite, a gravação falha. Para conferir:

```bash
idf.py size
```

As configurações que seguram o tamanho estão no `sdkconfig.defaults`:

```
CONFIG_COMPILER_OPTIMIZATION_SIZE=y      # otimiza para tamanho (-Os)
CONFIG_COMPILER_CXX_EXCEPTIONS=n         # exceções custam dezenas de KB
CONFIG_COMPILER_CXX_RTTI=n               # idem
```

**Exceções e RTTI desligados** são a economia mais significativa, e a razão de o projeto usar `Result<T>` em vez de `throw`. Não é preferência de estilo: é o que cabe.

## O que não vai para o Git

```
build/                  artefatos de compilação
sdkconfig               configuração local da sua máquina
managed_components/     componentes baixados do registro
dependencies.lock       versões resolvidas
```

Todos são **gerados**. Qualquer pessoa reproduz tudo a partir de `sdkconfig.defaults` e `idf_component.yml`, que são versionados.

O `sdkconfig` fica de fora porque ele contém o chip escolhido — se fosse versionado, o `set-target` de cada pessoa geraria um diff enorme e conflitante.

## CI

Dois workflows, em `.github/workflows/`:

**`ci.yml`** roda em todo push e PR. Um job confere a formatação (falha em segundos) e outro compila para `esp32` e `esp32c3`.

Só dois chips, e não seis: eles cobrem as duas arquiteturas (Xtensa e RISC-V), e os demais compartilham uma dessas cadeias e o mesmo código-fonte. Incluí-los triplicaria o tempo sem cobrir código diferente.

O preço dessa escolha: uma diferença específica de, digamos, `esp32s2` passaria batido. Se a sua mudança mexer em algo específico de chip, compile o alvo afetado localmente e diga isso no PR.

**`release.yml`** roda ao empurrar uma tag `v*`. Compila os **seis** chips, confere o orçamento de flash e anexa os binários graváveis à release — para que quem só quer usar o aparelho não precise instalar o ESP-IDF inteiro.

Os dois conferem o tamanho contra o limite da partição. Isso transforma "não grava e ninguém sabe por quê" num erro de CI com o número exato.

---

Anterior: [7. Dados: NVS e telemetria](07-dados-nvs-e-telemetria.md) · Próximo: [9. Decisões](09-decisoes.md)
