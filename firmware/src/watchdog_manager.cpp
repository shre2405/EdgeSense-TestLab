#include "edgesense/firmware/watchdog_manager.hpp"

namespace edgesense::firmware {

WatchdogManager::WatchdogManager(hal::IWatchdog& watchdog, DiagnosticsManager& diagnostics,
                                 std::uint32_t timeout_ms)
    : watchdog_(watchdog), diagnostics_(diagnostics) {
  watchdog_.configure(timeout_ms);
  observed_resets_ = watchdog_.reset_count();
}

void WatchdogManager::service() { watchdog_.kick(); }

bool WatchdogManager::poll_reset() {
  if (!watchdog_.reset_occurred() || watchdog_.reset_count() == observed_resets_) return false;
  observed_resets_ = watchdog_.reset_count();
  diagnostics_.set_watchdog_resets(observed_resets_);
  diagnostics_.record(Severity::Critical, "WATCHDOG_RESET", "watchdog timeout reset observed");
  return true;
}

}  // namespace edgesense::firmware

