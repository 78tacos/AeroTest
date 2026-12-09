# AeroTest System Architecture

AeroTest is a headless C++20 educational avionics bus simulator and automated verification platform. It is not certified, not DO-178C, and not flight software.

## Component Overview

```mermaid
flowchart TB
    CLI[aerotest CLI]

    subgraph CORE["AeroTest C++20 Library"]
        CAN[CAN Bus Interface<br/>LoopbackBus / SocketCanBus]
        MON[CAN BusMonitor]
        FI[FaultInjector]
        TR[TestRunner]
        YAML[YamlScenarioParser]
        SR[ScenarioRunner]
        M1553[MIL-STD-1553 Subset<br/>BC / RT / BM]
        TRACE[TraceabilityMatrix]
        LOG[EventLogger JSONL]
        REP[ResultsWriter<br/>JSON / JUnit / Markdown]
    end

    subgraph SUBS["Synthetic Subsystems"]
        AD[AirDataSubsystem]
        ENG[EngineSubsystem]
        ENGRT[EngineRemoteTerminal]
    end

    CLI --> YAML
    CLI --> SR
    CLI --> M1553
    CLI --> TRACE
    CLI --> REP
    SR --> CAN
    SR --> TR
    SR --> FI
    SR --> AD
    SR --> ENG
    CAN --> MON
    FI --> CAN
    M1553 --> ENGRT
    CORE --> LOG
```

## Architectural Principles

- **Headless core:** All simulation, protocol handling, fault injection, and test execution run without a GUI.
- **Explicit protocol separation:** Classical CAN (`Message`, `Bus`) and MIL-STD-1553 (`CommandWord`, `StatusWord`, `DataWord`, `Mil1553BusController`) keep protocol-specific types separate.
- **Separated fault injection:** Fault specs (`Drop`, `Corrupt`, `Delay`, `Error`, parity fault, RT disconnect, bus-channel disable) are injected externally rather than embedded in normal subsystem logic.
- **Passive monitoring:** `BusMonitor` (CAN) and `Mil1553Monitor` (1553) attach as non-owning taps to record traffic and fault events.
- **Evidence-first verification:** Scenario runs emit JSON, JUnit XML, and Markdown reports that feed directly into `TraceabilityMatrix`.
