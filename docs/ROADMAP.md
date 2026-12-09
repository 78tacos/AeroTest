# AeroTest roadmap

This page is the full multi-step plan for AeroTest in one place. It pulls together the [README roadmap](../README.md#roadmap), the step task lists in [step-1.md](step-1.md) and [step-2.md](step-2.md), and the original AeroTest project plan (the 10-week "Avionics Simulation, Monitoring & Automated Verification Platform" plan).

**Working model (November 10, 2026):** agents scaffold each step; Joseph builds the features. Steps 1 and 2 are scaffolded on `main`. Their logic is still `TODO(step-1)` / `TODO(step-2)` and is listed task by task in the step docs.

## Goal

An educational C++20 avionics bus simulator and test-automation platform, built on lessons from the SIUE capstone CANtrol Center (78tacos/CANServer and DBCFileViewer). It is aimed at embedded software, software test / automated test equipment, systems integration, and systems engineering / verification roles, with Boeing as the main career goal.

What it is meant to demonstrate: modern C++, protocol implementation, test automation, fault handling, requirements traceability, and reproducible engineering evidence.

## Stack

- C++20, CMake + Ninja (presets), GoogleTest, GitHub Actions CI (GCC and Clang; optional gcc-asan preset)
- yaml-cpp 0.9.0, added in step 2 for scenario parsing
- **CAN-first:** step 1 is a classical CAN stack
- **No Qt** in the core. The original plan's Qt 6 dashboard is an optional later item, and the core must run headless without it

## Steps

| Step | What it adds | Status |
| --- | --- | --- |
| 1 | Classical CAN message, `Bus` interface, in-memory loopback, SocketCAN / vCAN, fault injection (drop, corrupt, delay, error), a recorded test runner | Scaffolded. Logic is Joseph's: [step-1.md](step-1.md) (T0–T7) |
| 2 | YAML test executive on the step-1 bus: scenarios with `send` / `expect` / `inject` / `wait`, two synthetic sensor nodes (air-data, engine), a requirement id on each check, JSON and JUnit results, `aerotest run <file>` | Scaffolded. Logic is Joseph's: [step-2.md](step-2.md) (T0–T5) |
| 3 | MIL-STD-1553 subset (bus controller, remote terminal, bus monitor) with its own frame type | Planned |
| 4 | Traceability beyond a single id on one check | Planned |
| 5 | Reports richer than the JSON and JUnit from step 2 | Planned |
| Later | ARINC 429, an optional Qt UI, `spdlog` for logging | Deferred |

YAML came ahead of 1553 because the executive drives the step-1 `Bus`, and a second bus can reuse the same scenario files later. Step 2 starts traceability and reports (one requirement id per check, two result files). A matrix across runs and richer reports stay steps 4 and 5.

## What the later steps include (from the original plan)

The original plan described these in more detail. They are listed here so the later steps have a target; none of them is built yet.

### Step 3: MIL-STD-1553 educational subset

- Bus Controller (BC), Remote Terminals (RTs), and Bus Monitor (BM), with command, status, and data word handling, message scheduling, response timeouts, and simulated redundant-bus behavior.
- Start with a narrow, testable subset. Document every supported feature and omission.
- Validate word structure, legal message sequences, simulator timing limits, and malformed input.
- 1553 uses its own frame type behind the same bus idea (open, send, receive, close), not the CAN `Message` struct.
- The original first-milestone acceptance test: a command-line run performs a deterministic controller-to-terminal exchange, the monitor records it, and an automated integration test verifies the request, response, and recorded transaction in CI.
- Do not claim standards conformance or certification.

### Step 4: Requirements traceability

- Maintain a traceability matrix connecting each requirement to its design component, source location, test case, and latest result. Mark unverified requirements clearly.
- Example requirements from the original plan:

| Requirement ID | Example requirement | Verification method |
| --- | --- | --- |
| SYS-001 | Simulator supports independent synthetic subsystems | System/integration test |
| BUS-001 | Bus monitor identifies a missing response | Automated integration test |
| BUS-002 | Decoder rejects malformed input | Unit test |
| TEST-001 | Test executive enforces configured timeouts | Unit and integration tests |
| LOG-001 | Test results can be saved and retrieved | Persistence test |

### Step 5: Reports and evidence

- Machine-readable results and human-readable reports, with pass/fail/inconclusive status, repeatable test IDs and run IDs, and clear handling of test-run failures and simulator faults.
- Original plan ideas for persistence and metrics: SQLite for test runs and results, structured log files (timestamp, run ID, message ID, source, destination, raw data, decoded values, severity, result), and metrics such as messages per second, latency distribution, simulated message loss, and test duration.

### Fault injection coverage

Step 1 has drop, corrupt, delay, and error faults. The original plan's wider list of injected conditions and expected behavior:

| Injected condition | Expected observable behavior |
| --- | --- |
| Simulated node disconnect | Response timeout and node-unavailable event |
| Malformed message | Decoder rejection and diagnostic log |
| Incorrect parity (ARINC 429 module) | Integrity error |
| Delayed response | Timing violation |
| Missing response | Bus timeout |
| Out-of-range synthetic sensor | Range diagnostic / degraded state |
| Duplicate message | Duplicate detection or documented handling |

### Later / deferred

- **ARINC 429 decoder:** 32-bit words (label, SDI, data, SSM, parity), label formatting, bit-order handling, data-type decoding for selected synthetic labels, and invalid-parity tests. After the 1553 subset and test executive are reliable.
- **Optional Qt dashboard:** a client of the core libraries, not the center of the architecture. Original tabs: Aircraft Overview, Bus Monitor, Test Executive, Fault Manager, Requirements, Test Reports.
- **`spdlog`** for structured logging.
- **Optional hardware:** an isolated low-voltage microcontroller/CAN lab node acting as a synthetic subsystem through an adapter, only after the software simulation is stable.
- Other original-plan subsystems (fuel, navigation, flight control, landing gear) beyond the synthetic air-data and engine nodes from step 2. These are not scheduled in the README roadmap.

## Demos (from the original plan)

- **Normal operation:** show the synthetic subsystems publishing telemetry and inspect decoded bus traffic.
- **Failure and diagnosis:** disconnect a simulated node or inject a delayed response; show the timeout, diagnostic event, and test result.
- **Automated verification:** run a scenario suite, show pass/fail results, map results to requirements, and export a report.

## Build log / blog

Joseph plans to blog the journey of building and learning AeroTest, step by step. The blog lives outside this repository: the build log on his personal site, [78tacos.github.io/blog](https://78tacos.github.io/blog/) ("coming soon"), which is linked from his [GitHub profile README](https://github.com/78tacos). No separate blog-post schedule was found, so each finished step is a natural point for a post.

## Quality rules

- Report only measured results (test counts, coverage, performance) and state the conditions.
- Keep fault injection separate from normal protocol behavior, and make every injected fault reproducible.
- Synthetic frames only.

## Disclaimer

AeroTest is educational software. It is not certified, it is not DO-178C, and it is not flight software. It is not affiliated with Boeing or any aircraft manufacturer. Do not attach it to an aircraft, a vehicle, or other safety-critical equipment.
