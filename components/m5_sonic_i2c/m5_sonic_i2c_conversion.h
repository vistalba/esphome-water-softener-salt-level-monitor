#pragma once

// Abhängigkeitsfreie Umrechnung (auch auf dem Host testbar).

#include <cmath>
#include <cstdint>

namespace esphome::m5_sonic_i2c {

static constexpr float MIN_VALID_MM = 20.0f;    // darunter: kein/ungültiges Echo
static constexpr float MAX_RANGE_MM = 4500.0f;  // Messbereich 2-450 cm

/// Rohdaten (3 Bytes, Big Endian, Einheit µm) -> Distanz in mm.
/// Liefert NAN für ungültige Messungen (< 20 mm), begrenzt auf 4500 mm (wie M5Unit-Sonic).
inline float raw_to_mm(const uint8_t data[3]) {
  const uint32_t raw = (uint32_t(data[0]) << 16) | (uint32_t(data[1]) << 8) | uint32_t(data[2]);
  // raw <= 0xFFFFFF (2^24) ist als float exakt darstellbar
  const float distance_mm = float(raw) / 1000.0f;
  if (distance_mm < MIN_VALID_MM)
    return NAN;
  return distance_mm > MAX_RANGE_MM ? MAX_RANGE_MM : distance_mm;
}

}  // namespace esphome::m5_sonic_i2c
