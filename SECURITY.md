# Política de segurança

## Versões com suporte

Apenas a branch `main` e a release mais recente recebem correções.

## Como relatar uma vulnerabilidade

**Não abra uma issue pública.**

Use [Report a vulnerability](https://github.com/pedronicolasg/hidrovolt-api/security/advisories/new),
na aba **Security** do repositório. O relato fica visível só para os responsáveis.
Se a opção não estiver disponível, escreva para <eparacatiinformatica2024@gmail.com>.

Informe o que acontece, como reproduzir, o impacto e a versão ou commit testado.

Este é um projeto escolar mantido por voluntários: procuramos responder em até 7 dias, sem garantia
de prazo para a correção. Pedimos que aguarde a correção antes de divulgar o problema.

## Escopo

Dentro do escopo: o firmware (`main/`), a simulação (`sim/`), o site (`web/`) e os workflows.

Fora do escopo: falhas em serviços de terceiros (GitHub, Render, Vercel, NASA POWER) e ataques de
negação de serviço contra a demonstração pública.

## Limitações conhecidas do firmware

O dispositivo foi pensado para uma rede local confiável. Estes pontos são conhecidos:

| Limitação | O que fazer |
| --- | --- |
| A API usa HTTP, sem criptografia | Não exponha o dispositivo à internet |
| `HV_API_KEY` vem vazia: qualquer um na rede pode alterar o Wi-Fi ou reiniciar | Defina uma chave no `menuconfig` |
| A senha padrão do ponto de acesso de configuração é `hidrovolt` | Troque `HV_AP_PASSWORD` antes de gravar |
| CORS liberado para qualquer origem | Considere isso ao escolher a rede |
