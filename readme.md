# poc_ics_controller

Prova de conceito de um controlador industrial embarcado com detecção de anomalia por resíduo, rodando em tempo real no STM32 Nucleo-F767ZI.

Parte de uma pesquisa sobre segurança em ICS/SCADA com detecção de ataques embarcada no próprio controlador — sem dependência de infraestrutura externa.

---

## Arquitetura do sistema

```
Sensor DS18B20 (1-Wire)
        |
        | USART6 half-duplex
        |
STM32 Nucleo-F767ZI
  ├── TIM6 @ 100Hz — loop de controle (PID + estimador + detector)
  ├── TIM7 @ 1Hz   — leitura do DS18B20
  └── USART3       — log serial para SCADA
        |
        | USB / UART bridge (serial_bridge.py)
        |
Node-RED (Docker)
  └── Dashboard: nível, controle, resíduo, alerta
```

---

## Hardware

### Microcontrolador

| Item | Detalhe |
|------|---------|
| Board | STM32 Nucleo-F767ZI |
| MCU | STM32F767ZIT6 — Cortex-M7 @ 216 MHz |
| RAM | 512 KB |
| Flash | 2 MB |
| FPU | Dupla precisão |
| ST-Link | Integrado (sem programador externo) |

### Sensor — DS18B20

Sensor de temperatura digital com protocolo 1-Wire.

| Parâmetro | Valor |
|-----------|-------|
| Protocolo | 1-Wire (implementado via UART half-duplex) |
| Tensão | 3.3V |
| Faixa | -55°C a +125°C |
| Resolução | 12 bits (0,0625°C) |
| Tempo de conversão | 750 ms (resolução máxima) |

---

## Pinout — DS18B20 → Nucleo-F767ZI

```
DS18B20                     Nucleo-F767ZI (CN11)
─────────────────────────────────────────────────
Pino 1 — GND        →       GND
Pino 2 — DATA       →       PC6 (USART6_TX)
Pino 3 — VCC        →       3.3V

Resistor pull-up: 4,7 kΩ entre DATA (PC6) e 3.3V  ← obrigatório
Jumper:           PC6 (TX) curto-circuitado com PC7 (RX) na protoboard
```

> O jumper entre PC6 e PC7 implementa o modo half-duplex do 1-Wire:
> o STM32 transmite o pulso pelo TX e escuta a resposta no RX no mesmo fio físico.

---

## Periféricos configurados (CubeMX)

| Periférico | Função | Configuração |
|-----------|--------|-------------|
| TIM6 | Loop de controle | Prescaler 215, Period 999 → 100 Hz |
| TIM7 | Trigger DS18B20 | Prescaler 21599, Period 9999 → ~0,5 Hz |
| USART3 | Log serial SCADA | 115200 baud, 8N1, pinos PD8/PD9 |
| USART6 | 1-Wire DS18B20 | Half-duplex, pino PC6 |

---

## Variáveis do loop de controle

| Variável | Descrição |
|----------|-----------|
| `h_real` | Nível real do tanque simulado (m) |
| `h_meas` | Nível medido — pode ser adulterado pelo atacante |
| `h_ref` | Setpoint: 0,5 m |
| `u_valve` | Sinal de controle PID — abertura da válvula [0, 1] |
| `h_estimated` | Nível estimado pelo modelo interno (estimador de estado) |
| `residuo` | \|h_estimated − h_meas\| — base da detecção de anomalia |
| `ataque_detectado` | 1 se resíduo > THRESHOLD (0,05 m) |
| `temperatura` | Leitura real do DS18B20 (°C) |

---

## Log serial

Formato da linha enviada via USART3 a cada 100 ms:

```
h_real=0.500 h_meas=0.500 h_est=0.499 res=0.001 u=0.312 atk=0 temp=24.56
```

O valor `temp=-999.00` indica falha de comunicação com o DS18B20.

---

## SCADA / HMI

Node-RED rodando via Docker no notebook de desenvolvimento.

```bash
# Subir o container
docker compose up -d

# Rodar o bridge serial → TCP
python3 serial_bridge.py

# Dashboard
http://localhost:1880/ui
```

O bridge `serial_bridge.py` lê `/dev/tty.usbmodem*` no macOS e republica
via TCP na porta 8888 para o Node-RED dentro do container.

---

## Roadmap da PoC

- [x] 1. Controlador — STM32 com PID + detector de resíduo + log UART
- [x] 2. SCADA — Node-RED via Docker, dashboard em tempo real
- [ ] 3. Hardware — sensor HC-SR04 (nível físico do tanque)
- [ ] 4. Atacante — ESP32 MITM no barramento UART
- [ ] 5. TinyML — autoencoder embarcado substituindo o detector clássico

---

## Ambiente de desenvolvimento

| Ferramenta | Versão |
|-----------|--------|
| STM32CubeIDE | 1.x |
| STM32Cube FW_F7 | V1.17.4 |
| Docker Desktop | macOS |
| Node-RED | latest (Docker) |
| Python | 3.x (serial_bridge.py) |

---

## Referências

- NIST SP 800-82 — Guide to Industrial Control Systems Security
- Urbina et al. (2018) — A Survey of Physics-Based Attack Detection in CPS
- Mathur & Tippenhauer (2016) — SWaT: A Water Treatment Testbed for Research