<img src="docs/logo.svg" alt="" width="96" height="96">

# Hidrovolt

Firmware para ESP32 que monitora um sistema fotovoltaico (painel, buck, carregador e bateria de
chumbo-ácido de 12 V) e expõe as leituras por uma API REST e um painel web embarcado.

O repositório inclui uma simulação que executa o código de sensores do próprio firmware no PC,
alimentada por dados climáticos reais do [NASA POWER](https://power.larc.nasa.gov/).

## Recursos

- Leitura de tensão e corrente pelo ADC, com estimativa de carga, potência e estágio de carga.
- API REST em `/api/v1` e painel web servido pelo próprio dispositivo.
- Ponto de acesso de configuração, mDNS (`hidrovolt.local`) e credenciais gravadas na NVS.
- Componente com falha não derruba o firmware: o motivo aparece na API.

## Início rápido

### Simulação (sem hardware)

Requer Python 3.9+ e `g++` ou `clang++`.

```bash
python sim/sim.py
```

Abra <http://localhost:8080>.

### Firmware

Requer ESP-IDF 5.3.

```bash
idf.py set-target esp32
idf.py menuconfig   # menu "Hidrovolt": pinagem e calibração
idf.py flash monitor
```

> No ESP32 clássico, ajuste os pinos dos sensores para o ADC1 (GPIO32 a 39) antes de gravar.
> Os padrões atuais (GPIO25 e 26) não funcionam com o Wi-Fi ligado. Veja [Hardware](docs/hardware.md).

## Estrutura

| Pasta | Conteúdo |
| --- | --- |
| `main/` | Firmware: `domain/`, `hal/`, `services/`, `http/` |
| `sim/` | Simulação em Python e ponte C++ para o firmware (`host/`) |
| `web/` | Geração do site estático e faixa da simulação |
| `docs/` | Documentação |
| `postman/` | Coleção e ambiente para testar a API |

## Documentação

- [Arquitetura](docs/arquitetura.md)
- [Hardware](docs/hardware.md)
- [API](docs/api.md)
- [Simulação e implantação](docs/simulacao.md)
- [Como contribuir](CONTRIBUTING.md)
- [Código de conduta](CODE_OF_CONDUCT.md)
- [Política de segurança](SECURITY.md)

## Licença

[Apache 2.0](LICENSE).
