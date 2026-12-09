# Raspberry Pi Pico Synthetic CAN Node (HIL Lab Extension)

> **Safety notice:** Isolated, low-voltage bench lab use only. Always use a proper CAN transceiver (such as MCP2515 + TJA1050/SN65HVD230). Never connect microcontroller logic pins directly to CAN bus wiring, and never connect this setup to an operational aircraft or vehicle.

## Purpose

This directory contains a reference firmware template (`pico_can_node.cpp`) that implements the same synthetic `EngineSubsystem` CAN protocol used in AeroTest (`0x200` request → `0x201` reply, 4-byte little-endian `[rpm, coolant_c]`).

When flashed to a Raspberry Pi Pico wired to an MCP2515 SPI CAN module and connected to a Linux host via a USB-to-CAN adapter (`can0`), AeroTest's `SocketCanBus{"can0"}` can communicate with the physical node in place of the in-memory `EngineSubsystem`.

## Hardware Bill of Materials (Bench Lab)

- Raspberry Pi Pico or Pico 2
- MCP2515 SPI CAN controller + transceiver module (3.3 V-compatible or level-shifted)
- Linux-compatible USB-to-CAN adapter (SocketCAN / `slcan` or `gs_usb`)
- Breadboard, jumper wires, and two 120 Ω bus termination resistors

See [../wiring_diagrams/pico_can_wiring.md](../wiring_diagrams/pico_can_wiring.md) for wiring and [../../docs/verification/manual_and_hil_test_plan.md](../../docs/verification/manual_and_hil_test_plan.md) for the hardware-in-the-loop verification procedure.
