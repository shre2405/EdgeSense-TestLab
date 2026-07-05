#pragma once

#include "edgesense/firmware/diagnostics_manager.hpp"
#include "edgesense/firmware/models.hpp"
#include "edgesense/hal/mqtt_transport.hpp"

#include <string>

namespace edgesense::firmware {

class TelemetryManager {
 public:
  TelemetryManager(hal::IMqttTransport& mqtt, DiagnosticsManager& diagnostics,
                   std::string device_id);
  std::string encode(const Measurement& measurement, const HealthSnapshot& health) const;
  bool publish(const Measurement& measurement);
  static bool validate_contract(const std::string& payload);

 private:
  hal::IMqttTransport& mqtt_;
  DiagnosticsManager& diagnostics_;
  std::string device_id_;
};

}  // namespace edgesense::firmware
