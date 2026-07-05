#pragma once

#include <string>

namespace edgesense::hal {

class IMqttTransport {
 public:
  virtual ~IMqttTransport() = default;
  virtual bool connected() const = 0;
  virtual bool publish(const std::string& topic, const std::string& payload) = 0;
};

}  // namespace edgesense::hal

