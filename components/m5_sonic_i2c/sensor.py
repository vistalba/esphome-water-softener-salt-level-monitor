import esphome.codegen as cg
from esphome.components import i2c, sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_UPDATE_INTERVAL,
    DEVICE_CLASS_DISTANCE,
    ICON_ARROW_EXPAND_VERTICAL,
    STATE_CLASS_MEASUREMENT,
    UNIT_MILLIMETER,
)

DEPENDENCIES = ["i2c"]

# One measurement takes approx. 120 ms (start command -> read result).
MIN_UPDATE_INTERVAL_MS = 200

m5_sonic_i2c_ns = cg.esphome_ns.namespace("m5_sonic_i2c")
M5SonicI2C = m5_sonic_i2c_ns.class_(
    "M5SonicI2C", sensor.Sensor, cg.PollingComponent, i2c.I2CDevice
)


def _validate_update_interval(config):
    interval = config[CONF_UPDATE_INTERVAL]
    if interval.total_milliseconds is not None and (
        interval.total_milliseconds < MIN_UPDATE_INTERVAL_MS
    ):
        raise cv.Invalid(
            f"update_interval must be at least {MIN_UPDATE_INTERVAL_MS}ms "
            "(one measurement takes ~120ms)"
        )
    return config


CONFIG_SCHEMA = cv.All(
    sensor.sensor_schema(
        M5SonicI2C,
        unit_of_measurement=UNIT_MILLIMETER,
        icon=ICON_ARROW_EXPAND_VERTICAL,
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    )
    .extend(cv.polling_component_schema("10s"))
    .extend(i2c.i2c_device_schema(0x57)),
    _validate_update_interval,
)


async def to_code(config):
    var = await sensor.new_sensor(config)
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
