# ESPHome Winsen CO Sensors

[![ESPHome](https://img.shields.io/badge/ESPHome-Compatible-blue.svg)](https://esphome.io/)
[![License: MIT](https://img.shields.io/badge/License-MIT-darkred.svg)](https://opensource.org/licenses/MIT)

ESPHome external components for Winsen electrochemical carbon monoxide (CO) sensors.

> 🟢 **NB**: Examples of using uart debug and commands directly in yaml (without custom components) are available in the [example](example/) folder.

## Supported Sensors

<img src="https://www.winsen-sensor.com/d/pic/newpic/ze07-co.jpg" alt="ZE07-CO" height="200"><img src="https://www.winsen-sensor.com/d/pic/newpic/ze15.jpg" alt="ZE15-CO" height="200"><img src="https://www.winsen-sensor.com/d/pic/newpic/ze730-co.jpg" alt="ZE730-CO" height="200">

| Sensor | Range | Resolution | Status | Component |
|--------|-------|------------|--------|-----------|
| **ZE07-CO** | 0-500 ppm | 0.1 ppm | ✅ Tested | `ze07_co` |
| **ZE15-CO** | 0-500 ppm | 0.1 ppm | ✅ Tested | `ze15_co` |
| **ZE730-CO** | 0-1000 ppm | 1 ppm | ✅ Tested | `ze730_co` |

## Features

- 📊 **Carbon Monoxide (CO)** measurement in ppm
- 🔄 **Automatic mode selection** based on configuration (ZE15-CO, ZE730-CO)
- 🔄 **Dual mode support** for ZE07-CO (Passive/Q&A modes)
- 🚨 **Sensor fault detection** (ZE15-CO, ZE730-CO)
- 🏠 **Home Assistant** integration ready
- 📡 **UART communication** at 9600 baud
- 🎯 **Resolution**: 0.1 ppm (ZE07-CO, ZE15-CO), 1 ppm (ZE730-CO)

## Installation

### External Component

```yaml
external_components:
  - source: github://Bjk8kds/esphome-winsen-co-sensor
    components: [ ze07_co, ze15_co, ze730_co ]
```

### Local Installation

1. Copy the `components/ze07_co`, `components/ze15_co` or `components/ze730_co` folder to your ESPHome configuration directory
2. Use the component in your YAML configuration

## Wiring

### ZE07-CO

| ZE07-CO Pin | ESP32 Pin | Function |
|-------------|-----------|----------|
| PIN 15 | 5V | Power Supply (5-12V DC) |
| PIN 5, 14 | GND | Ground |
| PIN 8 | GPIO16 | TX → ESP RX (3.0V level) |
| PIN 7 | GPIO17 | RX ← ESP TX (required for Q&A mode) |

### ZE15-CO

| ZE15-CO Pin | ESP32 Pin | Function |
|-------------|-----------|----------|
| PIN 15 | 5V | Power Supply (5-12V DC) |
| PIN 5, 14 | GND | Ground |
| PIN 8 | GPIO16 | TX → ESP RX (3.0V level) |
| PIN 7 | GPIO17 | RX ← ESP TX (for Q&A mode) |

### ZE730-CO

| ZE730-CO Pin | ESP32 Pin | Function |
|--------------|-----------|----------|
| PIN 1 | 5V | Power Supply (5V ±0.5V DC) |
| PIN 2 | GND | Ground |
| PIN 8 | GPIO16 | TX → ESP RX (3.3V level) |
| PIN 9 | GPIO17 | RX ← ESP TX (3.3V level, for Q&A mode) |

> ⚠️ **Note**: ESP TX to sensor RX connection is only required for Q&A mode.
> For ZE07-CO, Passive mode without TX assumes the module is in its default
> initiative upload mode (the component cannot send the mode command without TX).

> ℹ️ **UART voltage level (ZE07-CO / ZE15-CO)**: Winsen's manuals specify the UART
> pins at a **3.0V** level (measured on a ZE15-CO: PIN1 ≈ 3.0V, TXD idle ≈ 3.0V).
> Winsen has confirmed that both modules can be connected directly to the ESP32's
> 3.3V UART pins in both directions (TXD ↔ RXD, common ground).
> For 5V hosts, a current-limiting resistor is recommended.
>
> ZE730-CO uses a 3.3V level on both pins.

> ⚠️ **ZE730-CO**: the supply range is narrower than ZE07/ZE15 (5V ±0.5V, not 5-12V).

## Configuration

### ZE07-CO

ZE07-CO requires **explicit mode selection**:

#### Passive Mode (Default)
```yaml
sensor:
  - platform: ze07_co
    mode: PASSIVE  # Continuous data every second
    co:
      name: "CO Level"
```

#### Q&A Mode
```yaml
sensor:
  - platform: ze07_co
    mode: QA
    update_interval: 60s  # Minimum 5s, default 60s
    co:
      name: "CO Level"
```

### ZE15-CO

The component **automatically selects the operating mode** based on your configuration:

#### Real-time Monitoring (Initiative Mode)
**No `update_interval`** = Receives data every second

```yaml
# UART Configuration
uart:
  rx_pin: GPIO16  # Required
  tx_pin: GPIO17  # Optional for Initiative mode
  baud_rate: 9600

# Sensor Configuration
sensor:
  - platform: ze15_co
    co:
      name: "Carbon Monoxide"
```

#### Periodic Monitoring (Q&A Mode)
**With `update_interval`** = Requests data at specified intervals

```yaml
# UART Configuration  
uart:
  rx_pin: GPIO16  # Required
  tx_pin: GPIO17  # Required for Q&A mode
  baud_rate: 9600

# Sensor Configuration
sensor:
  - platform: ze15_co
    update_interval: 60s  # Minimum 5s, enables Q&A mode
    co:
      name: "Carbon Monoxide"
    sensor_fault:
      name: "CO Sensor Fault"
```

> ℹ️ Without a query for 30s, the ZE15-CO switches back to Initiative mode by itself.
> With `update_interval` of 30s or more, it streams data every second between requests,
> those frames are ignored, so one value is published per interval (ESPHome shows a warning at validation).

### ZE730-CO

Like ZE15-CO, the component **automatically selects the operating mode** based on your configuration.
No mode command is sent: the module powers on in Q&A mode and manages the mode switch by itself.

#### Real-time Monitoring (Initiative Mode)
**No `update_interval`** = Receives data every second, including the fault flag

```yaml
sensor:
  - platform: ze730_co
    co:
      name: "Carbon Monoxide"
    sensor_fault:
      name: "CO Sensor Fault"
```

#### Periodic Monitoring (Q&A Mode)
**With `update_interval`** = Requests data at specified intervals

```yaml
sensor:
  - platform: ze730_co
    update_interval: 5s  # Minimum 5s, enables Q&A mode
    co:
      name: "Carbon Monoxide"
```

> ℹ️ Without a query for 10s, the ZE730-CO switches back to Initiative mode by itself.
> With `update_interval` of 10s or more, it streams data every second between requests,
> those frames are ignored, so one value is published per interval (ESPHome shows a warning at validation).

> ℹ️ `sensor_fault` is not available in Q&A mode: the ZE730-CO Q&A response carries no
> fault flag, so the configuration is rejected if both are set.

## Configuration Parameters

### ZE07-CO

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `mode` | string | `PASSIVE` | Operating mode: `PASSIVE` or `QA` |
| `update_interval` | time | `60s` | Update interval for Q&A mode (≥5s) |
| `co` | sensor | - | CO concentration sensor |
| `uart_id` | id | - | UART bus ID |

### ZE15-CO

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `update_interval` | time | - | If set (≥5s): Q&A mode<br>If not set: Initiative mode |
| `co` | sensor | - | CO concentration sensor |
| `sensor_fault` | binary_sensor | - | Sensor fault detection |
| `uart_id` | id | - | UART bus ID |

### ZE730-CO

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `update_interval` | time | - | If set (≥5s): Q&A mode<br>If not set: Initiative mode |
| `co` | sensor | - | CO concentration sensor |
| `sensor_fault` | binary_sensor | - | Sensor short/open circuit fault (Initiative mode only) |
| `uart_id` | id | - | UART bus ID |

## Operating Modes Comparison

| Feature | ZE07-CO | ZE15-CO | ZE730-CO |
|---------|---------|---------|----------|
| **Mode Selection** | Explicit (`mode` parameter) | Automatic (based on `update_interval`) | Automatic (based on `update_interval`) |
| **Initiative/Passive Mode** | ✅ Real-time data | ✅ Real-time data | ✅ Real-time data |
| **Q&A Mode** | ✅ Supported | ✅ Supported | ✅ Supported |
| **Sensor Fault Detection** | ❌ Not available | ✅ Available | ✅ Initiative mode only |
| **Min Q&A Interval** | 5 seconds | 5 seconds | 5 seconds |
| **Module returns to Initiative** | ❌ No | After 30s without query | After 10s without query |
| **Warm-up Time** | 3 minutes | 30 seconds | 3 minutes |
| **First-use Warm-up** | ≥5 minutes | ≥5 minutes | ≥20 minutes |

> ℹ️ Readings are ignored during the warm-up time after boot.

> ℹ️ **ZE15-CO / ZE730-CO**: in Q&A mode, the sensor switches back to Initiative mode by itself
> if it receives no query for 30s (ZE15-CO) or 10s (ZE730-CO).
> If `update_interval` is at or above that limit, the sensor streams data every second between requests,
> those frames are ignored, so one value is still published per interval (ESPHome shows a warning at validation).

> ℹ️ **ZE07-CO / ZE15-CO (observed)**: In clean air, the lowest reported value is 0.5 ppm, it never
> goes below that (seen on both modules). This comes from the module itself, not from the
> ESPHome component. If you prefer 0 ppm in clean air, add a filter in your YAML:
> `- lambda: return x <= 0.5 ? 0.0f : x;`

> ℹ️ **ZE730-CO (observed)**: On a new module, readings of up to ~12 ppm in clean air appeared
> several minutes after power-up during the first sessions, then no longer occurred after
> about an hour of cumulative operation. Allow a new module to run for a while before trusting
> its readings.

## Examples

### Basic Configuration
```yaml
# ZE07-CO - Real-time monitoring
sensor:
  - platform: ze07_co
    co:
      name: "CO Level"

# ZE15-CO - Real-time monitoring
sensor:
  - platform: ze15_co
    co:
      name: "CO Level"

# ZE730-CO - Real-time monitoring
sensor:
  - platform: ze730_co
    co:
      name: "CO Level"
```

### Q&A Mode
```yaml
# ZE07-CO - Q&A mode
sensor:
  - platform: ze07_co
    mode: QA
    update_interval: 60s
    co:
      name: "CO Level"

# ZE15-CO - Q&A mode
sensor:
  - platform: ze15_co
    update_interval: 60s
    co:
      name: "CO Level"
    sensor_fault:
      name: "CO Sensor Status"

# ZE730-CO - Q&A mode (sensor_fault not available)
sensor:
  - platform: ze730_co
    update_interval: 5s
    co:
      name: "CO Level"
```

### Advanced Monitoring with Alerts
```yaml
sensor:
  - platform: ze15_co
    co:
      name: "Indoor CO"
      id: co_indoor
      on_value_range:
        - above: 30
          then:
            - logger.log: 
                level: WARN
                format: "CO level elevated: %.1f ppm"
                args: ['x']
        - above: 50
          then:
            - logger.log:
                level: ERROR
                format: "DANGER! CO level: %.1f ppm"
                args: ['x']

binary_sensor:
  - platform: template
    name: "CO Alarm"
    lambda: |-
      return id(co_indoor).state > 50;
    device_class: gas
```
> ⚠️ Per Winsen's manual, these modules must not be used in systems related to human safety. The examples above are for monitoring/automation only and are not a substitute for a certified CO alarm.

## Troubleshooting

### No Data Received
- Check power supply (5-12V for ZE07-CO/ZE15-CO, 5V ±0.5V for ZE730-CO)
- Verify UART connections
- Ensure 9600 baud rate
- Allow sensor warm-up time (3min for ZE07-CO, 30s for ZE15-CO, 3min for ZE730-CO)
- On first use, keep the module powered for at least 5 minutes (ZE07-CO, ZE15-CO) or 20 minutes (ZE730-CO) before trusting readings

### Mode Issues
- **ZE07-CO**: Verify `mode` parameter and TX connection for Q&A mode
- **ZE15-CO**: Check if `update_interval` is set correctly
- **ZE730-CO**: Check if `update_interval` is set correctly, `sensor_fault` only works without it

### Non-zero Readings in Clean Air
- **ZE07-CO / ZE15-CO**: the lowest reported value is 0.5 ppm, it never goes below that.
  This comes from the module itself. If you prefer 0 ppm in clean air, add a filter:
  `- lambda: return x <= 0.5 ? 0.0f : x;`
- **ZE730-CO**: on a new module, readings of up to ~12 ppm may appear several minutes after
  power-up during the first sessions. Keep the module powered for about an hour,
  avoid power cycling it repeatedly during this time.

### Debug Logging
```yaml
logger:
  level: VERBOSE
  logs:
    ze07_co: VERBOSE
    ze15_co: VERBOSE
    ze730_co: VERBOSE
```

## Documentation

- [Detailed Examples](example/)
- [ZE07-CO Datasheet (PDF)](https://www.winsen-sensor.com/d/files/manual/ze07-co.pdf)
- [ZE15-CO Datasheet (PDF)](https://www.winsen-sensor.com/d/files/manual/ze15-co.pdf)
- [ZE730-CO Datasheet (PDF)](https://www.winsen-sensor.com/d/files/manual/ze730-co.pdf)
- [Winsen Official Website](https://www.winsen-sensor.com/)

## Contributing

Contributions welcome! Especially for:
- Additional Winsen CO sensors
- Performance optimizations
- Documentation improvements

## License

MIT License - see [LICENSE](LICENSE) file for details.

## Acknowledgments

- ESPHome development team
- Winsen Electronics for sensor documentation
- Community contributors

## Support

- 📖 [ESPHome Documentation](https://esphome.io/)
- 💬 [Home Assistant Community](https://community.home-assistant.io/)
- 🐛 [Issue Tracker](https://github.com/Bjk8kds/esphome-winsen-co-sensor/issues)

---

Made with ❤️ for the ESPHome community
