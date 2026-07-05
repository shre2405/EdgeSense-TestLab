#pragma once

#include "edgesense/hal/i2c_sensor.hpp"
#include "edgesense/hal/mqtt_transport.hpp"
#include "edgesense/hal/spi_flash.hpp"
#include "edgesense/hal/uart.hpp"
#include "edgesense/hal/watchdog.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace edgesense::sim {

class FakeI2cSensors : public hal::II2cSensorBus {
 public:
  FakeI2cSensors();
  hal::SensorSample read(hal::SensorChannel channel) override;
  void set_value(hal::SensorChannel channel, double value);
  void set_status(hal::SensorChannel channel, hal::IoStatus status);

 private:
  std::map<hal::SensorChannel, hal::SensorSample> samples_;
};

class FakeSpiFlash : public hal::ISpiFlash {
 public:
  explicit FakeSpiFlash(std::size_t capacity = 4096);
  bool write(std::size_t address, const std::vector<std::uint8_t>& bytes) override;
  std::vector<std::uint8_t> read(std::size_t address, std::size_t length) const override;
  std::size_t capacity() const override;
  void fail_next_write();
  std::size_t write_count() const;

 private:
  std::vector<std::uint8_t> memory_;
  bool fail_next_{false};
  std::size_t write_count_{0};
};

class FakeUart : public hal::IUart {
 public:
  void write_line(const std::string& line) override;
  const std::vector<std::string>& lines() const;
  bool contains(const std::string& token) const;

 private:
  std::vector<std::string> lines_;
};

struct PublishedMessage {
  std::string topic;
  std::string payload;
};

class FakeMqttTransport : public hal::IMqttTransport {
 public:
  bool connected() const override;
  bool publish(const std::string& topic, const std::string& payload) override;
  void set_connected(bool value);
  void fail_next_publish();
  const std::vector<PublishedMessage>& messages() const;

 private:
  bool connected_{true};
  bool fail_next_{false};
  std::vector<PublishedMessage> messages_;
};

class FakeWatchdog : public hal::IWatchdog {
 public:
  void configure(std::uint32_t timeout_ms) override;
  void kick() override;
  bool reset_occurred() const override;
  std::uint32_t reset_count() const override;
  void elapse(std::uint32_t elapsed_ms);
  std::uint32_t kick_count() const;

 private:
  std::uint32_t timeout_ms_{0};
  std::uint32_t elapsed_ms_{0};
  std::uint32_t reset_count_{0};
  std::uint32_t kick_count_{0};
  bool reset_occurred_{false};
};

}  // namespace edgesense::sim

