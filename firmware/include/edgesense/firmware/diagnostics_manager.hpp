#pragma once

#include "edgesense/firmware/models.hpp"
#include "edgesense/hal/uart.hpp"

#include <string>
#include <vector>

namespace edgesense::firmware {

class DiagnosticsManager {
 public:
  explicit DiagnosticsManager(hal::IUart& uart);
  void record(Severity severity, std::string code, std::string message);
  void note_sensor_fault();
  void note_storage_fault();
  void note_communication_fault();
  void set_low_battery(bool value);
  void set_watchdog_resets(std::uint32_t value);
  const std::vector<DiagnosticEvent>& events() const;
  HealthSnapshot health() const;

  static const char* severity_name(Severity severity);

 private:
  hal::IUart& uart_;
  std::vector<DiagnosticEvent> events_;
  HealthSnapshot health_;
};

}  // namespace edgesense::firmware

