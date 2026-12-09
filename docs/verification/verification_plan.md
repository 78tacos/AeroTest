# Verification Plan

## Objectives

Verify AeroTest's protocol models, fault-injection hooks, automated scenario executive, and reporting tools deterministically in headless CI without requiring physical avionics hardware.

## Verification Levels

1. **Unit tests (GoogleTest):** Pure protocol rules (`Message::validate`, MIL-STD-1553 `CommandWord`/`StatusWord` encode/decode), `FaultInjector`, `YamlScenarioParser`, `ResultsWriter` (JSON/JUnit/Markdown), `TraceabilityMatrix`, `EventLogger`.
2. **Integration tests (GoogleTest):** `LoopbackBus` + `BusMonitor` + `FaultInjector` + `TestRunner`; `ScenarioRunner` + synthetic subsystems; `Mil1553BusController` + `EngineRemoteTerminal` + `Mil1553Monitor` (including Bus A→B failover, RT timeout, and parity fault).
3. **End-to-end CLI verification (CTest):** `aerotest run scenarios/air_data_smoke.yaml`, `aerotest run scenarios/engine_drop.yaml`, `aerotest demo-1553`, `aerotest bench 200`, and `aerotest trace`.
4. **Optional kernel-backed tests (`needs-vcan`):** `SocketCanBus` round-trip, extended ID, and remote frame tests on Linux `vcan0`.

## CI Matrix

Every pull request builds and tests with `-DAEROTEST_WERROR=ON` across:
- `gcc-debug` (GCC + Ninja)
- `clang-debug` (Clang + Ninja)
- `gcc-asan` (GCC + AddressSanitizer + UndefinedBehaviorSanitizer)

## Generating Traceability Evidence

```bash
./build/gcc-debug/aerotest run scenarios/air_data_smoke.yaml
./build/gcc-debug/aerotest run scenarios/engine_drop.yaml
./build/gcc-debug/aerotest trace docs/requirements/traceability_matrix.csv \
  air_data_smoke.json engine_drop.json
```
