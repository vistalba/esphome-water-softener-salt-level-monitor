#pragma once

#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"

namespace esphome::m5_sonic_i2c {

/// M5Stack Ultrasonic Distance Unit I2C (RCWL-9620).
/// Publishes the distance in millimeters (mm). Invalid measurements -> NaN.
class M5SonicI2C : public sensor::Sensor, public PollingComponent, public i2c::I2CDevice {
 public:
  void dump_config() override;
  void update() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  void read_result_();
  void report_error_(const char *message);

  bool measuring_{false};
  bool error_reported_{false};
};

}  // namespace esphome::m5_sonic_i2c
