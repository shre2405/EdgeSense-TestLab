#include "edgesense/sim/fake_peripherals.hpp"

#include <algorithm>
#include <stdexcept>

namespace edgesense::sim {

FakeI2cSensors::FakeI2cSensors() {
  samples_[hal::SensorChannel::Temperature] = {hal::IoStatus::Ok, 24.5};
  samples_[hal::SensorChannel::Humidity] = {hal::IoStatus::Ok, 48.0};
  samples_[hal::SensorChannel::Vibration] = {hal::IoStatus::Ok, 0.12};
  samples_[hal::SensorChannel::Battery] = {hal::IoStatus::Ok, 3.85};
}

hal::SensorSample FakeI2cSensors::read(hal::SensorChannel channel) {
  return samples_.at(channel);
}

void FakeI2cSensors::set_value(hal::SensorChannel channel, double value) {
  samples_[channel].value = value;
}

void FakeI2cSensors::set_status(hal::SensorChannel channel, hal::IoStatus status) {
  samples_[channel].status = status;
}

FakeSpiFlash::FakeSpiFlash(std::size_t capacity) : memory_(capacity, 0xFF) {}

bool FakeSpiFlash::write(std::size_t address, const std::vector<std::uint8_t>& bytes) {
  if (fail_next_) {
    fail_next_ = false;
    return false;
  }
  if (address + bytes.size() > memory_.size()) return false;
  std::copy(bytes.begin(), bytes.end(), memory_.begin() + static_cast<std::ptrdiff_t>(address));
  ++write_count_;
  return true;
}

std::vector<std::uint8_t> FakeSpiFlash::read(std::size_t address, std::size_t length) const {
  if (address + length > memory_.size()) throw std::out_of_range("flash read out of range");
  return {memory_.begin() + static_cast<std::ptrdiff_t>(address),
          memory_.begin() + static_cast<std::ptrdiff_t>(address + length)};
}

std::size_t FakeSpiFlash::capacity() const { return memory_.size(); }
void FakeSpiFlash::fail_next_write() { fail_next_ = true; }
std::size_t FakeSpiFlash::write_count() const { return write_count_; }

void FakeUart::write_line(const std::string& line) { lines_.push_back(line); }
const std::vector<std::string>& FakeUart::lines() const { return lines_; }

bool FakeUart::contains(const std::string& token) const {
  return std::any_of(lines_.begin(), lines_.end(),
                     [&](const auto& line) { return line.find(token) != std::string::npos; });
}

bool FakeMqttTransport::connected() const { return connected_; }

bool FakeMqttTransport::publish(const std::string& topic, const std::string& payload) {
  if (!connected_ || fail_next_) {
    fail_next_ = false;
    return false;
  }
  messages_.push_back({topic, payload});
  return true;
}

void FakeMqttTransport::set_connected(bool value) { connected_ = value; }
void FakeMqttTransport::fail_next_publish() { fail_next_ = true; }
const std::vector<PublishedMessage>& FakeMqttTransport::messages() const { return messages_; }

void FakeWatchdog::configure(std::uint32_t timeout_ms) {
  timeout_ms_ = timeout_ms;
  elapsed_ms_ = 0;
}

void FakeWatchdog::kick() {
  elapsed_ms_ = 0;
  ++kick_count_;
}

bool FakeWatchdog::reset_occurred() const { return reset_occurred_; }
std::uint32_t FakeWatchdog::reset_count() const { return reset_count_; }

void FakeWatchdog::elapse(std::uint32_t elapsed_ms) {
  if (timeout_ms_ == 0) return;
  elapsed_ms_ += elapsed_ms;
  while (elapsed_ms_ >= timeout_ms_) {
    elapsed_ms_ -= timeout_ms_;
    ++reset_count_;
    reset_occurred_ = true;
  }
}

std::uint32_t FakeWatchdog::kick_count() const { return kick_count_; }

}  // namespace edgesense::sim

