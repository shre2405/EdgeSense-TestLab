#pragma once

#include "edgesense/firmware/sensor_manager.hpp"
#include "edgesense/firmware/storage_manager.hpp"
#include "edgesense/firmware/telemetry_manager.hpp"
#include "edgesense/firmware/watchdog_manager.hpp"

#include <cstdint>

namespace edgesense::firmware {

struct CycleResult {
  bool measurement_valid{false};
  bool stored{false};
  bool published{false};
};

class DeviceController {
 public:
  DeviceController(SensorManager& sensors, StorageManager& storage,
                   TelemetryManager& telemetry, WatchdogManager& watchdog);
  CycleResult run_cycle();

 private:
  SensorManager& sensors_;
  StorageManager& storage_;
  TelemetryManager& telemetry_;
  WatchdogManager& watchdog_;
  std::uint64_t sequence_{0};
};

}  // namespace edgesense::firmware

