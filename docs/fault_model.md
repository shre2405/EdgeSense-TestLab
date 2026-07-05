# Fault Model

| Fault | Injection mechanism | Expected containment | Detection evidence |
|---|---|---|---|
| Sensor timeout | Channel returns `IoStatus::Timeout` | Reject measurement; no store/publish | `SENSOR_TIMEOUT` |
| Corrupt reading | Channel returns out-of-range value | Reject coherent transaction | `SENSOR_RANGE` |
| SPI write failure | Next flash write returns false | Continue telemetry; mark degraded | `FLASH_WRITE` |
| MQTT disconnect | Transport reports disconnected | Preserve flash record; mark warning | `MQTT_DISCONNECTED` |
| Low battery | Battery value below 3.3 V | Accept sample; warn operator | `LOW_BATTERY` |
| OTA checksum mismatch | Declared CRC differs from computed CRC-32 | Reject package before install | `ChecksumMismatch` |
| Watchdog timeout | Simulated elapsed time exceeds deadline | Record reset count and critical event | `WATCHDOG_RESET` |

Fault controls belong to simulators, not firmware. Production logic responds only
to HAL return values and therefore does not contain test-only branches.

Campaign oracles verify containment state as well as diagnostics: whether a
measurement was accepted, stored, published, reflected in health, and whether
the watchdog remained serviced. Log substring presence alone is not sufficient.

OTA checksum injection validates integrity rejection only. CRC-32 is not a
security mechanism and this project does not claim signed or authenticated OTA.

The campaign currently models single faults. Simultaneous faults, flash wear,
packet retry/backoff, sensor drift, brownout interruption during OTA, and
power-loss recovery are suitable extensions but are outside this baseline.
