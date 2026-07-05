#pragma once

#include "edgesense/firmware/models.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edgesense::firmware {

class OtaValidator {
 public:
  explicit OtaValidator(std::string hardware_id);
  OtaStatus validate(const FirmwarePackage& package, const std::string& current_version) const;
 static std::uint32_t crc32(const std::vector<std::uint8_t>& data);

 private:
  struct Version {
    std::uint32_t major{0};
    std::uint32_t minor{0};
    std::uint32_t patch{0};
  };
  static bool parse_version(std::string_view text, Version& version) noexcept;
  std::string hardware_id_;
};

}  // namespace edgesense::firmware
