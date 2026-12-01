#include "ze730_co.h"
#include "esphome/core/log.h"

namespace esphome {
namespace ze730_co {

static const char *const TAG = "ze730_co";

// Q&A mode read command (manual v1.0, "0x86 Read Sensor Concentration Command Frame")
const uint8_t ZE730COSensor::CMD_READ_DATA[9] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};

void ZE730COSensor::setup() {
  ESP_LOGCONFIG(TAG, "Setting up ZE730-CO...");
  this->buffer_index_ = 0;

  // Clear UART buffer
  while (this->available()) {
    uint8_t dummy;
    this->read_byte(&dummy);
  }

  // No mode command is needed: the module powers on in Q&A mode and switches to
  // active upload mode by itself after 10s without a command (manual v1.0).
  if (this->qa_mode_enabled_) {
    ESP_LOGCONFIG(TAG, "ZE730-CO in Q&A mode (update_interval: %" PRIu32 "s)", this->update_interval_ / 1000);
  } else {
    ESP_LOGCONFIG(TAG, "ZE730-CO in Initiative mode (real-time data)");
  }

  this->preheating_ = true;
  this->preheat_start_ = millis();
  ESP_LOGCONFIG(TAG, "Waiting 3 minutes for sensor pre-heating...");
}

void ZE730COSensor::loop() {
  // Discard data during pre-heating
  if (this->preheating_) {
    if (millis() - this->preheat_start_ < PREHEAT_TIME_MS) {
      while (this->available()) {
        uint8_t dummy;
        this->read_byte(&dummy);
      }
      return;
    }
    this->preheating_ = false;
    this->buffer_index_ = 0;
    ESP_LOGI(TAG, "Sensor pre-heating complete");
  }

  // Send Q&A command periodically if Q&A mode is enabled
  if (this->qa_mode_enabled_) {
    if (this->last_request_ == 0 || millis() - this->last_request_ >= this->update_interval_) {
      ESP_LOGD(TAG, "Sending Q&A read command");

      // Clear buffer before sending command
      while (this->available()) {
        uint8_t dummy;
        this->read_byte(&dummy);
      }
      this->buffer_index_ = 0;

      this->send_command_(CMD_READ_DATA, 9);
      this->last_request_ = millis();
    }
  }

  // Always read incoming data
  while (this->available()) {
    uint8_t byte;
    this->read_byte(&byte);

    // Sync to start byte
    if (this->buffer_index_ == 0 && byte != START_BYTE) {
      continue;
    }

    this->buffer_[this->buffer_index_++] = byte;

    // Need at least 2 bytes to identify packet type
    if (this->buffer_index_ == 2) {
      bool expected = this->qa_mode_enabled_ ? (this->buffer_[1] == CMD_RESPONSE)
                                             : (this->buffer_[1] == GAS_TYPE_CO);
      if (!expected) {
        if (this->qa_mode_enabled_ && this->buffer_[1] == GAS_TYPE_CO) {
          // Active upload data between requests (module falls back after 10s)
          ESP_LOGV(TAG, "Ignoring Initiative data in Q&A mode");
        } else if (!this->qa_mode_enabled_ && this->buffer_[1] == CMD_RESPONSE) {
          ESP_LOGW(TAG, "Unexpected Q&A response in Initiative mode");
        }
        this->buffer_index_ = 0;
        continue;
      }
    }

    // Process packet once complete
    if (this->buffer_index_ >= 9) {
      if (this->validate_checksum_(this->buffer_)) {
        this->parse_data_(this->buffer_);
      } else {
        ESP_LOGW(TAG, "Checksum mismatch");
      }
      this->buffer_index_ = 0;
    }
  }
}

void ZE730COSensor::parse_data_(const uint8_t *data) {
  ESP_LOGV(TAG, "Frame: %02X %02X %02X %02X %02X %02X %02X %02X %02X", data[0], data[1], data[2], data[3], data[4],
           data[5], data[6], data[7], data[8]);

  float co_concentration;
  bool has_fault_flag = false;
  bool sensor_fault = false;

  if (data[1] == CMD_RESPONSE) {
    // Q&A answer: Byte2-3 = concentration (integer ppm), Byte4-7 reserved, no fault flag
    uint16_t raw_value = (uint16_t(data[2]) << 8) | data[3];
    co_concentration = raw_value;
  } else {
    // Active upload: Byte2 = unit (0x03 ppm), Byte3 = decimals,
    // Byte4-5 = concentration, Byte6 = reserved, Byte7 = fault flag
    uint8_t decimals = data[3];
    uint16_t raw_value = (uint16_t(data[4]) << 8) | data[5];
    switch (decimals) {
      case 0:
        co_concentration = raw_value;
        break;
      case 1:
        co_concentration = raw_value * 0.1f;
        break;
      case 2:
        co_concentration = raw_value * 0.01f;
        break;
      default:
        ESP_LOGW(TAG, "Unsupported decimal places: %u", (unsigned) decimals);
        return;
    }

    uint8_t fault_flags = data[7];
    has_fault_flag = true;
    sensor_fault = (fault_flags & (FAULT_SHORT_CIRCUIT | FAULT_OPEN_CIRCUIT)) != 0;
    if (fault_flags & FAULT_SHORT_CIRCUIT) {
      ESP_LOGW(TAG, "Sensor short circuit fault");
    }
    if (fault_flags & FAULT_OPEN_CIRCUIT) {
      ESP_LOGW(TAG, "Sensor open circuit fault");
    }
  }

  if (co_concentration > FULL_RANGE_PPM) {
    ESP_LOGW(TAG, "CO value out of range: %.0f ppm", co_concentration);
    return;
  }

  if (has_fault_flag) {
    ESP_LOGD(TAG, "CO: %.0f ppm, Fault: %s", co_concentration, sensor_fault ? "YES" : "NO");
  } else {
    ESP_LOGD(TAG, "CO: %.0f ppm", co_concentration);
  }

  // Update sensors
  if (this->co_sensor_ != nullptr) {
    this->co_sensor_->publish_state(co_concentration);
  }

  if (has_fault_flag && this->sensor_fault_ != nullptr) {
    this->sensor_fault_->publish_state(sensor_fault);
  }

  this->last_transmission_ = millis();
}

bool ZE730COSensor::validate_checksum_(const uint8_t *data) {
  // Checksum = (~(byte1 + byte2 + ... + byte7)) + 1
  uint8_t sum = 0;
  for (int i = 1; i < 8; i++) {
    sum += data[i];
  }
  uint8_t calculated = (~sum) + 1;
  bool valid = (calculated == data[8]);

  if (!valid) {
    ESP_LOGV(TAG, "Checksum calc: %02X, received: %02X", calculated, data[8]);
  }

  return valid;
}

void ZE730COSensor::send_command_(const uint8_t *command, uint8_t length) {
  this->write_array(command, length);
  this->flush();
  ESP_LOGV(TAG, "Command sent: %02X %02X %02X ... %02X", command[0], command[1], command[2], command[8]);
}

void ZE730COSensor::dump_config() {
  ESP_LOGCONFIG(TAG, "ZE730-CO Carbon Monoxide Sensor:");
  if (this->qa_mode_enabled_) {
    ESP_LOGCONFIG(TAG, "  Mode: Q&A (update_interval: %" PRIu32 "s)", this->update_interval_ / 1000);
  } else {
    ESP_LOGCONFIG(TAG, "  Mode: Initiative (real-time)");
  }
  LOG_SENSOR("  ", "CO", this->co_sensor_);
  LOG_BINARY_SENSOR("  ", "Sensor Fault", this->sensor_fault_);
}

float ZE730COSensor::get_setup_priority() const { return setup_priority::DATA; }

}  // namespace ze730_co
}  // namespace esphome
