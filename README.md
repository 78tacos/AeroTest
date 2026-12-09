# AeroTest

Educational C++20 avionics bus simulation and automated verification platform.

AeroTest models distributed synthetic aircraft subsystems, simulates classical CAN (in-memory loopback and Linux SocketCAN / vCAN), an educational MIL-STD-1553B subset (Bus Controller, Remote Terminal, Bus Monitor, Bus A→B failover), and an educational ARINC 429 32-bit word encoder/decoder. Automated YAML test scenarios, reversible fault injection, structured JSONL logging, SQLite run persistence, requirements traceability, and JSON / JUnit XML / Markdown verification reports all run headlessly in CI.

## Disclaimer

AeroTest is an independent educational software project. It is **not** affiliated with Boeing or any aircraft manufacturer, is **not** certified, is **not** DO-178C compliant, and is **not** flight software. All frames and telemetry are synthetic. Do not connect AeroTest to an operational aircraft, vehicle, or safety-critical equipment.

## Architecture

```mermaid
flowchart TB
    CLI[aerotest CLI]
    UI[Optional Qt 6 / QML Dashboard<br/>AEROTEST_BUILD_UI=ON]

    subgraph CORE["AeroTest C++20 Headless Library"]
        CAN[CAN Bus Interface<br/>LoopbackBus / SocketCanBus]
        MON[CAN BusMonitor]
        FI[FaultInjector]
        TR[TestRunner]
        YAML[YamlScenarioParser]
        SR[ScenarioRunner]
        M1553[MIL-STD-1553 Subset<br/>BC / RT / BM]
        A429[ARINC 429 Codec]
        CLK[SimClock]
        TRACE[TraceabilityMatrix]
        LOG[EventLogger JSONL]
        STORE[ResultsStore SQLite]
        REP[ResultsWriter<br/>JSON / JUnit / Markdown]
    end

    subgraph SUBS["Synthetic Subsystems"]
        AD[AirData]
        ENG[Engine]
        FUEL[Fuel]
        NAV[Navigation]
        FLT[FlightControl]
        GEAR[LandingGear]
        ENGRT[EngineRemoteTerminal 1553]
    end

    CLI --> CORE
    UI -. optional .-> CORE
    SR --> CAN
    SR --> TR
    SR --> FI
    SR --> SUBS
    CAN --> MON
    FI --> CAN
    M1553 --> ENGRT
```

See [docs/architecture/system_architecture.md](docs/architecture/system_architecture.md) for component details.

## Implemented Features & Protocol Subsets

- **Classical CAN (`Bus`, `LoopbackBus`, `SocketCanBus`, `BusMonitor`):** 11-bit standard & 29-bit extended IDs, 0–8 byte payloads, RTR frames, `steady_clock` timestamps, passive Tx/Rx/Fault monitoring, and raw Linux SocketCAN (`CAN_RAW_RECV_OWN_MSGS` + `poll`).
- **MIL-STD-1553 educational subset ([docs/protocols/mil_std_1553.md](docs/protocols/mil_std_1553.md)):** 16-bit `CommandWord`, `StatusWord`, and `DataWord` bitfield packing/unpacking, `Mil1553BusController`, `EngineRemoteTerminal`, `Mil1553Monitor`, automatic Bus A→B failover, RT timeout, and parity-fault injection.
- **ARINC 429 educational codec ([docs/protocols/arinc_429.md](docs/protocols/arinc_429.md)):** 32-bit word encode/decode with bit-reversed octal labels, 2-bit SDI, 19-bit signed BNR helpers, 2-bit SSM, odd-parity enforcement, and synthetic telemetry decoders (`203` altitude, `206` airspeed, `320` heading).
- **Synthetic aircraft subsystems:** `air-data` (`0x100`→`0x101`), `engine` (`0x200`→`0x201`), `fuel` (`0x300`→`0x301`), `navigation` (`0x400`→`0x401`), `flight-control` (`0x500`→`0x501`), and `landing-gear` (`0x600`→`0x601`), plus deterministic `SimClock`.
- **Fault injection:** Reversible `Drop`, `Corrupt`, `Delay`, and `Error` specs with optional ID matching and use-count expiration, plus 1553 RT disconnect / Bus A disable / parity fault.
- **Automated YAML test executive:** Strict decimal-only `YamlScenarioParser`, `ScenarioRunner` (`send`, `expect`, `absent`, `inject`, `wait`), and JSON / JUnit XML / Markdown report writers.
- **Traceability, logging & persistence:** `TraceabilityMatrix` (CSV requirements + JSON scenario ingestion → CSV/Markdown coverage report), zero-dependency JSONL `EventLogger`, and SQLite `ResultsStore`.
- **Optional extensions:** Opt-in Qt 6 / QML 6-tab dashboard (`-DAEROTEST_BUILD_UI=ON` in `ui/`), reproducible Ubuntu 24.04 `Dockerfile`, and Raspberry Pi Pico CAN HIL firmware template & wiring guide (`hardware/`).

