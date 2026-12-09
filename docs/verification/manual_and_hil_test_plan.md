# Manual, Environment-Dependent & Hardware-in-the-Loop (HIL) Test Plan

The automated CTest suite verifies all headless C++20 core, protocol, fault-injection, scenario, traceability, logging, and SQLite persistence logic in CI. The tests below require kernel modules, container daemons, GUI toolkits, or physical bench hardware not present in GitHub-hosted runners and should be executed on a local Linux development machine or lab bench.

---

## 1. Linux Kernel `vcan0` SocketCAN Tests (`needs-vcan`)

**Preconditions:** Linux host with the `vcan` kernel module (`sudo` privileges).

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan || true
sudo ip link set up vcan0
cmake --preset gcc-debug -DAEROTEST_WERROR=ON
cmake --build --preset gcc-debug
ctest --test-dir build/gcc-debug -L needs-vcan --output-on-failure
```

| Test ID | Test Case | Pass Criteria |
| --- | --- | --- |
| `VCAN-01` | `SocketCanVcan.VcanRoundTrip` | Standard frame `0x321` round-trips with `timestamp > 0`, second receive times out, close/reopen succeeds. |
| `VCAN-02` | `SocketCanVcan.VcanExtendedRoundTrip` | 29-bit extended frame `0x18FF50E5` preserves `IdKind::Extended` and payload bytes. |
| `VCAN-03` | `SocketCanVcan.VcanRemoteFrame` | Remote request frame (`0x42`) preserves `remote_request = true` and empty data. |

---

## 2. Reproducible Docker Container Verification

**Preconditions:** Docker daemon running locally.

```bash
docker build -t aerotest:v1 .
docker run --rm aerotest:v1 --version
docker run --rm aerotest:v1 demo-1553
docker run --rm aerotest:v1 demo-429
docker run --rm aerotest:v1 bench 1000
```

| Test ID | Check | Pass Criteria |
| --- | --- | --- |
| `DOCK-01` | Clean image build | `docker build` exits 0 with all CTest tests passing inside the container. |
| `DOCK-02` | CLI demos in container | `demo-1553`, `demo-429`, and `bench 1000` each exit 0 with `PASSED` / throughput output. |

---

## 3. Code Coverage Report (`gcovr`)

**Preconditions:** `gcovr` installed (`sudo apt install gcovr`).

```bash
cmake -S . -B build/coverage -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="--coverage" \
  -DCMAKE_EXE_LINKER_FLAGS="--coverage"
cmake --build build/coverage
ctest --test-dir build/coverage -LE needs-vcan --output-on-failure
gcovr -r . --filter 'src/' --exclude-unreachable-branches --print-summary
```

| Test ID | Check | Pass Criteria |
| --- | --- | --- |
| `COV-01` | Line & branch coverage | Report generated for `src/`; record measured percentage and exact compiler/flags in verification notes. |

---

## 4. Optional Qt 6 / QML Dashboard Verification

**Preconditions:** Qt 6.4+ (`qt6-base-dev`, `qt6-declarative-dev`, `qml6-module-qtquick-controls`) installed on a desktop Linux machine.

```bash
cmake -S . -B build/ui -G Ninja -DAEROTEST_BUILD_UI=ON
cmake --build build/ui
./build/ui/ui/aerotest_ui
```

| Test ID | Tab / Feature | Pass Criteria |
| --- | --- | --- |
| `UI-01` | Launch & Window | Window opens cleanly with no QML console errors and all 6 tabs visible. |
| `UI-02` | Tab Navigation | Switching across Aircraft Overview, Bus Monitor, Test Executive, Fault Manager, Requirements, and Test Reports remains responsive. |
| `UI-03` | Core Isolation | Confirm `aerotest` library builds identically with `-DAEROTEST_BUILD_UI=OFF` (no Qt linkage in core). |

---

## 5. Raspberry Pi Pico + CAN Transceiver HIL Bench Tests

**Safety:** Low-voltage isolated bench setup only. Use a proper CAN transceiver and two 120 Ω termination resistors ([wiring guide](../../hardware/wiring_diagrams/pico_can_wiring.md)). Never attach to an aircraft or vehicle.

**Setup:**
1. Flash a Pico with `hardware/pico_controller/pico_can_node.cpp` integrated with your Pico MCP2515 SPI driver at `500 kbps`.
2. Bring up host `can0`:
   ```bash
   sudo ip link set can0 type can bitrate 500000
   sudo ip link set up can0
   ```

| Test ID | Scenario | Procedure | Pass Criteria |
| --- | --- | --- | --- |
| `HIL-01` | Demo A — Normal Engine Telemetry | Send CAN `0x200` on `can0` using `SocketCanBus{"can0"}`. | Pico replies with `0x201` `{96, 9, 90, 0}` (2400 RPM, 90 °C) within 50 ms; `BusMonitor` records Tx and Rx. |
| `HIL-02` | Demo B — Node Disconnect Fault | Unplug Pico power or CAN_H/CAN_L, send `0x200` on `can0`. | `SocketCanBus::receive` returns `Error::Timeout`; diagnostic event logged. |
| `HIL-03` | Demo C — Automated Verification | Run scenario suite with `--db lab_history.sqlite`, then `aerotest trace` and `aerotest history`. | JSON, JUnit XML, Markdown, SQLite row, and traceability report all reflect the run accurately. |
