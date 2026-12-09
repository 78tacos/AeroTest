# System Requirements

All requirements below apply to synthetic laboratory simulation only. AeroTest is educational software and is not certified for flight use.

| Requirement ID | Description | Component | Verification Method |
| --- | --- | --- | --- |
| `REQ-CAN-001` | Classical CAN frames validate 11-bit standard IDs, 29-bit extended IDs, max 8-byte payloads, and empty RTR payloads. | `message` | Unit test |
| `REQ-BUS-001` | Loopback bus delivers valid frames in FIFO order with `steady_clock` timestamps and rejects sends when closed. | `loopback_bus` | Unit test |
| `REQ-BUS-002` | Passive `BusMonitor` records transmitted, received, and faulted frames without altering bus behavior. | `bus_monitor` | Unit & integration test |
| `REQ-FLT-001` | Fault injector supports Drop, Corrupt, Delay, and Error faults with optional ID filtering and use-count expiration. | `fault_injector` | Unit & integration test |
| `REQ-AD-001` | Synthetic air-data subsystem replies to request `0x100` with little-endian altitude and airspeed on `0x101`. | `air_data_subsystem` | Automated YAML scenario |
| `REQ-ENG-001` | A drop fault on engine reply `0x201` causes an `absent: true` expectation to pass by timeout. | `engine_subsystem`, `fault_injector` | Automated YAML scenario |
| `REQ-1553-001` | MIL-STD-1553 BC executes deterministic RT→BC and BC→RT exchanges with `EngineRemoteTerminal`, recorded by `Mil1553Monitor`. | `mil1553` | Integration test & CLI demo |
| `REQ-1553-002` | MIL-STD-1553 BC fails over from Bus A to Bus B when Bus A is disabled, and reports timeouts for offline RTs and parity faults. | `mil1553` | Integration test |
| `REQ-TEST-001` | Test executive parses YAML scenarios, runs steps headlessly, and exports JSON, JUnit XML, and Markdown reports. | `scenario_runner`, `results_writer` | Unit, integration & CLI test |
| `REQ-TRACE-001` | Traceability matrix aggregates scenario JSON results and classifies requirements as verified, failed, or unverified. | `traceability` | Unit & CLI test |
| `REQ-LOG-001` | Structured JSONL event logger records timestamp, run ID, severity, protocol, endpoints, message ID, hex payload, and detail. | `event_log` | Unit test |
| `REQ-SYS-001` | Simulator supports five independent synthetic aircraft subsystems (engine, fuel, navigation, flight-control, landing-gear). | `aircraft_subsystems` | Automated YAML scenario |
| `REQ-429-001` | ARINC 429 decoder extracts octal labels, SDI, signed BNR data, SSM, and rejects invalid parity words. | `arinc429` | Unit test & CLI demo |
| `REQ-PERSIST-001` | SQLite results store persists scenario runs and individual check records and retrieves them by run ID or history list. | `results_store` | Persistence test & CLI |
| `REQ-CLK-001` | Deterministic simulation clock supports configurable time scale, pause/resume, reset, and rejects invalid scale/deltas. | `sim_clock` | Unit test |
