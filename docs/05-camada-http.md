# 5. Camada HTTP

Este capítulo segue **uma requisição do começo ao fim** e explica cada peça que ela atravessa.

## O caminho completo

```mermaid
flowchart TD
    A["Cliente<br/>GET /api/v1/telemetry"] --> B["esp_http_server<br/>acha a rota"]
    B --> C["handler em router.cpp<br/>get_telemetry"]
    C --> D["dispatch<br/>response.hpp"]
    D --> E["controller<br/>telemetry::latest"]
    E --> F["service<br/>TelemetryStore::latest"]
    F --> G["view<br/>views::telemetry"]
    G --> H["Payload<br/>200 + JSON"]
    H --> I["finish<br/>cabeçalhos + log + envio"]
    I --> A
```

## 1. O roteador encontra a rota

O ESP-IDF percorre as rotas registradas **na ordem de registro** e usa a **primeira que casar**. Isso tem uma consequência que já derrubou muita gente:

```cpp
static const Route routes[] = {
    {"/", HTTP_GET, get_index},
    {"/api/v1/health", HTTP_GET, get_health},
    ...
    // Daqui para baixo, só curingas.
    {"/*", HTTP_OPTIONS, options_any},
    {"/*", HTTP_GET, not_found},
    ...
};
```

As rotas `/*` ficam **por último de propósito**. Se você adicionar uma rota nova depois delas, ela nunca será alcançada — o curinga casa primeiro. O sintoma é um 404 inexplicável num endpoint que "claramente existe".

Para que `/*` funcione como curinga e não como um caminho literal chamado "/*", o servidor precisa da configuração:

```cpp
config.uri_match_fn = httpd_uri_match_wildcard;
```

### Por que existe uma rota de 404

Sem ela, uma URL desconhecida receberia a página de erro em HTML do ESP-IDF. Um cliente que espera JSON receberia HTML e quebraria de um jeito confuso. Com a rota curinga, todo erro sai no mesmo envelope:

```json
{ "error": { "code": "not_found", "message": "recurso nao encontrado" } }
```

## 2. O handler e o `user_ctx`

O ESP-IDF é escrito em C e espera um **ponteiro de função** simples:

```c
esp_err_t (*handler)(httpd_req_t *req);
```

Isso significa que o handler não pode "capturar" variáveis, como uma lambda de C++ faria. Então como ele acessa o estado da aplicação?

Pelo `user_ctx`: um ponteiro que você entrega no registro da rota e recebe de volta em cada requisição.

```cpp
AppState* state_of(httpd_req_t* request) {
    return static_cast<AppState*>(request->user_ctx);
}

esp_err_t get_telemetry(httpd_req_t* request) {
    return dispatch(request,
                    [](httpd_req_t* r) { return controllers::telemetry::latest(*state_of(r)); });
}
```

A lambda não captura nada — por isso ela se converte em ponteiro de função. O estado chega pelo argumento.

## 3. O `dispatch` — o caminho único de saída

Regra do projeto: **nenhum controller escreve resposta na mão.** Todos devolvem um `Payload` e deixam o `dispatch` enviá-lo.

```cpp
template <typename Handler>
esp_err_t dispatch(httpd_req_t* request, Handler&& handler) {
    return finish(request, handler(request));
}
```

O que o caminho único garante:

- **os mesmos cabeçalhos em todas as respostas** — content-type, cache, CORS;
- **o mesmo envelope de erro, sempre**;
- **uma linha de log por requisição, sempre**;
- e o mais importante: **um erro vira JSON em vez de derrubar a conexão**.

Esse último ponto merece destaque. O comportamento padrão do servidor do ESP-IDF quando um handler devolve erro é fechar a conexão. Do lado do cliente isso aparece como "conexão resetada", sem nenhuma pista do que houve — um pesadelo de diagnosticar remotamente. Com o dispatch, o cliente recebe `400` e uma mensagem.

`dispatch` é um template, e não um `std::function`, porque `std::function` alocaria memória e adicionaria um salto indireto em cada requisição, sem nenhum ganho aqui.

## 4. O controller

```cpp
Result<Payload> latest(const AppState& state) {
    return Payload::ok(
        views::telemetry(state.telemetry.latest(), state.telemetry.sample_count()));
}
```

Um controller faz três coisas, nesta ordem: valida o que veio, chama um serviço, devolve uma view. Ele **não** contém regra de negócio.

Controllers que mudam estado começam com a guarda:

```cpp
Result<Payload> reboot(httpd_req_t* request) {
    if (const auto denied = middleware::require_api_key(request)) {
        return *denied;
    }
    ...
}
```

Os de leitura não a chamam: não causam efeito, e o painel precisa consumi-los sem configuração.

## 5. `Result<T>` — como se devolve erro sem exceções

Aqui está a peça que mais estranha quem vem de outras linguagens.

Exceções de C++ estão **desligadas** neste projeto (`CONFIG_COMPILER_CXX_EXCEPTIONS=n`), porque custam dezenas de KB de flash e memória extra em cada task. Sem `throw`, uma função que pode falhar precisa devolver as duas possibilidades.

`Result<T>` é exatamente isso: "um `T`, **ou** um `ApiError` explicando por que não deu".

```cpp
template <typename T>
class Result {
public:
    Result(T value) : value_(std::move(value)) {}
    Result(ApiError error) : error_(std::move(error)) {}

    bool ok() const { return !error_.has_value(); }
    T& value() { return *value_; }
    const ApiError& error() const { return *error_; }
   ...
};
```

