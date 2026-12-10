#pragma once

// Dependency-free conversion (also testable on the host).

#include <cmath>
#include <cstdint>

namespace esphome::m5_sonic_i2c {

static constexpr float MIN_VALID_MM = 20.0f;    // below: no/invalid echo
static constexpr float MAX_RANGE_MM = 4500.0f;  // measuring range 2-450 cm

/// Raw data (3 bytes, big endian, unit µm) -> distance in mm.
/// Returns NAN for invalid measurements (< 20 mm), clamped to 4500 mm (like M5Unit-Sonic).
inline float raw_to_mm(const uint8_t data[3]) {
  const uint32_t raw = (uint32_t(data[0]) << 16) | (uint32_t(data[1]) << 8) | uint32_t(data[2]);
  // raw <= 0xFFFFFF (2^24) is exactly representable as float
  const float distance_mm = float(raw) / 1000.0f;
  if (distance_mm < MIN_VALID_MM)
    return NAN;
  return distance_mm > MAX_RANGE_MM ? MAX_RANGE_MM : distance_mm;
}

}  // namespace esphome::m5_sonic_i2c
