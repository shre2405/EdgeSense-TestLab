#pragma once

#include <cstdint>
#include <string>

namespace edgesense::hal {

enum class SensorChannel { Temperature, Humidity, Vibration, Battery };
enum class IoStatus { Ok, Timeout, BusError };

struct SensorSample {
  IoStatus status{IoStatus::Ok};
  double value{0.0};
};

inline const char* to_string(SensorChannel channel) {
  switch (channel) {
    case SensorChannel::Temperature: return "temperature_c";
    case SensorChannel::Humidity: return "humidity_pct";
    case SensorChannel::Vibration: return "vibration_g";
    case SensorChannel::Battery: return "battery_v";
  }
  return "unknown";
}

}  // namespace edgesense::hal