Os construtores são propositalmente **não-`explicit`**, e é isso que permite escrever naturalmente dos dois lados:

```cpp
return ApiError::not_found();          // vira um Result com erro
return Payload::ok(json);              // vira um Result com valor
```

E do lado de quem chama:

```cpp
auto body = request::read_body(request, kMaxBody);
if (!body.ok()) {
    return body.error();   // propaga o erro para cima
}
usar(body.value());
```

É mais verboso que `try`/`catch`, e essa é a troca consciente: cada ponto de falha fica visível no código, ao custo de escrever a checagem.

## 6. `ApiError` — status e código estável

```cpp
static ApiError bad_request(std::string message);
static ApiError unauthorized();
static ApiError not_found();
static ApiError payload_too_large(std::size_t max_bytes);
static ApiError internal(std::string message);
```

Cada variante sabe seu código HTTP e seu identificador:

| Variante           | HTTP | `code`              |
| ------------------ | ---- | ------------------- |
| `bad_request`      | 400  | `bad_request`       |
| `unauthorized`     | 401  | `unauthorized`      |
| `not_found`        | 404  | `not_found`         |
| `payload_too_large`| 413  | `payload_too_large` |
| `internal`         | 500  | `internal_error`    |

**O `code` é contrato; a `message` não.** O cliente compara com a string do `code` para decidir o que fazer. A mensagem é para humanos e pode mudar a qualquer momento. Ao adicionar uma variante nova, dê a ela um `code` que você não pretenda renomear.

## 7. A view monta o JSON

```cpp
std::string telemetry(const std::optional<domain::Reading>& reading, std::size_t stored) {
    JsonPtr root(cJSON_CreateObject());
    ...
}
```

cJSON é uma biblioteca C: cada objeto criado precisa ser destruído, e cada texto gerado precisa ser liberado. Esquecer isso é um vazamento de memória — que num aparelho ligado por meses acaba derrubando o firmware.

O projeto resolve com dois `unique_ptr` de deletor customizado, no topo de `views.cpp`:

```cpp
struct JsonDeleter {
    void operator()(cJSON* node) const { cJSON_Delete(node); }
};
using JsonPtr = std::unique_ptr<cJSON, JsonDeleter>;
```

A liberação passa a acontecer sozinha ao sair do escopo, **inclusive nos caminhos de erro** — que é justamente onde se esquece de liberar à mão.

Um detalhe do JSON gerado: quando não há leitura ainda, a resposta traz `"reading": null` explicitamente, em vez de omitir o campo. Assim o cliente distingue "ainda não amostrou" de "campo que eu não conheço" sem adivinhação.

## 8. `finish` envia

```cpp
httpd_resp_set_status(request, status_line(payload.status));
apply_headers(request);
return httpd_resp_send(request, payload.body.data(), payload.body.size());
```

Duas armadilhas do ESP-IDF tratadas aqui:

**O status é uma string, não um número.** `httpd_resp_set_status` quer `"404 Not Found"`, e não `404`. A função `status_line()` faz a conversão.

**O ESP-IDF guarda o ponteiro do cabeçalho, não copia a string.** Por isso todos os cabeçalhos são literais estáticos. Passar uma `std::string` temporária ali produziria um ponteiro para memória já liberada — um bug que aparece de forma aleatória e é péssimo de rastrear.

## Limites: dado de fora sempre tem teto

O aparelho tem algumas centenas de KB de RAM. Sem limite, uma única requisição esgota a memória e derruba o firmware. Trate a rede local como potencialmente hostil.

**Corpo:**

```cpp
if (total > max_bytes) {
    return ApiError::payload_too_large(max_bytes);
}
```

A recusa acontece **antes de alocar**, com base no `Content-Length`. Ler primeiro para descobrir que é grande demais seria exatamente o problema que o limite existe para evitar.

**Parâmetros numéricos:**

```cpp
return std::clamp<std::size_t>(parsed, 1, max);
```

Um `?limit=999999` vira o tamanho do buffer, não uma tentativa de alocar memória que o aparelho não tem. E um `?limit=abc` vira 1, em vez de erro.

## CORS

Todas as respostas trazem cabeçalhos que autorizam o navegador a consumir a API de outra origem. Isso é liberado de propósito: a API já é acessível a qualquer um na rede local, e bloquear o navegador não acrescentaria segurança — só impediria que um painel servido de outro lugar funcionasse.

O navegador, antes de mandar um `PUT` com cabeçalho customizado, envia um `OPTIONS` perguntando se pode. Por isso existe a rota `options_any`, que responde 200 vazio com os cabeçalhos que o `dispatch` já coloca em tudo.

## Receita: adicionando um endpoint

Na ordem:

1. modelo em `domain/`, se for um conceito novo;
2. a lógica em `services/`;
3. a forma da resposta em `http/views.cpp` (e a declaração em `views.hpp`);
4. o controller em `http/controllers/`, retornando `Result<Payload>`;
5. o handler e a linha na tabela `routes[]` de `http/router.cpp` — **antes dos curingas**;
6. a linha na tabela de endpoints do `README.md`.

Se passar de 16 rotas, aumente `kMaxUriHandlers` em `server.cpp` junto: acima do limite, o registro falha e a rota simplesmente não responde.

---

Anterior: [4. Fluxo de boot](04-fluxo-de-boot.md) · Próximo: [6. Rede: Wi-Fi e mDNS](06-rede-wifi-e-mdns.md)
