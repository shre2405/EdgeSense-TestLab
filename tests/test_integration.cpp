#include <catch2/catch_test_macros.hpp>

#include "edgesense/firmware/device_controller.hpp"
#include "edgesense/sim/fake_peripherals.hpp"

using namespace edgesense;

namespace {
struct TestRig {
  sim::FakeI2cSensors sensors;
  sim::FakeSpiFlash flash;
  sim::FakeUart uart;
  sim::FakeMqttTransport mqtt;
  sim::FakeWatchdog watchdog_hal;
  firmware::DiagnosticsManager diagnostics{uart};
  firmware::SensorManager sensor_manager{sensors, diagnostics};
  firmware::StorageManager storage{flash, diagnostics};
  firmware::TelemetryManager telemetry{mqtt, diagnostics, "edge-test-01"};
  firmware::WatchdogManager watchdog{watchdog_hal, diagnostics, 500};
  firmware::DeviceController device{sensor_manager, storage, telemetry, watchdog};
};
}

TEST_CASE("device cycle stores, publishes, and services watchdog", "[integration]") {
  TestRig rig;
  const auto result = rig.device.run_cycle();

  CHECK(result.measurement_valid);
  CHECK(result.stored);
  CHECK(result.published);
  CHECK(rig.flash.write_count() == 1);
  REQUIRE(rig.mqtt.messages().size() == 1);
  CHECK(rig.mqtt.messages()[0].topic == "devices/edge-test-01/telemetry");
  CHECK(rig.watchdog_hal.kick_count() == 1);
}

TEST_CASE("SPI failure is diagnosed without suppressing telemetry", "[integration][fault]") {
  TestRig rig;
  rig.flash.fail_next_write();
  const auto result = rig.device.run_cycle();

  CHECK_FALSE(result.stored);
  CHECK(result.published);
  CHECK(rig.uart.contains("FLASH_WRITE"));
  CHECK(rig.diagnostics.health().storage_faults == 1);
}

TEST_CASE("MQTT disconnect is diagnosed after local storage succeeds", "[integration][fault]") {
  TestRig rig;
  rig.mqtt.set_connected(false);
  const auto result = rig.device.run_cycle();

  CHECK(result.stored);
  CHECK_FALSE(result.published);
  CHECK(rig.uart.contains("MQTT_DISCONNECTED"));
  CHECK(rig.diagnostics.health().communication_faults == 1);
}

TEST_CASE("invalid measurement is neither stored nor published", "[integration][fault]") {
  TestRig rig;
  rig.sensors.set_value(hal::SensorChannel::Humidity, -1.0);
  const auto result = rig.device.run_cycle();

  CHECK_FALSE(result.measurement_valid);
  CHECK(rig.flash.write_count() == 0);
  CHECK(rig.mqtt.messages().empty());
}

TEST_CASE("UART diagnostics use stable machine-readable fields", "[diagnostics]") {
  TestRig rig;
  rig.mqtt.set_connected(false);
  rig.device.run_cycle();

  REQUIRE_FALSE(rig.uart.lines().empty());
  CHECK(rig.uart.lines()[0].find("\"severity\":\"ERROR\"") != std::string::npos);
  CHECK(rig.uart.lines()[0].find("\"code\":\"MQTT_DISCONNECTED\"") != std::string::npos);
}

TEST_CASE("repeated recoverable sensor faults continue servicing watchdog",
          "[integration][watchdog][fault]") {
  TestRig rig;
  rig.sensors.set_status(hal::SensorChannel::Temperature, hal::IoStatus::Timeout);

  for (int cycle = 0; cycle < 5; ++cycle) {
    rig.watchdog_hal.elapse(400);
    const auto result = rig.device.run_cycle();
    CHECK_FALSE(result.measurement_valid);
    CHECK_FALSE(rig.watchdog.poll_reset());
  }

  CHECK(rig.watchdog_hal.kick_count() == 5);
  CHECK(rig.watchdog_hal.reset_count() == 0);
  CHECK(rig.diagnostics.health().sensor_faults == 5);
}
