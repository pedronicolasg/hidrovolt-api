# 7. Dados: NVS e telemetria

O aparelho lida com dois tipos de dado muito diferentes: a **configuração**, que precisa sobreviver a reinícios, e as **leituras**, que são muitas e descartáveis. Este capítulo explica como cada um é tratado.

| | Configuração | Telemetria |
| --- | --- | --- |
| Onde vive | flash (NVS) | RAM |
| Sobrevive ao reinício | sim | não |
| Volume | poucos bytes | uma amostra a cada 2 s |
| Escrita | rara (só quando o usuário muda) | constante |

Essa diferença dita as escolhas: flash tem número limitado de escritas, então configuração vai para lá; leituras vão para a RAM, num buffer que nunca cresce.

## NVS — a configuração

### O que é

NVS ("Non-Volatile Storage") é uma área da flash onde o ESP32 guarda pares chave/valor que sobrevivem a reinícios e até a regravações do firmware — ela fica numa partição separada da do programa.

Pense num dicionário persistente: `"wifi_ssid" → "minha-rede"`.

### Por que não um arquivo

O ESP-IDF tem sistemas de arquivos (SPIFFS, FAT), mas para três valores eles seriam exagero: ocupam mais flash, mais RAM e mais código. A NVS é feita exatamente para configuração pequena, faz nivelamento de desgaste sozinha e é resistente a queda de energia no meio de uma escrita.

### O repositório

`SettingsRepository` esconde a NVS do resto do código. Quem chama pede "as credenciais" e não sabe que existe flash, chave ou namespace por trás:

```cpp
std::optional<domain::WifiCredentials> wifi_credentials();
esp_err_t save_wifi_credentials(const domain::WifiCredentials& credentials);
std::string hostname();
esp_err_t set_hostname(const std::string& hostname);
```

O benefício de esconder: se um dia a configuração passar a vir de um arquivo ou de um servidor, só este arquivo muda.

### O protocolo de duas chamadas

Ler uma string da NVS exige um padrão que estranha à primeira vista:

```cpp
size_t length = 0;
esp_err_t err = nvs_get_str(handle_, key, nullptr, &length);   // 1: mede
...
std::vector<char> buffer(length);
err = nvs_get_str(handle_, key, buffer.data(), &length);        // 2: lê
```

A primeira chamada, com buffer nulo, informa **quanto espaço é necessário**. A segunda lê de fato. É assim que se lê uma string de tamanho desconhecido sem chutar um tamanho de buffer — e chutar é como se escrevem bugs de estouro de buffer.

O mesmo padrão aparece na leitura de cabeçalhos HTTP, em `request.cpp`.

### O commit

```cpp
nvs_set_str(handle_, key, value.c_str());
nvs_commit(handle_);
```

Sem o `commit`, o valor fica só em RAM e some no próximo reset — que é exatamente quando ele precisaria existir. É um erro fácil de cometer e difícil de notar: tudo parece funcionar até o aparelho reiniciar.

### Chave ausente não é erro

```cpp
if (err == ESP_ERR_NVS_NOT_FOUND) {
    return std::nullopt;   // nunca foi gravado: caso normal
}
```

Num aparelho recém-gravado, **nenhuma** chave existe. Tratar isso como erro encheria o log de mensagens assustadoras num boot perfeitamente normal.

### O mutex

A NVS é acessada por duas tasks: a principal, durante o boot, e a do servidor HTTP, quando alguém grava configuração. O `std::mutex` garante que uma escrita não aconteça no meio de uma leitura.

`std::lock_guard` destrava sozinho ao sair do escopo — inclusive nos `return` no meio da função, que é onde se esquece de destravar à mão.

## Telemetria — o buffer circular

### O que é

Um buffer circular guarda as últimas N amostras. Ao encher, a mais antiga é sobrescrita pela mais nova. O histórico anda junto com o tempo e **o consumo de memória nunca cresce**.

```
capacidade 4, depois de gravar 1,2,3,4,5,6:

índice:    0    1    2    3
valor:     5    6    3    4
                ^
                next_ (próxima escrita vai aqui, sobrescrevendo o 3)

leitura em ordem: 3, 4, 5, 6
```

### Por que tamanho fixo

```cpp
TelemetryStore::TelemetryStore(std::size_t capacity)
    : buffer_(capacity == 0 ? 1 : capacity), capacity_(...) {}
```

O vetor é alocado **uma vez, no construtor**, e nunca cresce.

