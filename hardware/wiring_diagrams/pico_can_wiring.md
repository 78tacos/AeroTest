# Raspberry Pi Pico + MCP2515 Bench CAN Wiring

> **Safety notice:** Low-voltage isolated bench setup only. Do not connect microcontroller GPIO pins directly to CAN_H/CAN_L without a CAN transceiver.

```text
+-----------------------+       SPI0        +------------------------+
|  Raspberry Pi Pico    |                   |  MCP2515 + Transceiver |
|                       |                   |                        |
|  GP16 (SPI0 RX)   <---+-------------------+-- SO                   |
|  GP19 (SPI0 TX)   ----+-------------------+-> SI                   |
|  GP18 (SPI0 SCK)  ----+-------------------+-> SCK                  |
|  GP17 (SPI0 CSn)  ----+-------------------+-> CS                   |
|  GP20 (INT)       <---+-------------------+-- INT                  |
|  3V3 / GND        ----+-------------------+-> VCC / GND            |
+-----------------------+                   |                        |
                                            |   CAN_H  <---+-- 120 Ω |
                                            |   CAN_L  <---+-- 120 Ω |
                                            +------------------------+
                                                      |         |
                                                      v         v
                                            +------------------------+
                                            |  USB-to-CAN Adapter    |
                                            |  (Linux host: can0)    |
                                            +------------------------+
```

## Bitrate & Termination

- **Nominal CAN bitrate:** `500000` bps (`500 kbps`) on both MCP2515 and Linux `can0`.
- **Termination:** `120 Ω` resistor across `CAN_H` and `CAN_L` at both ends of the twisted pair (~`60 Ω` measured with power off).
- **Host setup:**
  ```bash
  sudo ip link set can0 type can bitrate 500000
  sudo ip link set up can0
  ```
