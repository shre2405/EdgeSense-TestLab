#include "edgesense/firmware/sensor_manager.hpp"

#include <array>
#include <cmath>
#include <string>

namespace edgesense::firmware {

SensorManager::SensorManager(hal::II2cSensorBus& bus, DiagnosticsManager& diagnostics)
    : bus_(bus), diagnostics_(diagnostics) {}

bool SensorManager::valid(hal::SensorChannel channel, double value) const {
  if (!std::isfinite(value)) return false;
  switch (channel) {
    case hal::SensorChannel::Temperature: return value >= -40.0 && value <= 125.0;
    case hal::SensorChannel::Humidity: return value >= 0.0 && value <= 100.0;
    case hal::SensorChannel::Vibration: return value >= 0.0 && value <= 50.0;
    case hal::SensorChannel::Battery: return value >= 0.0 && value <= 5.5;
  }
  return false;
}

std::optional<Measurement> SensorManager::acquire(std::uint64_t sequence) {
  Measurement measurement;
  measurement.sequence = sequence;
  const std::array<hal::SensorChannel, 4> channels{
      hal::SensorChannel::Temperature, hal::SensorChannel::Humidity,
      hal::SensorChannel::Vibration, hal::SensorChannel::Battery};

  for (const auto channel : channels) {
    const auto sample = bus_.read(channel);
    const std::string name = hal::to_string(channel);
    if (sample.status != hal::IoStatus::Ok) {
      diagnostics_.note_sensor_fault();
      diagnostics_.record(Severity::Error, "SENSOR_TIMEOUT", name + " read failed");
      return std::nullopt;
    }
    if (!valid(channel, sample.value)) {
      diagnostics_.note_sensor_fault();
      diagnostics_.record(Severity::Error, "SENSOR_RANGE", name + " outside valid range");
      return std::nullopt;
    }
    switch (channel) {
      case hal::SensorChannel::Temperature: measurement.temperature_c = sample.value; break;
      case hal::SensorChannel::Humidity: measurement.humidity_pct = sample.value; break;
      case hal::SensorChannel::Vibration: measurement.vibration_g = sample.value; break;
      case hal::SensorChannel::Battery: measurement.battery_v = sample.value; break;
    }
  }

  const bool low_battery = measurement.battery_v < 3.3;
  diagnostics_.set_low_battery(low_battery);
  if (low_battery) {
    diagnostics_.record(Severity::Warning, "LOW_BATTERY", "battery below 3.3 V threshold");
  }
  return measurement;
}

}  // namespace edgesense::firmware

