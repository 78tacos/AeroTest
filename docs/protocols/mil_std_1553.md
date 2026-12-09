# MIL-STD-1553 Educational Subset

> **Scope notice:** This module implements a narrow, educational subset of MIL-STD-1553B behavior for simulation and automated verification practice. It does not claim standards conformance or aviation certification.

## Supported Features

- **Word models (`include/aerotest/mil1553.hpp`):**
  - `CommandWord`: 16-bit bitfield packing/unpacking `[RT:5][T/R:1][SA:5][WC:5]`, including word count `0` representing 32 data words and rejection of broadcast RT→BC commands.
  - `StatusWord`: 16-bit bitfield packing/unpacking (`rt_address`, `message_error`, `instrumentation`, `service_request`, `broadcast_received`, `busy`, `subsystem_flag`, `dynamic_bus_control`, `terminal_flag`) with non-broadcast RT validation (`0..30`).
  - `DataWord`: 16-bit payload word.
- **Bus roles:**
  - `Mil1553BusController` (BC): schedules and executes BC→RT and RT→BC transactions, validates word counts and returned status words.
  - `RemoteTerminal` (RT) & `EngineRemoteTerminal`: responds to RT→BC telemetry polls (SA 1) and BC→RT target RPM updates (SA 2), setting `message_error` on unsupported subaddresses or lengths.
  - `Mil1553Monitor` (BM): passively records every transaction with timestamp, bus channel, words, and outcome.
- **Redundancy & fault handling:**
  - Dual-redundant `BusA` / `BusB` channels with automatic failover when the active channel is disabled.
  - Simulated RT disconnect producing `Error::Timeout`.
  - Injected parity fault producing `Error::FaultInjected`.

## Explicitly Out of Scope

- Physical Manchester II bi-phase waveform encoding and 1 MHz bus timing.
- RT-to-RT transfers and dynamic bus control handoff.
- Mode-code command execution tables (SA 0 / SA 31).
- Hardware MIL-STD-1553 transceiver/PCIe card drivers.
