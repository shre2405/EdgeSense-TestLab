#include <catch2/catch_test_macros.hpp>

#include "edgesense/fault/fault_scenario.hpp"
#include "edgesense/firmware/telemetry_manager.hpp"
#include "edgesense/sim/fake_peripherals.hpp"

using namespace edgesense;

TEST_CASE("telemetry packet conforms to EdgeSense contract v1", "[telemetry][contract]") {
  sim::FakeMqttTransport mqtt;
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::TelemetryManager telemetry(mqtt, diagnostics, "edge-42");
  firmware::Measurement sample{21.25, 52.0, 0.2, 3.7, 99};

  const auto payload = telemetry.encode(sample, diagnostics.health());

  CHECK(firmware::TelemetryManager::validate_contract(payload));
  CHECK(payload.find("\"device_id\":\"edge-42\"") != std::string::npos);
  CHECK(payload.find("\"sequence\":99") != std::string::npos);
}

TEST_CASE("telemetry contract rejects incomplete and malformed packets", "[telemetry][contract]") {
  CHECK_FALSE(firmware::TelemetryManager::validate_contract(
      R"({"schema":"edgesense.telemetry.v1","device_id":"x"})"));
  CHECK_FALSE(firmware::TelemetryManager::validate_contract("{not-json}"));
  CHECK_FALSE(firmware::TelemetryManager::validate_contract(""));
}

TEST_CASE("telemetry contract rejects wrong types duplicates and unknown fields",
          "[telemetry][contract]") {
  sim::FakeMqttTransport mqtt;
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::TelemetryManager telemetry(mqtt, diagnostics, "edge-42");
  firmware::Measurement sample{21.25, 52.0, 0.2, 3.7, 99};
  const auto valid = telemetry.encode(sample, diagnostics.health());

  auto wrong_type = valid;
  const auto sequence = wrong_type.find("\"sequence\":99");
  wrong_type.replace(sequence, std::string("\"sequence\":99").size(), "\"sequence\":\"99\"");
  CHECK_FALSE(firmware::TelemetryManager::validate_contract(wrong_type));

  auto unexpected = valid;
  unexpected.insert(unexpected.size() - 1, ",\"debug\":true");
  CHECK_FALSE(firmware::TelemetryManager::validate_contract(unexpected));

  auto duplicate = valid;
  duplicate.insert(duplicate.size() - 1, ",\"sequence\":99");
  CHECK_FALSE(firmware::TelemetryManager::validate_contract(duplicate));
}

TEST_CASE("fault campaign detects every declared injected fault", "[fault][campaign]") {
  const auto results = fault::run_campaign();

  REQUIRE(results.size() == 7);
  for (const auto& result : results) {
    INFO("fault scenario: " << result.name);
    CHECK(result.detected);
    CHECK_FALSE(result.evidence.empty());
  }
}

TEST_CASE("fault injection report has stable machine-readable contract", "[fault][report]") {
  const auto report = fault::to_json(fault::run_campaign());

  CHECK(report.find("\"schema\":\"edgesense.fault-campaign.v1\"") != std::string::npos);
  CHECK(report.find("\"campaign_id\":\"edgesense_fault_campaign_v1\"") != std::string::npos);
  CHECK(report.find("\"id\":\"sensor_timeout\"") != std::string::npos);
  CHECK(report.find("\"id\":\"watchdog_timeout\"") != std::string::npos);
  CHECK(report.find("\"detected\":false") == std::string::npos);
}
