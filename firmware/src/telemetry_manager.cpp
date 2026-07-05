#include "edgesense/firmware/telemetry_manager.hpp"

#include <iomanip>
#include <regex>
#include <sstream>
#include <utility>

namespace edgesense::firmware {

TelemetryManager::TelemetryManager(hal::IMqttTransport& mqtt, DiagnosticsManager& diagnostics,
                                   std::string device_id)
    : mqtt_(mqtt), diagnostics_(diagnostics), device_id_(std::move(device_id)) {}

std::string TelemetryManager::encode(const Measurement& m, const HealthSnapshot& health) const {
  std::ostringstream out;
  out << std::fixed << std::setprecision(3)
      << "{\"schema\":\"edgesense.telemetry.v1\",\"device_id\":\"" << device_id_
      << "\",\"sequence\":" << m.sequence
      << ",\"measurements\":{\"temperature_c\":" << m.temperature_c
      << ",\"humidity_pct\":" << m.humidity_pct
      << ",\"vibration_g\":" << m.vibration_g
      << ",\"battery_v\":" << m.battery_v
      << "},\"health\":{\"state\":\"" << health.state
      << "\",\"low_battery\":" << (health.low_battery ? "true" : "false")
      << ",\"sensor_faults\":" << health.sensor_faults
      << ",\"storage_faults\":" << health.storage_faults
      << ",\"communication_faults\":" << health.communication_faults
      << ",\"watchdog_resets\":" << health.watchdog_resets << "}}";
  return out.str();
}

bool TelemetryManager::publish(const Measurement& measurement) {
  if (!mqtt_.connected()) {
    diagnostics_.note_communication_fault();
    diagnostics_.record(Severity::Error, "MQTT_DISCONNECTED", "telemetry transport unavailable");
    return false;
  }
  const auto payload = encode(measurement, diagnostics_.health());
  if (!mqtt_.publish("devices/" + device_id_ + "/telemetry", payload)) {
    diagnostics_.note_communication_fault();
    diagnostics_.record(Severity::Error, "MQTT_PUBLISH", "telemetry publish rejected");
    return false;
  }
  return true;
}

bool TelemetryManager::validate_contract(const std::string& payload) {
  static const std::string number = R"(-?(?:0|[1-9]\d*)(?:\.\d+)?(?:[eE][+-]?\d+)?)";
  static const std::regex canonical(
      "^\\{\"schema\":\"edgesense\\.telemetry\\.v1\","
      "\"device_id\":\"[A-Za-z0-9._:-]+\","
      "\"sequence\":\\d+,"
      "\"measurements\":\\{\"temperature_c\":" + number +
      ",\"humidity_pct\":" + number +
      ",\"vibration_g\":" + number +
      ",\"battery_v\":" + number +
      "\\},\"health\":\\{\"state\":\"(?:healthy|warning|degraded)\","
      "\"low_battery\":(?:true|false),"
      "\"sensor_faults\":\\d+,"
      "\"storage_faults\":\\d+,"
      "\"communication_faults\":\\d+,"
      "\"watchdog_resets\":\\d+\\}\\}$");
  return std::regex_match(payload, canonical);
}

}  // namespace edgesense::firmware
