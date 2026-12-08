# Hardware

## Caminho de potência

```text
painel (+) --> sensor de corrente --> buck --> carregador --> bateria 12 V
painel (-) -------------------------> buck                      ^
                                                     sensor de tensão
```

O sensor de corrente fica **em série** com o positivo do painel. O sensor de tensão mede os
terminais da bateria.

## Ligações ao ESP32

| Sinal | Pino recomendado | Padrão atual do Kconfig |
| --- | --- | --- |
| Sensor de tensão (S) | GPIO34 | GPIO25 |
| Sensor de corrente (OUT) | GPIO35 | GPIO26 |
| GND dos sensores | GND | |

## Cuidados

- **ADC2:** no ESP32 clássico, GPIO25 e 26 ficam indisponíveis com o Wi-Fi ligado. Use o ADC1
  (GPIO32 a 39).
- **ACS712:** o datasheet pede alimentação de 5 V, e a saída chega a 4,5 V. Use um divisor 2:1
  antes do ADC e informe `HV_CURRENT_DIVIDER_RATIO = 2.0`.
- **Auto-zero:** só é válido se não houver corrente no boot.

## Calibração (`idf.py menuconfig` > Hidrovolt)

| Opção | Padrão | Observação |
| --- | --- | --- |
| `HV_VOLTAGE_DIVIDER_RATIO` | 5.0 | Módulo 0-25 V (30k/7k5) |
| `HV_VOLTAGE_CORRECTION` | 1.0 | Ajuste com um multímetro |
| `HV_CURRENT_MV_PER_AMP` | 100.0 | ACS712-05B: 185; 20A: 100; 30A: 66 |
| `HV_CURRENT_ZERO_MV` | 2500.0 | Substituído pelo auto-zero |
| `HV_BATTERY_CAPACITY_AH` | 60 | Capacidade nominal |
| `HV_BATTERY_USABLE_PERCENT` | 50 | Profundidade de descarga utilizável |
| `HV_PANEL_RATED_W` | 100 | Potência nominal do painel |
| `HV_CHARGER_BULK_MV` / `FLOAT_MV` | 14400 / 13800 | Tensões do carregador |
