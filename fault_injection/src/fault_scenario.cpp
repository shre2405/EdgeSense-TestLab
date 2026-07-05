#include "edgesense/fault/fault_scenario.hpp"

#include "edgesense/firmware/device_controller.hpp"
#include "edgesense/firmware/ota_validator.hpp"
#include "edgesense/sim/fake_peripherals.hpp"

#include <sstream>

namespace edgesense::fault {
namespace {

struct Rig {
  sim::FakeI2cSensors sensors;
  sim::FakeSpiFlash flash;
  sim::FakeUart uart;
  sim::FakeMqttTransport mqtt;
  sim::FakeWatchdog watchdog_hal;
  firmware::DiagnosticsManager diagnostics{uart};
  firmware::SensorManager sensor_manager{sensors, diagnostics};
  firmware::StorageManager storage{flash, diagnostics};
  firmware::TelemetryManager telemetry{mqtt, diagnostics, "edge-001"};
  firmware::WatchdogManager watchdog{watchdog_hal, diagnostics, 1000};
  firmware::DeviceController device{sensor_manager, storage, telemetry, watchdog};
};

}  // namespace

const char* name(FaultId id) {
  switch (id) {
    case FaultId::SensorTimeout: return "sensor_timeout";
    case FaultId::CorruptReading: return "corrupt_reading";
    case FaultId::SpiWriteFailure: return "spi_write_failure";
    case FaultId::MqttDisconnect: return "mqtt_disconnect";
    case FaultId::LowBattery: return "low_battery";
    case FaultId::OtaChecksumMismatch: return "ota_checksum_mismatch";
    case FaultId::WatchdogTimeout: return "watchdog_timeout";
  }
  return "unknown";
}

std::vector<ScenarioResult> run_campaign() {
  std::vector<ScenarioResult> results;
  {
    Rig rig;
    rig.sensors.set_status(hal::SensorChannel::Temperature, hal::IoStatus::Timeout);
    const auto cycle = rig.device.run_cycle();
    const bool contained = !cycle.measurement_valid && !cycle.stored && !cycle.published &&
                           rig.flash.write_count() == 0 && rig.mqtt.messages().empty() &&
                           rig.watchdog_hal.kick_count() == 1 &&
                           rig.diagnostics.health().sensor_faults == 1 &&
                           rig.uart.contains("SENSOR_TIMEOUT");
    results.push_back({FaultId::SensorTimeout, name(FaultId::SensorTimeout), contained,
                       "transaction rejected; no persistence/publication; watchdog serviced",
                       rig.diagnostics.health()});
  }
  {
    Rig rig;
    rig.sensors.set_value(hal::SensorChannel::Humidity, 140.0);
    const auto cycle = rig.device.run_cycle();
    const bool contained = !cycle.measurement_valid && rig.flash.write_count() == 0 &&
                           rig.mqtt.messages().empty() &&
                           rig.diagnostics.health().sensor_faults == 1 &&
                           rig.uart.contains("SENSOR_RANGE");
    results.push_back({FaultId::CorruptReading, name(FaultId::CorruptReading), contained,
                       "range violation rejected before persistence/publication",
                       rig.diagnostics.health()});
  }
  {
    Rig rig;
    rig.flash.fail_next_write();
    const auto cycle = rig.device.run_cycle();
    const bool contained = cycle.measurement_valid && !cycle.stored && cycle.published &&
                           rig.flash.write_count() == 0 && rig.mqtt.messages().size() == 1 &&
                           rig.diagnostics.health().storage_faults == 1 &&
                           rig.uart.contains("FLASH_WRITE");
    results.push_back({FaultId::SpiWriteFailure, name(FaultId::SpiWriteFailure), contained,
                       "storage failed; telemetry continued; health degraded",
                       rig.diagnostics.health()});
  }
  {
    Rig rig;
    rig.mqtt.set_connected(false);
    const auto cycle = rig.device.run_cycle();
    const bool contained = cycle.measurement_valid && cycle.stored && !cycle.published &&
                           rig.flash.write_count() == 1 && rig.mqtt.messages().empty() &&
                           rig.diagnostics.health().communication_faults == 1 &&
                           rig.uart.contains("MQTT_DISCONNECTED");
    results.push_back({FaultId::MqttDisconnect, name(FaultId::MqttDisconnect), contained,
                       "measurement retained locally; publish suppressed; health warning",
                       rig.diagnostics.health()});
  }
  {
    Rig rig;
    rig.sensors.set_value(hal::SensorChannel::Battery, 3.0);
    const auto cycle = rig.device.run_cycle();
    const bool contained = cycle.measurement_valid && cycle.stored && cycle.published &&
                           rig.diagnostics.health().low_battery &&
                           rig.mqtt.messages().size() == 1 &&
                           rig.mqtt.messages()[0].payload.find("\"low_battery\":true") !=
                               std::string::npos &&
                           rig.uart.contains("LOW_BATTERY");
    results.push_back({FaultId::LowBattery, name(FaultId::LowBattery), contained,
                       "sample accepted; warning propagated to diagnostics and telemetry",
                       rig.diagnostics.health()});
  }
  {
    firmware::OtaValidator validator("edgesense-rev-a");
    firmware::FirmwarePackage package{"2.0.0", {1, 2, 3}, 0xBADu, "edgesense-rev-a"};
    const bool detected =
        validator.validate(package, "1.0.0") == firmware::OtaStatus::ChecksumMismatch;
    results.push_back({FaultId::OtaChecksumMismatch, name(FaultId::OtaChecksumMismatch),
                       detected, "package rejected with ChecksumMismatch", {}});
  }
  {
    Rig rig;
    rig.watchdog_hal.elapse(1001);
    const bool detected = rig.watchdog.poll_reset() && rig.watchdog_hal.reset_count() == 1 &&
                          rig.diagnostics.health().watchdog_resets == 1;
    results.push_back({FaultId::WatchdogTimeout, name(FaultId::WatchdogTimeout),
                       detected && rig.uart.contains("WATCHDOG_RESET"), "WATCHDOG_RESET",
                       rig.diagnostics.health()});
  }
  return results;
}

std::string to_json(const std::vector<ScenarioResult>& results) {
  std::ostringstream out;
  out << "{\"schema\":\"edgesense.fault-campaign.v1\","
         "\"campaign_id\":\"edgesense_fault_campaign_v1\",\"scenarios\":[";
  for (std::size_t i = 0; i < results.size(); ++i) {
    const auto& result = results[i];
    if (i > 0) out << ',';
    out << "{\"id\":\"" << result.name << "\",\"detected\":"
        << (result.detected ? "true" : "false") << ",\"evidence\":\"" << result.evidence
        << "\",\"health_state\":\"" << result.health.state << "\"}";
  }
  out << "]}";
  return out.str();
}

}  // namespace edgesense::fault
