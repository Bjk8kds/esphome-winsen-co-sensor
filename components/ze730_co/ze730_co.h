#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/uart/uart.h"

namespace esphome {
namespace ze730_co {

class ZE730COSensor : public Component, public uart::UARTDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override;

  void set_co_sensor(sensor::Sensor *co_sensor) { co_sensor_ = co_sensor; }
  void set_sensor_fault_binary(binary_sensor::BinarySensor *sensor_fault) { sensor_fault_ = sensor_fault; }
  void set_update_interval(uint32_t interval) { update_interval_ = interval; }
  void set_qa_mode_enabled(bool enabled) { qa_mode_enabled_ = enabled; }

 protected:
  // Buffer for data (9 bytes)
  uint8_t buffer_[9];
  uint8_t buffer_index_{0};

  // Sensors
  sensor::Sensor *co_sensor_{nullptr};
  binary_sensor::BinarySensor *sensor_fault_{nullptr};

  // Configuration
  bool qa_mode_enabled_{false};      // true if update_interval is set
  uint32_t update_interval_{60000};  // Only used if qa_mode_enabled

  // Pre-heating (manual v1.0, Table 1: 3 min)
  bool preheating_{false};
  uint32_t preheat_start_{0};

  // Timing
  uint32_t last_request_{0};
  uint32_t last_transmission_{0};

  // Constants
  static const uint8_t START_BYTE = 0xFF;
  static const uint8_t GAS_TYPE_CO = 0x04;
  static const uint8_t CMD_RESPONSE = 0x86;
  static const uint32_t PREHEAT_TIME_MS = 180000;  // 3 minutes
  static const uint16_t FULL_RANGE_PPM = 1000;      // 0x03E8

  // Fault flag bits (manual v1.0, section 4)
  static const uint8_t FAULT_SHORT_CIRCUIT = 0x04;  // D2
  static const uint8_t FAULT_OPEN_CIRCUIT = 0x08;   // D3

  // Commands (9 bytes)
  static const uint8_t CMD_READ_DATA[9];

  // Functions
  bool validate_checksum_(const uint8_t *data);
  void parse_data_(const uint8_t *data);
  void send_command_(const uint8_t *command, uint8_t length);
};

}  // namespace ze730_co
}  // namespace esphome
