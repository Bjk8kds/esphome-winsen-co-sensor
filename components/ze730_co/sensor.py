import logging

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor, uart, binary_sensor
from esphome.const import (
    CONF_ID,
    CONF_UPDATE_INTERVAL,
    DEVICE_CLASS_CARBON_MONOXIDE,
    STATE_CLASS_MEASUREMENT,
    UNIT_PARTS_PER_MILLION,
    ENTITY_CATEGORY_DIAGNOSTIC,
)

_LOGGER = logging.getLogger(__name__)

# ZE730-CO manual v1.0, Table 3: 9600 baud, 8 data bits, 1 stop bit, no parity
FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "ze730_co",
    baud_rate=9600,
    require_rx=True,
    data_bits=8,
    parity="NONE",
    stop_bits=1,
)

CONF_CO = "co"
CONF_SENSOR_FAULT = "sensor_fault"

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["binary_sensor"]

ze730_co_ns = cg.esphome_ns.namespace("ze730_co")
ZE730COSensor = ze730_co_ns.class_("ZE730COSensor", cg.Component, uart.UARTDevice)


def validate_config(config):
    """Validate Q&A mode settings"""
    if CONF_UPDATE_INTERVAL in config:
        interval_ms = config[CONF_UPDATE_INTERVAL].total_milliseconds
        if interval_ms < 5000:  # 5 seconds minimum
            interval_seconds = interval_ms / 1000
            raise cv.Invalid(
                f"update_interval must be at least 5s for Q&A mode. "
                f"You set {interval_seconds}s. "
                "For real-time monitoring, remove update_interval to use Initiative mode."
            )
        # Manual v1.0: the Q&A answer frame (0x86) carries no fault flag,
        # so sensor_fault can only be updated in Initiative (active upload) mode.
        if CONF_SENSOR_FAULT in config:
            raise cv.Invalid(
                "sensor_fault is only available in Initiative mode: the ZE730-CO "
                "Q&A response carries no fault flag. Remove update_interval or sensor_fault."
            )
        # Manual v1.0: without a command for 10s, the module switches back to
        # active upload mode.
        if interval_ms >= 10000:
            _LOGGER.warning(
                "ze730_co: update_interval is %ss. Without a command for 10s the "
                "ZE730-CO switches back to active upload mode, so it will stream "
                "data every second between requests (those frames are ignored).",
                interval_ms / 1000,
            )
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(ZE730COSensor),
            cv.Optional(CONF_UPDATE_INTERVAL): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_CO): sensor.sensor_schema(
                unit_of_measurement=UNIT_PARTS_PER_MILLION,
                icon="mdi:molecule-co",
                accuracy_decimals=0,  # Manual v1.0: resolution 1 ppm
                device_class=DEVICE_CLASS_CARBON_MONOXIDE,
                state_class=STATE_CLASS_MEASUREMENT,
            ),
            cv.Optional(CONF_SENSOR_FAULT): binary_sensor.binary_sensor_schema(
                icon="mdi:alert-circle",
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                device_class="problem",
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA),
    validate_config,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    # If update_interval is set, use Q&A mode
    # If not set, use Initiative (active upload) mode
    if CONF_UPDATE_INTERVAL in config:
        cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL].total_milliseconds))
        cg.add(var.set_qa_mode_enabled(True))
    else:
        cg.add(var.set_qa_mode_enabled(False))

    if CONF_CO in config:
        sens = await sensor.new_sensor(config[CONF_CO])
        cg.add(var.set_co_sensor(sens))

    if CONF_SENSOR_FAULT in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_SENSOR_FAULT])
        cg.add(var.set_sensor_fault_binary(sens))
