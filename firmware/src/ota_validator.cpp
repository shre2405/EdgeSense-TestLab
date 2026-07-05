#include "edgesense/firmware/ota_validator.hpp"

#include <charconv>
#include <system_error>
#include <tuple>
#include <utility>

namespace edgesense::firmware {

OtaValidator::OtaValidator(std::string hardware_id) : hardware_id_(std::move(hardware_id)) {}

std::uint32_t OtaValidator::crc32(const std::vector<std::uint8_t>& data) {
  std::uint32_t crc = 0xFFFFFFFFu;
  for (const auto byte : data) {
    crc ^= byte;
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1u) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
  }
  return ~crc;
}

bool OtaValidator::parse_version(std::string_view text, Version& version) noexcept {
  if (text.empty()) return false;
  std::uint32_t parts[3]{};
  std::size_t start = 0;
  for (std::size_t index = 0; index < 3; ++index) {
    const auto separator = text.find('.', start);
    const bool last = index == 2;
    if ((last && separator != std::string_view::npos) ||
        (!last && separator == std::string_view::npos)) {
      return false;
    }
    const auto end = last ? text.size() : separator;
    if (end == start) return false;
    const char* first = text.data() + start;
    const char* final = text.data() + end;
    const auto parsed = std::from_chars(first, final, parts[index]);
    if (parsed.ec != std::errc{} || parsed.ptr != final) return false;
    start = end + 1;
  }
  version = {parts[0], parts[1], parts[2]};
  return true;
}

OtaStatus OtaValidator::validate(const FirmwarePackage& package,
                                 const std::string& current_version) const {
  if (package.image.empty()) return OtaStatus::EmptyImage;
  if (package.hardware_id != hardware_id_) return OtaStatus::HardwareMismatch;
  Version package_version;
  Version installed_version;
  if (!parse_version(package.version, package_version) ||
      !parse_version(current_version, installed_version)) {
    return OtaStatus::InvalidVersion;
  }
  if (std::tie(package_version.major, package_version.minor, package_version.patch) <=
      std::tie(installed_version.major, installed_version.minor, installed_version.patch)) {
    return OtaStatus::RollbackRejected;
  }
  if (crc32(package.image) != package.checksum) return OtaStatus::ChecksumMismatch;
  return OtaStatus::Accepted;
}

}  // namespace edgesense::firmware
