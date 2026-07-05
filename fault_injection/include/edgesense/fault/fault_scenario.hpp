#pragma once

#include "edgesense/firmware/models.hpp"

#include <string>
#include <vector>

namespace edgesense::fault {

enum class FaultId {
  SensorTimeout,
  CorruptReading,
  SpiWriteFailure,
  MqttDisconnect,
  LowBattery,
  OtaChecksumMismatch,
  WatchdogTimeout
};

struct ScenarioResult {
  FaultId id;
  std::string name;
  bool detected;
  std::string evidence;
  firmware::HealthSnapshot health;
};

const char* name(FaultId id);
std::vector<ScenarioResult> run_campaign();
std::string to_json(const std::vector<ScenarioResult>& results);

}  // namespace edgesense::fault

