#include <catch2/catch_test_macros.hpp>

#include "edgesense/firmware/ota_validator.hpp"
#include "edgesense/firmware/watchdog_manager.hpp"
#include "edgesense/sim/fake_peripherals.hpp"

using namespace edgesense;

TEST_CASE("OTA accepts a newer compatible package with valid CRC32", "[ota]") {
  firmware::OtaValidator validator("edgesense-rev-a");
  firmware::FirmwarePackage package{"1.2.0", {1, 2, 3, 4}, 0, "edgesense-rev-a"};
  package.checksum = firmware::OtaValidator::crc32(package.image);

  CHECK(validator.validate(package, "1.1.9") == firmware::OtaStatus::Accepted);
}

TEST_CASE("OTA checksum mismatch is rejected", "[ota][fault]") {
  firmware::OtaValidator validator("edgesense-rev-a");
  firmware::FirmwarePackage package{"2.0.0", {1, 2, 3}, 1234, "edgesense-rev-a"};

  CHECK(validator.validate(package, "1.0.0") == firmware::OtaStatus::ChecksumMismatch);
}

TEST_CASE("OTA version rollback and same-version reinstall are rejected", "[ota][security]") {
  firmware::OtaValidator validator("edgesense-rev-a");
  firmware::FirmwarePackage package{"1.9.9", {1}, 0, "edgesense-rev-a"};
  package.checksum = firmware::OtaValidator::crc32(package.image);

  CHECK(validator.validate(package, "2.0.0") == firmware::OtaStatus::RollbackRejected);
  package.version = "2.0.0";
  CHECK(validator.validate(package, "2.0.0") == firmware::OtaStatus::RollbackRejected);
}

TEST_CASE("OTA rejects malformed version and wrong hardware", "[ota]") {
  firmware::OtaValidator validator("edgesense-rev-a");
  firmware::FirmwarePackage package{"release-2", {1}, 0, "edgesense-rev-a"};
  package.checksum = firmware::OtaValidator::crc32(package.image);
  CHECK(validator.validate(package, "1.0.0") == firmware::OtaStatus::InvalidVersion);
  package.version = "2.0.0";
  package.hardware_id = "edgesense-rev-b";
  CHECK(validator.validate(package, "1.0.0") == firmware::OtaStatus::HardwareMismatch);
}

TEST_CASE("OTA malformed version metadata never throws", "[ota][robustness]") {
  firmware::OtaValidator validator("edgesense-rev-a");
  firmware::FirmwarePackage package{"2.0.0", {1}, 0, "edgesense-rev-a"};
  package.checksum = firmware::OtaValidator::crc32(package.image);
  const std::vector<std::string> malformed{
      "", "-1.0.0", "1.-2.0", "1.2.-3", "1.2", "1.2.3.4",
      "one.2.3", "1.two.3", "1.2.three", "4294967296.0.0",
      "999999999999999999999999.1.0"};

  for (const auto& version : malformed) {
    INFO("version: " << version);
    package.version = version;
    CHECK_NOTHROW(validator.validate(package, "1.0.0"));
    CHECK(validator.validate(package, "1.0.0") == firmware::OtaStatus::InvalidVersion);
  }
}

TEST_CASE("watchdog timeout produces reset and critical diagnostic", "[watchdog][fault]") {
  sim::FakeWatchdog watchdog_hal;
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::WatchdogManager watchdog(watchdog_hal, diagnostics, 250);

  watchdog_hal.elapse(251);

  CHECK(watchdog.poll_reset());
  CHECK(watchdog_hal.reset_count() == 1);
  CHECK(diagnostics.health().watchdog_resets == 1);
  CHECK(uart.contains("WATCHDOG_RESET"));
}

TEST_CASE("watchdog service prevents a reset", "[watchdog]") {
  sim::FakeWatchdog watchdog_hal;
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::WatchdogManager watchdog(watchdog_hal, diagnostics, 250);

  watchdog_hal.elapse(200);
  watchdog.service();
  watchdog_hal.elapse(200);

  CHECK_FALSE(watchdog.poll_reset());
}
