#include "edgesense/firmware/diagnostics_manager.hpp"

#include <sstream>
#include <utility>

namespace edgesense::firmware {

DiagnosticsManager::DiagnosticsManager(hal::IUart& uart) : uart_(uart) {}

const char* DiagnosticsManager::severity_name(Severity severity) {
  switch (severity) {
    case Severity::Info: return "INFO";
    case Severity::Warning: return "WARN";
    case Severity::Error: return "ERROR";
    case Severity::Critical: return "CRITICAL";
  }
  return "UNKNOWN";
}

void DiagnosticsManager::record(Severity severity, std::string code, std::string message) {
  DiagnosticEvent event{events_.size() + 1, severity, std::move(code), std::move(message)};
  events_.push_back(event);
  std::ostringstream line;
  line << "{\"seq\":" << event.sequence << ",\"severity\":\"" << severity_name(severity)
       << "\",\"code\":\"" << event.code << "\",\"message\":\"" << event.message << "\"}";
  uart_.write_line(line.str());
}

void DiagnosticsManager::note_sensor_fault() { ++health_.sensor_faults; }
void DiagnosticsManager::note_storage_fault() { ++health_.storage_faults; }
void DiagnosticsManager::note_communication_fault() { ++health_.communication_faults; }
void DiagnosticsManager::set_low_battery(bool value) { health_.low_battery = value; }
void DiagnosticsManager::set_watchdog_resets(std::uint32_t value) { health_.watchdog_resets = value; }
const std::vector<DiagnosticEvent>& DiagnosticsManager::events() const { return events_; }

HealthSnapshot DiagnosticsManager::health() const {
  HealthSnapshot snapshot = health_;
  if (snapshot.watchdog_resets > 0 || snapshot.storage_faults > 0) {
    snapshot.state = "degraded";
  } else if (snapshot.sensor_faults > 0 || snapshot.communication_faults > 0 ||
             snapshot.low_battery) {
    snapshot.state = "warning";
  } else {
    snapshot.state = "healthy";
  }
  return snapshot;
}

}  // namespace edgesense::firmware

