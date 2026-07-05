#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace edgesense::hal {

class ISpiFlash {
 public:
  virtual ~ISpiFlash() = default;
  virtual bool write(std::size_t address, const std::vector<std::uint8_t>& bytes) = 0;
  virtual std::vector<std::uint8_t> read(std::size_t address, std::size_t length) const = 0;
  virtual std::size_t capacity() const = 0;
};

}  // namespace edgesense::hal