## Build & Test

Ubuntu 24.04, CMake 3.25+, Ninja, C++20 compiler, and `libsqlite3-dev`. The first configure fetches `yaml-cpp` 0.9.0 and `GoogleTest` 1.18.0 via `FetchContent`.

```bash
sudo apt-get update
sudo apt-get install -y ninja-build cmake g++ clang libsqlite3-dev

cmake --preset gcc-debug -DAEROTEST_WERROR=ON
cmake --build --preset gcc-debug
ctest --preset gcc-debug --output-on-failure
```

Presets available in `CMakePresets.json`: `gcc-debug`, `clang-debug`, and `gcc-asan` (AddressSanitizer + UndefinedBehaviorSanitizer). All three run in GitHub Actions CI with `-DAEROTEST_WERROR=ON`.

## CLI Usage

```bash
# Run a YAML scenario (writes <stem>.json, <stem>.xml, <stem>.md)
./build/gcc-debug/aerotest run scenarios/air_data_smoke.yaml
./build/gcc-debug/aerotest run scenarios/engine_drop.yaml
./build/gcc-debug/aerotest run scenarios/engine_delay.yaml
./build/gcc-debug/aerotest run scenarios/aircraft_systems_smoke.yaml --db runs.sqlite

# Inspect persisted SQLite run history
./build/gcc-debug/aerotest history runs.sqlite

# Generate requirements traceability report from scenario results
./build/gcc-debug/aerotest trace docs/requirements/traceability_matrix.csv \
  air_data_smoke.json engine_drop.json engine_delay.json aircraft_systems_smoke.json

# Run deterministic MIL-STD-1553 and ARINC 429 demos
./build/gcc-debug/aerotest demo-1553
./build/gcc-debug/aerotest demo-429

# Run throughput & latency microbenchmarks
./build/gcc-debug/aerotest bench 5000
```

## Measured Verification Results

Measured on Ubuntu 24.04 (Linux x86_64, GCC 13.3.0, Clang 18, CMake 3.28.3, Ninja, `-DAEROTEST_WERROR=ON`):

- **Automated CTest suite:** **120/120 passed** across `gcc-debug`, `clang-debug`, and `gcc-asan` (ASan + UBSan).
- **Microbenchmarks (`aerotest bench 5000`, `gcc-debug` unoptimized Debug build):**
  - `can_loopback`: `~656k msg/s` (`avg=1.39 µs`, `p50=1.08 µs`, `p95=1.29 µs`, `p99=1.40 µs`)
  - `mil1553_bc_rt`: `~737k msg/s` (`avg=1.21 µs`, `p50=1.14 µs`, `p95=1.19 µs`, `p99=1.25 µs`)

## Manual, Kernel (`vcan0`) & Hardware-in-the-Loop Tests

Tests that require the Linux `vcan` kernel module (`needs-vcan`), Docker daemon, `gcovr`, Qt 6 desktop libraries, or a physical Raspberry Pi Pico + CAN transceiver are documented with step-by-step pass criteria in [docs/verification/manual_and_hil_test_plan.md](docs/verification/manual_and_hil_test_plan.md).

## Known Limitations

- Classical CAN only (no CAN FD); MIL-STD-1553 and ARINC 429 implement documented software subsets without physical layer waveform timing.
- Synthetic subsystem telemetry only; no aerodynamic flight-dynamics model.
- Qt 6 dashboard (`ui/`) is an opt-in scaffold and is not compiled in headless CI.

## License

[MIT](LICENSE).
