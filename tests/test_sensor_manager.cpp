#include <catch2/catch_test_macros.hpp>

#include "edgesense/firmware/sensor_manager.hpp"
#include "edgesense/sim/fake_peripherals.hpp"

using namespace edgesense;

TEST_CASE("normal sensor acquisition returns all calibrated channels", "[unit][sensor]") {
  sim::FakeI2cSensors sensors;
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::SensorManager manager(sensors, diagnostics);

  const auto measurement = manager.acquire(42);

  REQUIRE(measurement.has_value());
  CHECK(measurement->sequence == 42);
  CHECK(measurement->temperature_c == 24.5);
  CHECK(measurement->humidity_pct == 48.0);
  CHECK(diagnostics.health().state == "healthy");
}

TEST_CASE("sensor timeout invalidates transaction and emits UART evidence", "[fault][sensor]") {
  sim::FakeI2cSensors sensors;
  sensors.set_status(hal::SensorChannel::Vibration, hal::IoStatus::Timeout);
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::SensorManager manager(sensors, diagnostics);

  CHECK_FALSE(manager.acquire(1).has_value());
  CHECK(uart.contains("SENSOR_TIMEOUT"));
  CHECK(diagnostics.health().sensor_faults == 1);
}

TEST_CASE("out of range values are rejected", "[fault][sensor]") {
  sim::FakeI2cSensors sensors;
  sensors.set_value(hal::SensorChannel::Temperature, 250.0);
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::SensorManager manager(sensors, diagnostics);

  CHECK_FALSE(manager.acquire(1).has_value());
  CHECK(uart.contains("SENSOR_RANGE"));
}

TEST_CASE("low battery remains valid but raises a diagnostic", "[fault][battery]") {
  sim::FakeI2cSensors sensors;
  sensors.set_value(hal::SensorChannel::Battery, 3.1);
  sim::FakeUart uart;
  firmware::DiagnosticsManager diagnostics(uart);
  firmware::SensorManager manager(sensors, diagnostics);

  REQUIRE(manager.acquire(1).has_value());
  CHECK(diagnostics.health().low_battery);
  CHECK(uart.contains("LOW_BATTERY"));
}

