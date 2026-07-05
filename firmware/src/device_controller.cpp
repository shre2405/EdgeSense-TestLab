#include "edgesense/firmware/device_controller.hpp"

namespace edgesense::firmware {

DeviceController::DeviceController(SensorManager& sensors, StorageManager& storage,
                                   TelemetryManager& telemetry, WatchdogManager& watchdog)
    : sensors_(sensors), storage_(storage), telemetry_(telemetry), watchdog_(watchdog) {}

CycleResult DeviceController::run_cycle() {
  watchdog_.poll_reset();
  CycleResult result;
  const auto measurement = sensors_.acquire(++sequence_);
  if (!measurement) {
    watchdog_.service();
    return result;
  }
  result.measurement_valid = true;
  result.stored = storage_.store(*measurement);
  result.published = telemetry_.publish(*measurement);
  watchdog_.service();
  return result;
}

}  // namespace edgesense::firmware
