# Architecture

## System context

EdgeSense-TestLab compiles embedded-style firmware as a native host library. The
firmware sees only pure virtual HAL contracts; deterministic fakes implement
those contracts for tests. This makes control-flow and error-policy tests
reproducible in CI. A real RTOS/BSP port would still need target-specific
drivers, timing analysis, allocation policy, and hardware validation.

```text
Tests / fault campaign / scenario runner
                 |
        DeviceController
       /       |        \
 Sensor   Storage   Telemetry  Watchdog  OTA
 Manager  Manager    Manager   Manager   Validator
       \       |        |        /
             HAL interfaces
       I2C  SPI  UART  MQTT  watchdog
                 |
       deterministic simulators
```

## Firmware modules

- `SensorManager` reads a coherent four-channel sample, applies finite/range
  checks, rejects incomplete transactions, and flags low battery separately.
- `StorageManager` writes fixed binary records to an append-only simulated flash
  partition and reports capacity or bus failures.
- `TelemetryManager` creates versioned JSON packets and publishes to a
  device-scoped MQTT-style topic.
- `DiagnosticsManager` owns structured events, emits UART JSON lines, and
  aggregates device-health counters and state.
- `OtaValidator` verifies hardware identity, strict `major.minor.patch` ordering,
  downgrade prevention, non-empty payload, and IEEE CRC-32.
- `WatchdogManager` configures/services the HAL watchdog and converts simulated
  resets into critical diagnostics.
- `DeviceController` sequences acquisition, local persistence, telemetry, and
  watchdog service while preserving failure isolation.

## Runtime and evidence flow

A normal cycle acquires and validates a measurement, appends it to flash,
publishes telemetry, then services the watchdog. Invalid measurement
transactions stop before storage or publication. Storage and communication
failures do not suppress one another. Every operational failure updates health
and emits structured UART evidence.

The scenario executable performs a deterministic seven-fault campaign. Python
tooling merges its evidence with CTest JUnit results into a versioned JSON report
and a human-readable HTML dashboard.

For v2.2, report acceptance is inventory-based: JUnit suite/root aggregates must
match testcase-derived status counts, the exact versioned seven-fault campaign
must be present, and the versioned 14-requirement manifest must map to executed
testcase names before PASS is possible.

## Build target boundaries

- `edgesense_firmware_core` contains firmware managers and depends only on HAL
  contracts.
- `edgesense_simulators` contains host fake peripherals and depends on HAL only.
- `edgesense_fault_injection` composes firmware core with simulators.
- `edgesense_tests` links all three with Catch2.

Simulator and fault-injection include paths are not exported by the firmware
core target.

## Persistence record

Flash records use `ESR2` magic, a format version, little-endian payload length,
fixed-point measurement fields, a 64-bit sequence, and CRC-32 over header and
payload. This removes compiler ABI padding and native floating-point layout from
persisted data. It does not yet model erase blocks, wear, or interrupted writes.
