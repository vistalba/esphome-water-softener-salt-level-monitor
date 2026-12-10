#include "m5_sonic_i2c.h"
#include "m5_sonic_i2c_conversion.h"

#include <cmath>

#include "esphome/core/log.h"

namespace esphome::m5_sonic_i2c {

static const char *const TAG = "m5_sonic_i2c";

// Protocol according to the M5Stack library M5Unit-Sonic (SONIC_I2C::getDistance):
// write 0x01 -> wait ~120 ms -> read 3 bytes (big endian) -> value / 1000 = mm.
static constexpr uint8_t CMD_START_MEASUREMENT = 0x01;
static constexpr uint32_t MEASUREMENT_TIME_MS = 120;

void M5SonicI2C::dump_config() {
  LOG_SENSOR("", "M5Stack Ultrasonic I2C (RCWL-9620)", this);
  LOG_I2C_DEVICE(this);
  LOG_UPDATE_INTERVAL(this);
}

void M5SonicI2C::update() {
  if (this->measuring_) {
    ESP_LOGV(TAG, "Previous measurement still running, skipping");
    return;
  }
  const uint8_t cmd = CMD_START_MEASUREMENT;
  if (this->write(&cmd, 1) != i2c::ERROR_OK) {
    this->report_error_("I2C write failed (sensor not connected?)");
    return;
  }
  this->measuring_ = true;
  // Non-blocking: read the result via the scheduler once the measurement time has elapsed.
  this->set_timeout("read", MEASUREMENT_TIME_MS, [this]() { this->read_result_(); });
}

void M5SonicI2C::read_result_() {
  this->measuring_ = false;
  uint8_t data[3];
  if (this->read(data, sizeof(data)) != i2c::ERROR_OK) {
    this->report_error_("I2C read failed");
    return;
  }
  const float distance_mm = raw_to_mm(data);
  if (std::isnan(distance_mm)) {
    this->report_error_("Invalid reading (< 20 mm)");
    return;
  }

  if (this->error_reported_) {
    ESP_LOGI(TAG, "Readings valid again");
    this->error_reported_ = false;
    this->status_clear_warning();
  }
  ESP_LOGV(TAG, "Distance: %.0f mm", distance_mm);
  this->publish_state(distance_mm);
}

void M5SonicI2C::report_error_(const char *message) {
  // Warn only on the first error of a series, then log at VERBOSE only (no log flooding).
  if (!this->error_reported_) {
    ESP_LOGW(TAG, "%s", message);
    this->error_reported_ = true;
    this->status_set_warning();
  } else {
    ESP_LOGV(TAG, "%s", message);
  }
  this->publish_state(NAN);
}

}  // namespace esphome::m5_sonic_i2c
