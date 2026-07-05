#pragma once

#include "edgesense/firmware/diagnostics_manager.hpp"
#include "edgesense/firmware/models.hpp"
#include "edgesense/hal/i2c_sensor.hpp"

#include <optional>

namespace edgesense::firmware {

class SensorManager {
 public:
  SensorManager(hal::II2cSensorBus& bus, DiagnosticsManager& diagnostics);
  std::optional<Measurement> acquire(std::uint64_t sequence);

 private:
  bool valid(hal::SensorChannel channel, double value) const;
  hal::II2cSensorBus& bus_;
  DiagnosticsManager& diagnostics_;
};

}  // namespace edgesense::firmware