Essa é uma escolha deliberada de sistemas embarcados. A alternativa natural — uma lista que cresce conforme chegam amostras — teria dois problemas:

1. **fragmentação da heap.** Alocar e liberar continuamente, por semanas, deixa a memória em pedaços pequenos e espalhados. Uma alocação futura falha mesmo havendo bytes livres somados. O sintoma aparece dias depois, longe da causa;
2. **crescimento sem teto.** Um aparelho ligado por um mês acumularia 1,3 milhão de amostras. A RAM acabaria muito antes.

Com tamanho fixo, o pior caso de memória é conhecido no momento em que você compila.

O custo em RAM é fácil de calcular: `Reading` ocupa 32 bytes, então 60 amostras são **1.920 bytes**. O texto de ajuda no `menuconfig` diz isso explicitamente, para que ninguém aumente o histórico sem perceber o que está gastando.

### A aritmética dos índices

Duas variáveis controlam tudo: `next_` (onde a próxima amostra vai) e `count_` (quantas posições estão ocupadas).

```cpp
void TelemetryStore::record(const domain::Reading& reading) {
    buffer_[next_] = reading;
    next_ = (next_ + 1) % capacity_;
    count_ = std::min(count_ + 1, capacity_);
}
```

O `%` (resto da divisão) é o que faz o índice "dar a volta": em capacidade 4, depois do índice 3 vem o 0.

Para ler a mais recente:

```cpp
const std::size_t last = (next_ + capacity_ - 1) % capacity_;
```

Somar `capacity_` antes de subtrair evita índice negativo quando `next_` é zero — um detalhe fácil de errar, e o motivo de essa conta estar isolada num lugar só.

O histórico devolve da mais antiga para a mais nova, começando `wanted` posições atrás de `next_`:

```cpp
const std::size_t start = (next_ + capacity_ - wanted) % capacity_;
for (std::size_t i = 0; i < wanted; ++i) {
    result.push_back(buffer_[(start + i) % capacity_]);
}
```

> Essa aritmética é a única lógica não trivial do projeto, e é testável fora do hardware — veja a seção _Testes_ do [CONTRIBUTING.md](../CONTRIBUTING.md).

### A task de amostragem

```cpp
while (true) {
    const auto reading = context->sensor->sample(system::uptime_ms());
    if (reading.has_value()) {
        context->store->record(*reading);
    } else {
        ESP_LOGW(TAG, "amostra descartada: o sensor nao respondeu");
    }
    vTaskDelayUntil(&last_wake, interval_ticks);
}
```

Dois detalhes:

**Sensor com defeito não derruba nada.** A leitura falha, o aviso é registrado e a task continua. O firmware é justamente a ferramenta que você usaria para diagnosticar o defeito — ele precisa sobreviver ao defeito.

**`vTaskDelayUntil`, não `vTaskDelay`.** O primeiro acorda em instantes fixos; o segundo espera N ms **depois** do trabalho. Com `vTaskDelay`, o tempo gasto lendo o sensor se somaria ao intervalo a cada volta, e a amostragem derivaria devagar. Com `vTaskDelayUntil`, o ritmo se mantém.

### Quem é dono do sensor

```cpp
bool start_sampler(TelemetryStore& store, std::unique_ptr<domain::SensorPort> sensor,
                   uint32_t interval_ms);
```

O `unique_ptr` no parâmetro comunica algo preciso: **a task assume a posse do sensor**. Quem chamou não deve mais usá-lo.

Dentro, o contexto é passado à task e depois `release()` é chamado, para que o destrutor local não libere a memória embaixo da task que acabou de recebê-la.

### O tempo das amostras

`uptime_ms` é o tempo desde que o aparelho ligou, **não a hora do dia**. Não há relógio sincronizado a bordo.

Isso é suficiente para "qual a leitura mais recente" e para gráficos de curto prazo. Não serve para comparar dados entre dois aparelhos, nem para saber quando algo aconteceu em termos absolutos. Ter timestamp real exigiria SNTP (sincronizar com um servidor de tempo na internet), o que traria dependência de internet — e o projeto assume que só a rede local existe.

Se você precisar disso, o caminho está registrado no [capítulo 9](09-decisoes.md).

---

Anterior: [6. Rede: Wi-Fi e mDNS](06-rede-wifi-e-mdns.md) · Próximo: [8. Build e portabilidade](08-build-e-portabilidade.md)
