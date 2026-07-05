# EdgeSense-TestLab v2.2

EdgeSense-TestLab is a host-based C++17 firmware validation project for an
industrial environmental sensor node. Production-style control logic is compiled
as a native library and exercised through hardware abstraction interfaces using
deterministic simulated peripherals and fault injection.

It is not an Arduino project and needs no physical device.

## What it validates

- temperature, humidity, vibration, and battery acquisition;
- portable flash-record persistence with framing and CRC-32;
- structured UART diagnostics and device-health counters;
- MQTT-style telemetry encoding and canonical contract validation;
- recoverable sensor, flash, transport, battery, and watchdog failures;
- OTA target, version, rollback, non-empty image, and CRC-32 integrity checks;
- fail-closed JSON/HTML/JUnit validation evidence.

The CMake targets deliberately separate `edgesense_firmware_core`,
`edgesense_simulators`, `edgesense_fault_injection`, and `edgesense_tests`.

## Quick start

Prerequisites: CMake 3.20+, a C++17 compiler, Ninja, Python 3.9+, and network
access on the first configure so CMake can retrieve pinned Catch2 v3.7.1.

```console
python tools/run_validation.py
```

The runner cleans `reports/`, configures and builds with warnings-as-errors,
runs CTest and the fault campaign, and always creates a fresh report. Its result
is one of `PASS`, `FAIL`, or `ERROR`. PASS requires real JUnit testcase records
whose test, failure, error, and skipped counts match every suite/root aggregate;
the exact versioned seven-scenario fault campaign; and versioned traceability
mappings resolved to tests present in that JUnit evidence. Missing, malformed,
contradictory, truncated, substituted, or unmapped evidence cannot pass.

Manual build:

```console
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DEDGESENSE_WARNINGS_AS_ERRORS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Sample output

```text
100% tests passed, 0 tests failed
Executed 7 deterministic fault scenarios: PASS
[EdgeSense] Validation PASS. Reports: .../reports.
Reason: all required tests and fault scenarios passed
```

Generated evidence includes `validation_report.json`, `validation_report.html`,
`junit.xml`, `diagnostics.log`, and `fault_injection_summary.md`. Sanitized
examples live in `examples/reports/`; the generated `reports/` directory is
ignored by Git.

## Scope and limitations

This is host-based functional validation, not hardware-in-the-loop testing.
The I2C, SPI, UART, MQTT, and watchdog implementations are deterministic fakes;
they do not reproduce electrical timing, DMA, interrupts, bus contention, radio
stacks, flash wear, or board-level faults.

Telemetry checking enforces the canonical EdgeSense v1 packet contract. It is
not a general JSON parser or full JSON Schema implementation.

OTA CRC-32 provides accidental-corruption detection only. It does not provide
cryptographic authenticity, signing, secure boot, key management, or a durable
hardware-backed anti-rollback counter.

See `docs/architecture.md`, `docs/test_strategy.md`, `docs/fault_model.md`, and
`docs/traceability_matrix.md` for design and verification details.

## License

EdgeSense-TestLab is available under the [MIT License](LICENSE).
