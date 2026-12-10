# 🧂 ESPHome — Water Softener Salt Level Monitor

Monitors the salt level of a water softener using a distance sensor — either a Time-of-Flight (VL53L0X) or an ultrasonic (RCWL-9620) unit — and integrates seamlessly with Home Assistant. Displays the fill level as a percentage and triggers a configurable alarm before the tank runs empty.

---

## Hardware

| Component | Model | Docs |
|---|---|---|
| Microcontroller | M5Stack AtomS3 Lite (ESP32-S3FN8) | [Documentation](https://docs.m5stack.com/en/core/AtomS3%20Lite) |
| Distance Sensor (option A) | M5Stack Unit ToF (VL53L0X) | [Documentation](https://docs.m5stack.com/en/unit/TOF) |
| Distance Sensor (option B) | M5Stack Ultrasonic Distance Unit I2C (RCWL-9620, U098-B1) | [Library / protocol](https://github.com/m5stack/M5Unit-Sonic) |

The AtomS3 Lite has a single Grove port, so exactly **one** sensor is connected at a time. Both drivers are part of the firmware; the active one is selected in Home Assistant (see [Selecting the Distance Sensor](#selecting-the-distance-sensor)).

### AtomS3 Lite — Specs

- SoC: ESP32-S3FN8, 8 MB Flash
- Integrated Wi-Fi, built-in 3D antenna
- Form factor: 24 × 24 × 9.5 mm
- Sensor connection: HY2.0-4P (PORT.A)
- USB Type-C for flashing & serial communication

### Unit ToF (VL53L0X) — Specs

- Technology: Time-of-Flight (940 nm laser)
- Measurement range: 3 cm – 200 cm (standard), up to 200 cm in long-range mode
- Accuracy: ±3%, resolution 1 mm
- Protocol: I2C, address `0x29`
- Connection: HY2.0-4P (SDA → G2, SCL → G1)

### Ultrasonic Distance Unit I2C (RCWL-9620) — Specs

- Technology: ultrasonic time-of-flight
- Measurement range: 2 cm – 450 cm (readings below 20 mm are discarded as invalid)
- Protocol: I2C, address `0x57`; one measurement takes ~120 ms
- Connection: HY2.0-4P (SDA → G2, SCL → G1)
- Driver: custom ESPHome component [`m5_sonic_i2c`](components/m5_sonic_i2c) in this repository (non-blocking, reports mm)

### Wiring

Both units use the same Grove cable on PORT.A:

```
AtomS3 Lite PORT.A  →  Unit ToF / Ultrasonic Unit
─────────────────────────────────────────────────
GND  (black)        →  GND
5V   (red)          →  5V
G2   (yellow, SDA)  →  SDA
G1   (white, SCL)   →  SCL
```

> **I2C bus speed:** The bus runs at **100 kHz** without a custom timeout. The ultrasonic unit is not detected at 400 kHz with a 100 µs timeout (empty bus scan). The VL53L0X works fine at 100 kHz as well.

---

## How It Works

The selected sensor periodically measures the distance from the sensor's underside to the salt surface. Since the sensor is mounted at the top of the tank, **larger distance = less salt**.

Both sensors feed a single, sensor-independent distance (`Salt Distance`, mm), so the fill level, the alarm and the calibration buttons exist only once:

```
VL53L0X  (m → mm, calibrate_linear) ─┐
                                     ├─► Salt Distance ─► heartbeat 600 s ─► moving average (5) ─► round
Ultrasonic (quantile 7/6) ───────────┘        │
                                              ├─► Fill Level
                                              └─► Salt Empty Error
```

Only the selected sensor is polled; the other one is suspended at boot and its values are never forwarded.

The fill level percentage is calculated from the measured distance:

```
Fill Level (%) = 100 × (Empty Distance − Measured Value) / (Empty Distance − Full Distance)
```

The alarm (`Salt Empty Error`) triggers once the fill level drops below a configurable threshold — well before the tank is physically empty.

---

## Alarm Logic

```
100% ──────────────────────────── FULL (Full Distance, e.g. 60 mm)
      │
      │   Normal operation
      │
 30% ──── RESET THRESHOLD (Threshold + Hysteresis)
      │        ↑ Alarm clears here (after refilling)
      │
 20% ──── ALARM THRESHOLD (Salt Warning Threshold)
      │        ↓ Salt Empty Error → PROBLEM
      │
  0% ──────────────────────────── EMPTY (Empty Distance, e.g. 530 mm)
```

### States

| Condition | Action |
|---|---|
| No alarm active **AND** fill level ≤ Threshold | `Salt Empty Error` → **Problem** |
| Alarm active **AND** fill level ≥ Threshold + Hysteresis | `Salt Empty Error` → **OK** |

The hysteresis prevents flapping: the reset point always sits above the alarm threshold — regardless of the configured values.

---

## Selecting the Distance Sensor

The select entity **`Distance Sensor`** (configuration category) offers:

- `ToF (VL53L0X)`
- `Ultrasonic (RCWL-9620)`

Changing the selection stores it in flash and **reboots the device**. After the reboot only the selected sensor is active, and the diagnostic text sensor **`Active Distance Sensor`** shows which one. Selecting the option that is already active does nothing.

The factory default (first boot only) is set via the substitution `default_distance_sensor` at the top of the YAML.

> **After switching sensors, recalibrate.** `Empty Distance` and `Full Distance` are kept across reboots and do not match the other sensor. Use `Calibrate Empty` / `Calibrate Full` (or set the values manually) after every sensor change.

> **Expected log entry:** When the ultrasonic unit is selected, the VL53L0X is not connected and logs `setup timeout` / `marked as failed` at every boot. This is harmless.

---

## Distance Correction (calibrate_linear)

The raw reading of a sensor can deviate from the real distance (mounting position, reflections, beam shape). A linear correction maps the measured value to the real distance. It is applied on the raw sensor, **before** the common filters, so `Salt Distance` always reports the corrected value.

- **ToF:** `calibrate_linear` is active on `tof_distance_raw`. The included points were measured for the author's installation — **replace them with your own**.
- **Ultrasonic:** a commented-out `calibrate_linear` block is prepared on `ultrasonic_distance_raw`. Ultrasonic readings are usually close to the real distance; enable it only if your measurements show a deviation.

### How to measure your own points

1. Temporarily comment out the `calibrate_linear` block of the active sensor and flash. `Salt Distance` now shows the uncorrected value.
2. At several salt levels (at least 3, ideally spread from full to empty), note:
   - the value of `Salt Distance` (measured), and
   - the real distance from the sensor's underside to the salt surface, measured with a ruler (real).
3. Enter the pairs as `measured -> real` and flash again:
   ```yaml
   - calibrate_linear:
       - 60 -> 60
       - 385 -> 290
       - 518 -> 440
   ```
4. Calibrate `Empty Distance` / `Full Distance` again afterwards, as they refer to the corrected distance.

With more than two points ESPHome fits a straight line through all of them (least squares). Use `method: exact` for a piecewise mapping that hits every point exactly — see the [ESPHome sensor filters documentation](https://esphome.io/components/sensor/).

---

## Ultrasonic: Mounting and False Echoes

The ultrasonic unit measures in a wide cone, not in a narrow beam like the ToF sensor. Objects at the edge of the cone — the top of the brine well, a ledge in the tank wall or a salt crust on the wall — return their own, **nearer** echo. The sensor then alternates between two fixed values (e.g. 297 mm and 409 mm), especially when the water surface is moving (brine draw, refill, regeneration) and its echo becomes weaker.

**Mounting:**

- Mount the sensor perpendicular to the surface, above a free area — away from the brine well and the tank wall.
- If a false echo remains, a short tube (approx. 5–10 cm) in front of the transducer narrows the cone.
- With a low salt level the water surface may lie above the remaining salt. The sensor then measures the water surface, which is physically correct.

**Filter:** The ultrasonic raw values use a `quantile` filter (0.85 over 7 readings, i.e. the second highest value) instead of a median. Since false echoes are always nearer than the real surface, the farther echo wins as soon as it appears at least twice in 7 readings. The first value is sent after 4 readings (~40 s), so a single wrong reading after boot does not stay in the moving average.

To check for false echoes, enable verbose logging temporarily and look at the raw readings:

```yaml
logger:
  logs:
    m5_sonic_i2c: VERBOSE
```

---

## Notable Defaults

- **WPA3** is enforced for Wi-Fi authentication (`min_auth_mode: WPA3`). If your router does not support WPA3, change this to `WPA2` in the YAML.
- **Bluetooth Proxy** is enabled by default, turning the device into a BT signal repeater for Home Assistant. If not needed, comment out the `esp32_ble_tracker` and `bluetooth_proxy` sections in the YAML.

---

## Configuration in Home Assistant

All parameters are configurable directly in HA as `number` / `select` entities:

| Entity | Unit | Default | Description |
|---|---|---|---|
| `Full Distance` | mm | 60 | Distance when tank is full (sensor close to salt) |
| `Empty Distance` | mm | 530 | Distance when tank is empty |
| `Salt Warning Threshold` | % | 20 | Fill level at which the alarm triggers |
| `Salt Warning Reset Hysteresis` | % | 10 | Additional buffer before alarm clears |
| `Distance Sensor` | – | ToF (VL53L0X) | Connected sensor type (change → reboot) |

The defaults of `Full Distance` / `Empty Distance` apply on the first boot only and are set via the substitutions `full_distance_initial` / `empty_distance_initial`. Afterwards the stored values are used.

**Validation:** `Empty Distance` must be greater than `Full Distance`. Invalid values are rejected (warning in the log) and the previous value is kept. Valid values are written to flash immediately.

**Calibration:** Use the `Calibrate Full` and `Calibrate Empty` buttons to store the current sensor reading as the respective reference value. Without a valid reading the buttons do nothing (warning in the log).

> **Note on empty calibration:** The VL53L0X does not measure accurately directly off a water surface. It is recommended to set the `Calibrate Empty` reference point at the level where the salt just barely protrudes above the water — not at the bare water surface.

### Entities Overview

| Entity | Type | Description |
|---|---|---|
| `Salt Distance` | Sensor (mm) | Distance from the selected sensor (corrected and filtered) |
| `Fill Level` | Sensor (%) | Calculated fill level |
| `Distance Sensor` | Select | Connected sensor type |
| `Active Distance Sensor` | Text Sensor | Sensor active since the last boot |
| `Salt Empty Error` | Binary Sensor | Problem alarm |
| `ESP32 Temperature` | Sensor (°C) | Internal chip temperature |
| `WiFi Signal` | Sensor (dBm) | Wi-Fi signal strength |
| `Uptime` | Sensor (s) | Time since last restart |
| `Restart` | Button | Restart with a 30 s cooldown |

### Upgrading from v1.0 (ToF-only) to v2.0

- The sensor `VL53L0x Distance` is replaced by **`Salt Distance`**. The old entity becomes unavailable in Home Assistant: delete it and update dashboards and automations. Its history is not carried over.
- `Empty Distance`, `Full Distance` and the warning settings keep their stored values.
- `Fill Level` no longer uses the `battery` device class (icon only); its long-term statistics continue.
- OTA updates are encrypted with the API key; `ota_password` is no longer used and can be removed from `secrets.yaml`. If the first OTA update to v2.0 fails, flash once via USB.
- The I2C bus runs at 100 kHz (was 400 kHz with a 100 µs timeout).
- If your old configuration had local adjustments (e.g. a `calibrate_linear` correction), carry them over to `tof_distance_raw`.

---

## Installation

### Prerequisites

- [ESPHome Add-on](https://esphome.io/guides/getting_started_hassio) installed in Home Assistant, **ESPHome 2026.11 or newer**
- `secrets.yaml` with the entries listed below

The custom component `m5_sonic_i2c` is loaded directly from this repository (`external_components`, release tag), so only the YAML file needs to be copied into the ESPHome dashboard — no `components` folder is required locally.

### secrets.yaml

Create a `secrets.yaml` file in the same directory as the YAML config and fill in your own values:

```yaml
# Example — replace all values with your own

wifi_ssid: "MyHomeNetwork"
wifi_password: "MyWifiPassword123"
fallback_password: "FallbackAP-Password456"
esp32-watersoftener_api_key: "aBcDeFgHiJkLmNoPqRsTuVwXyZ1234567890abcd="
```

> The API key is generated automatically by ESPHome when adding a new device (Base64 string, 32 bytes). It also encrypts OTA updates, so no separate OTA password is needed. Never commit `secrets.yaml` to version control.

### Flashing

The recommended way is via the **ESPHome Add-on in Home Assistant**:

- **First flash:** Connect the AtomS3 Lite via USB to the Home Assistant host, then use the ESPHome dashboard to flash.
- **All subsequent updates:** Flashed wirelessly over Wi-Fi (OTA) — no USB cable needed.

> **AtomS3 Lite download mode (USB only):** Hold the reset button for ~2 seconds until the internal green LED lights up, then release. The device is now ready for flashing.

CLI flashing is also possible if you have ESPHome installed locally:

```bash
esphome run esp-watersoftener.yaml
```

---

## Documentation & Links

- [ESPHome VL53L0X Component](https://esphome.io/components/sensor/vl53l0x.html)
- [ESPHome Template Sensor](https://esphome.io/components/sensor/template.html)
- [ESPHome External Components](https://esphome.io/components/external_components.html)
- [M5Unit-Sonic library (RCWL-9620 protocol)](https://github.com/m5stack/M5Unit-Sonic)
- [ESPHome Bluetooth Proxy](https://esphome.io/components/bluetooth_proxy.html)
- [ESPHome Add-on for Home Assistant](https://esphome.io/guides/getting_started_hassio)
- [M5Stack AtomS3 Lite Docs](https://docs.m5stack.com/en/core/AtomS3%20Lite)
- [M5Stack Unit ToF Docs](https://docs.m5stack.com/en/unit/TOF)
- [VL53L0X Datasheet](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/datasheet/hat/VL53L0X_en.pdf)
- [Home Assistant ESPHome Integration](https://www.home-assistant.io/integrations/esphome/)

---

## License

MIT
