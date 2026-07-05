#include "edgesense/firmware/storage_manager.hpp"

#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <vector>

namespace edgesense::firmware {
namespace {

constexpr std::uint8_t kMagic[] = {'E', 'S', 'R', '2'};
constexpr std::uint8_t kRecordVersion = 1;
constexpr std::uint16_t kPayloadLength = 24;
constexpr std::size_t kHeaderLength = 7;
constexpr std::size_t kCrcLength = 4;

void append_u16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
  bytes.push_back(static_cast<std::uint8_t>(value));
  bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
}

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
  for (unsigned shift = 0; shift < 32; shift += 8) {
    bytes.push_back(static_cast<std::uint8_t>(value >> shift));
  }
}

void append_u64(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
  for (unsigned shift = 0; shift < 64; shift += 8) {
    bytes.push_back(static_cast<std::uint8_t>(value >> shift));
  }
}

std::uint16_t read_u16(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
  return static_cast<std::uint16_t>(bytes[offset]) |
         static_cast<std::uint16_t>(bytes[offset + 1]) << 8u;
}

std::uint32_t read_u32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
  std::uint32_t value = 0;
  for (unsigned index = 0; index < 4; ++index) {
    value |= static_cast<std::uint32_t>(bytes[offset + index]) << (index * 8u);
  }
  return value;
}

std::uint64_t read_u64(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
  std::uint64_t value = 0;
  for (unsigned index = 0; index < 8; ++index) {
    value |= static_cast<std::uint64_t>(bytes[offset + index]) << (index * 8u);
  }
  return value;
}

std::int32_t signed_from_u32(std::uint32_t value) {
  if (value <= static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
    return static_cast<std::int32_t>(value);
  }
  return static_cast<std::int32_t>(
      static_cast<std::int64_t>(value) - (static_cast<std::int64_t>(1) << 32));
}

}  // namespace

StorageManager::StorageManager(hal::ISpiFlash& flash, DiagnosticsManager& diagnostics)
    : flash_(flash), diagnostics_(diagnostics) {}

std::uint32_t StorageManager::crc32(const std::vector<std::uint8_t>& data, std::size_t length) {
  std::uint32_t crc = 0xFFFFFFFFu;
  for (std::size_t index = 0; index < length; ++index) {
    crc ^= data[index];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1u) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
  }
  return ~crc;
}

std::vector<std::uint8_t> StorageManager::encode_record(const Measurement& measurement) {
  std::vector<std::uint8_t> bytes;
  bytes.reserve(kHeaderLength + kPayloadLength + kCrcLength);
  bytes.insert(bytes.end(), std::begin(kMagic), std::end(kMagic));
  bytes.push_back(kRecordVersion);
  append_u16(bytes, kPayloadLength);
  append_u32(bytes, static_cast<std::uint32_t>(
                        static_cast<std::int32_t>(std::llround(measurement.temperature_c * 1000.0))));
  append_u32(bytes, static_cast<std::uint32_t>(std::llround(measurement.humidity_pct * 1000.0)));
  append_u32(bytes, static_cast<std::uint32_t>(std::llround(measurement.vibration_g * 1000000.0)));
  append_u32(bytes, static_cast<std::uint32_t>(std::llround(measurement.battery_v * 1000.0)));
  append_u64(bytes, measurement.sequence);
  append_u32(bytes, crc32(bytes, bytes.size()));
  return bytes;
}

std::optional<Measurement> StorageManager::decode_record(
    const std::vector<std::uint8_t>& record) {
  if (record.size() < kHeaderLength + kCrcLength) return std::nullopt;
  for (std::size_t index = 0; index < std::size(kMagic); ++index) {
    if (record[index] != kMagic[index]) return std::nullopt;
  }
  if (record[4] != kRecordVersion || read_u16(record, 5) != kPayloadLength) {
    return std::nullopt;
  }
  const std::size_t expected_size = kHeaderLength + kPayloadLength + kCrcLength;
  if (record.size() != expected_size) return std::nullopt;
  if (read_u32(record, expected_size - kCrcLength) !=
      crc32(record, expected_size - kCrcLength)) {
    return std::nullopt;
  }
  Measurement measurement;
  measurement.temperature_c =
      static_cast<double>(signed_from_u32(read_u32(record, 7))) / 1000.0;
  measurement.humidity_pct = static_cast<double>(read_u32(record, 11)) / 1000.0;
  measurement.vibration_g = static_cast<double>(read_u32(record, 15)) / 1000000.0;
  measurement.battery_v = static_cast<double>(read_u32(record, 19)) / 1000.0;
  measurement.sequence = read_u64(record, 23);
  return measurement;
}

bool StorageManager::store(const Measurement& measurement) {
  const auto bytes = encode_record(measurement);
  if (next_address_ + bytes.size() > flash_.capacity()) {
    diagnostics_.note_storage_fault();
    diagnostics_.record(Severity::Error, "FLASH_FULL", "measurement partition exhausted");
    return false;
  }
  if (!flash_.write(next_address_, bytes)) {
    diagnostics_.note_storage_fault();
    diagnostics_.record(Severity::Error, "FLASH_WRITE", "SPI flash write failed");
    return false;
  }
  next_address_ += bytes.size();
  return true;
}

std::optional<Measurement> StorageManager::load(std::size_t address) const {
  if (address + kHeaderLength > flash_.capacity()) return std::nullopt;
  const auto header = flash_.read(address, kHeaderLength);
  const auto payload_length = read_u16(header, 5);
  const auto record_length = kHeaderLength + payload_length + kCrcLength;
  if (payload_length != kPayloadLength || address + record_length > flash_.capacity()) {
    return std::nullopt;
  }
  return decode_record(flash_.read(address, record_length));
}

std::size_t StorageManager::next_address() const { return next_address_; }

}  // namespace edgesense::firmware
