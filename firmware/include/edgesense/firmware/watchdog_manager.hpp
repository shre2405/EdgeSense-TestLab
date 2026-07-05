#pragma once

#include "edgesense/firmware/diagnostics_manager.hpp"
#include "edgesense/hal/watchdog.hpp"

#include <cstdint>

namespace edgesense::firmware {

class WatchdogManager {
 public:
  WatchdogManager(hal::IWatchdog& watchdog, DiagnosticsManager& diagnostics,
                  std::uint32_t timeout_ms);
  void service();
  bool poll_reset();

 private:
  hal::IWatchdog& watchdog_;
  DiagnosticsManager& diagnostics_;
  std::uint32_t observed_resets_{0};
};

}  // namespace edgesense::firmware

