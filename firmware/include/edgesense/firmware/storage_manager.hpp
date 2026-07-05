#pragma once

#include "edgesense/firmware/diagnostics_manager.hpp"
#include "edgesense/firmware/models.hpp"
#include "edgesense/hal/spi_flash.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace edgesense::firmware {

class StorageManager {
 public:
  StorageManager(hal::ISpiFlash& flash, DiagnosticsManager& diagnostics);
  bool store(const Measurement& measurement);
  std::optional<Measurement> load(std::size_t address) const;
  std::size_t next_address() const;
  static std::vector<std::uint8_t> encode_record(const Measurement& measurement);
  static std::optional<Measurement> decode_record(const std::vector<std::uint8_t>& record);

 private:
  static std::uint32_t crc32(const std::vector<std::uint8_t>& data, std::size_t length);
  hal::ISpiFlash& flash_;
  DiagnosticsManager& diagnostics_;
  std::size_t next_address_{0};
};

}  // namespace edgesense::firmware
