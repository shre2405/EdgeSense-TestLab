# Traceability Matrix

Generated from `tests/test_manifest.json`. Test names correspond to Catch2 cases.

| Requirement | Verification objective | Test case(s) | Level |
|---|---|---|---|
| REQ-SEN-001 | Acquire temperature, humidity, vibration, and battery measurements. | `edgesense.normal sensor acquisition returns all calibrated channels` | Unit |
| REQ-SEN-002 | Detect sensor transport timeout and reject the transaction. | `edgesense.sensor timeout invalidates transaction and emits UART evidence` | Fault |
| REQ-SEN-003 | Reject physically invalid sensor values. | `edgesense.out of range values are rejected`<br>`edgesense.invalid measurement is neither stored nor published` | Unit/Integration |
| REQ-STO-001 | Persist accepted measurements to SPI flash. | `edgesense.device cycle stores, publishes, and services watchdog` | Integration |
| REQ-STO-002 | Diagnose flash write failure without blocking telemetry. | `edgesense.SPI failure is diagnosed without suppressing telemetry` | Fault |
| REQ-COM-001 | Publish telemetry conforming to the canonical EdgeSense packet contract. | `edgesense.telemetry packet conforms to EdgeSense contract v1`<br>`edgesense.telemetry contract rejects wrong types duplicates and unknown fields` | Contract |
| REQ-COM-002 | Retain local data and diagnose MQTT disconnection. | `edgesense.MQTT disconnect is diagnosed after local storage succeeds` | Integration/Fault |
| REQ-DIA-001 | Emit structured UART diagnostics and health state. | `edgesense.UART diagnostics use stable machine-readable fields`<br>`edgesense.low battery remains valid but raises a diagnostic` | Unit/Integration |
| REQ-OTA-001 | Validate target, version, and CRC32 before accepting firmware. | `edgesense.OTA accepts a newer compatible package with valid CRC32`<br>`edgesense.OTA checksum mismatch is rejected`<br>`edgesense.OTA rejects malformed version and wrong hardware` | Unit/Security |
| REQ-OTA-002 | Prevent firmware rollback and same-version reinstall. | `edgesense.OTA version rollback and same-version reinstall are rejected` | Security |
| REQ-WDG-001 | Simulate watchdog service and timeout reset evidence. | `edgesense.watchdog timeout produces reset and critical diagnostic`<br>`edgesense.watchdog service prevents a reset`<br>`edgesense.repeated recoverable sensor faults continue servicing watchdog` | Unit/Fault |
| REQ-FLT-001 | Detect every declared fault and produce a stable campaign report. | `edgesense.fault campaign detects every declared injected fault`<br>`edgesense.fault injection report has stable machine-readable contract` | Campaign |
| REQ-STO-003 | Persist portable framed records and reject corrupt records. | `edgesense.storage record round-trips through simulated flash`<br>`edgesense.storage decoder rejects corrupt CRC`<br>`edgesense.storage decoder rejects bad magic`<br>`edgesense.storage decoder rejects short record` | Unit/Integration |
| REQ-REP-001 | Fail closed when validation evidence is empty, skipped, missing, or malformed. | `edgesense.report_tool_tests` | Tooling |

Coverage: **14/14 requirements mapped**.
