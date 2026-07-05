#pragma once

#include <string>

namespace edgesense::hal {

class IUart {
 public:
  virtual ~IUart() = default;
  virtual void write_line(const std::string& line) = 0;
};

}  // namespace edgesense::hal

