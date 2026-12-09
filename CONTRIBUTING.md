# Como contribuir

Ao participar, você concorda com o [código de conduta](CODE_OF_CONDUCT.md). Vulnerabilidades seguem a
[política de segurança](SECURITY.md).

## Fluxo

1. Crie um branch a partir de `main` (`feat/...`, `fix/...`, `docs/...`).
2. Faça commits seguindo o [Conventional Commits](https://www.conventionalcommits.org/pt-br/),
   com a descrição em português.
3. Abra um pull request e aguarde o CI.

## Padrões de código

- Identificadores em inglês; comentários, mensagens de log e textos de interface em português.
- Comente o motivo de uma decisão, não o que o código já mostra.
- C++17 formatado com o `clang-format` 22.1.8 e o arquivo `.clang-format` do repositório.
- `domain/` não inclui cabeçalhos do ESP-IDF, exceto o mínimo exigido por tipos de erro.

## Antes de abrir o pull request

```bash
clang-format --dry-run --Werror $(find main -name '*.cpp' -o -name '*.hpp')
python sim/sim.py --compilar
node web/build.mjs
idf.py build
```

## Releases

Uma tag `v*` dispara o workflow de release, que publica um binário por chip. Atualize
`PROJECT_VER` em `CMakeLists.txt` antes de criar a tag.
