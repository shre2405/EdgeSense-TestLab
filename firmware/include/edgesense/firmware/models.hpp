#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace edgesense::firmware {

struct Measurement {
  double temperature_c{0.0};
  double humidity_pct{0.0};
  double vibration_g{0.0};
  double battery_v{0.0};
  std::uint64_t sequence{0};
};

enum class Severity { Info, Warning, Error, Critical };

struct DiagnosticEvent {
  std::uint64_t sequence{0};
  Severity severity{Severity::Info};
  std::string code;
  std::string message;
};

struct HealthSnapshot {
  std::uint32_t sensor_faults{0};
  std::uint32_t storage_faults{0};
  std::uint32_t communication_faults{0};
  std::uint32_t watchdog_resets{0};
  bool low_battery{false};
  std::string state{"healthy"};
};

struct FirmwarePackage {
  std::string version;
  std::vector<std::uint8_t> image;
  std::uint32_t checksum{0};
  std::string hardware_id;
};

enum class OtaStatus {
  Accepted,
  InvalidVersion,
  RollbackRejected,
  HardwareMismatch,
  ChecksumMismatch,
  EmptyImage
};

}  // namespace edgesense::firmware

