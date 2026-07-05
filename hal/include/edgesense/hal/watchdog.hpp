#pragma once

#include <cstdint>

namespace edgesense::hal {

class IWatchdog {
 public:
  virtual ~IWatchdog() = default;
  virtual void configure(std::uint32_t timeout_ms) = 0;
  virtual void kick() = 0;
  virtual bool reset_occurred() const = 0;
  virtual std::uint32_t reset_count() const = 0;
};

}  // namespace edgesense::hal

