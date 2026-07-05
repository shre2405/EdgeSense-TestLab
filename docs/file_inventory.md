# File Inventory

## Build and CI

- `CMakeLists.txt` — separated firmware-core, simulator, fault, scenario, and
  test targets; pinned Catch2; strict warnings; CTest and Python tool tests.
- `.github/workflows/ci.yml` — Linux configure/build/test/report job and report
  artifact upload.
- `.gitignore` — generated build and Python cache exclusions.
- `README.md` — project purpose, prerequisites, and local commands.
- `LICENSE` — MIT terms for public use and redistribution.

## HAL

- `hal/include/edgesense/hal/types.hpp` — sensor channel/status/sample types.
- `i2c_sensor.hpp`, `spi_flash.hpp`, `uart.hpp`, `mqtt_transport.hpp`, and
  `watchdog.hpp` — hardware-neutral pure virtual device contracts.

## Firmware

- `models.hpp` — measurements, diagnostics, health, and OTA domain models.
- `sensor_manager.*` — acquisition, validation, timeout, and low-battery policy.
- `storage_manager.*` — framed fixed-point flash records with CRC and decoding.
- `telemetry_manager.*` — telemetry encoding, canonical contract checks, and publishing.
- `diagnostics_manager.*` — structured UART events and health aggregation.
- `ota_validator.*` — semantic version, hardware target, and CRC-32 checks.
- `watchdog_manager.*` — watchdog service and reset-observation policy.
- `device_controller.*` — end-to-end device-cycle orchestration.

## Simulation and fault injection

- `simulators/.../fake_peripherals.*` — controllable I2C, SPI, UART, MQTT, and
  watchdog implementations.
- `fault_injection/.../fault_scenario.*` — seven named fault definitions,
  campaign execution, and JSON serialization.
- `tools/scenario_runner.cpp` — standalone campaign executable producing raw
  evidence and diagnostic logs.

## Tests and tools

- `tests/test_sensor_manager.cpp` — sensor and battery unit tests.
- `tests/test_integration.cpp` — whole-device fake-peripheral integration tests.
- `tests/test_ota_watchdog.cpp` — OTA and watchdog verification.
- `tests/test_telemetry_faults.cpp` — telemetry and campaign/report contract tests.
- `tests/test_storage.cpp` — record round-trip, CRC, magic, and truncation tests.
- `tests/python/test_reporting.py` — report and traceability tool tests.
- `tests/fixtures/*` — adversarial JUnit and fault-campaign evidence fixtures.
- `tests/test_manifest.json` — requirement-to-test source of truth.
- `tools/run_validation.py` — one-command local/CI orchestrator.
- `tools/report_generator.py` — v2.2 JUnit aggregate reconciliation, exact
  fault inventory, versioned traceability, diagnostics, and status rendering.
- `tools/traceability_generator.py` — generated requirements matrix.
- `docs/architecture.md` — component boundaries and runtime/evidence flow.
- `docs/test_strategy.md` — verification levels, determinism, criteria, and evidence.
- `docs/fault_model.md` — fault mechanisms, containment, and expected diagnostics.
- `docs/traceability_matrix.md` — generated mapping for all 14 requirements.
- `docs/file_inventory.md` — this complete deliverable guide.
- `examples/reports/README.md` — explains non-authoritative sanitized examples.
- `examples/reports/sample_validation_report.json` — v2.2 report-shape example.

## Generated reports (ignored by Git)

- `reports/junit.xml` — CTest result exchange format.
- `reports/validation_report.json` — canonical combined validation evidence.
- `reports/validation_report.html` — human-readable dashboard.
- `reports/diagnostics.log` — campaign diagnostic capture.
- `reports/fault_campaign_raw.json` — raw simulator campaign output.
- `reports/fault_injection_summary.md` — concise fault-detection table.
