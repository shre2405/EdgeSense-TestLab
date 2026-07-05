# Test Strategy

## Scope and levels

The suite uses Catch2 v3 for C++ tests, CTest for orchestration, and Python
`unittest` for evidence-tool verification.

- Unit tests verify sensor policy, health accounting, OTA validation, telemetry
  contract enforcement, portable storage records, and watchdog semantics.
- Integration tests instantiate the complete controller with all fake
  peripherals and verify cross-module behavior.
- Fault tests inject transport, data-integrity, persistence, power, OTA, and
  liveness failures through explicit simulator controls.
- Campaign tests ensure every declared fault is detected and the report contract
  contains no missed scenarios.
- Tool tests verify JUnit parsing, failure propagation, and traceability coverage.

## Determinism

Fakes have no wall-clock, thread, socket, or filesystem dependency. Watchdog time
advances only through `elapse()`, sensor values are explicit, and one-shot
transport failures are consumed by the next operation. This makes runs
repeatable on developer workstations and CI agents.

## Entry and exit criteria

Entry requires a C++17 compiler, CMake, Ninja, Python, and the pinned Catch2
dependency. Exit requires:

1. all CTest cases pass;
2. all seven injected faults are detected;
3. fresh JSON and HTML reports generate successfully with PASS status;
4. every requirement in the manifest maps to at least one test.

## Evidence

`tools/run_validation.py` creates `junit.xml`, `validation_report.json`,
`validation_report.html`, `diagnostics.log`, `fault_campaign_raw.json`, and
`fault_injection_summary.md`. CI uploads the whole `reports/` directory even
when a preceding validation step fails.

The v2.2 report generator is fail-closed. It derives actual JUnit `testcase`
status and cross-validates declared `tests`, `failures`, `errors`, and `skipped`
counts at suite and root levels. Mismatches produce `ERROR` with declared and
derived counts in JSON diagnostics. It requires the exact fault-campaign schema,
campaign ID, and seven expected scenario IDs. It also requires the versioned
14-requirement manifest and verifies every mapped test appears in parsed JUnit
evidence. Empty, skipped, missing, malformed, contradictory, truncated,
substituted, or unmapped evidence produces `ERROR`; executed test or fault
failures produce `FAIL`. The runner deletes only its configured report output
directory before each run and regenerates evidence even after CTest failure.
