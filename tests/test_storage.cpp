#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "edgesense/firmware/storage_manager.hpp"
#include "edgesense/sim/fake_peripherals.hpp"

using namespace edgesense;

TEST_CASE("storage record round-trips through simulated flash", "[storage]") {
  sim::FakeSpiFlash flash;
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::StorageManager storage(flash, diagnostics);
  const firmware::Measurement original{-12.345, 67.125, 0.123456, 3.701, 987654321};

  REQUIRE(storage.store(original));
  const auto restored = storage.load(0);

  REQUIRE(restored.has_value());
  CHECK(restored->temperature_c == Catch::Approx(original.temperature_c));
  CHECK(restored->humidity_pct == Catch::Approx(original.humidity_pct));
  CHECK(restored->vibration_g == Catch::Approx(original.vibration_g));
  CHECK(restored->battery_v == Catch::Approx(original.battery_v));
  CHECK(restored->sequence == original.sequence);
}

TEST_CASE("storage decoder rejects corrupt CRC", "[storage][fault]") {
  auto record = firmware::StorageManager::encode_record({20.0, 40.0, 0.1, 3.8, 1});
  record[10] ^= 0x80;
  CHECK_FALSE(firmware::StorageManager::decode_record(record).has_value());
}

TEST_CASE("storage decoder rejects bad magic", "[storage][fault]") {
  auto record = firmware::StorageManager::encode_record({20.0, 40.0, 0.1, 3.8, 1});
  record[0] = 'X';
  CHECK_FALSE(firmware::StorageManager::decode_record(record).has_value());
}

TEST_CASE("storage decoder rejects short record", "[storage][fault]") {
  auto record = firmware::StorageManager::encode_record({20.0, 40.0, 0.1, 3.8, 1});
  record.resize(12);
  CHECK_FALSE(firmware::StorageManager::decode_record(record).has_value());
}
