#pragma once

#include "edgesense/hal/types.hpp"

namespace edgesense::hal {

class II2cSensorBus {
 public:
  virtual ~II2cSensorBus() = default;
  virtual SensorSample read(SensorChannel channel) = 0;
};

}  // namespace edgesense::hal

