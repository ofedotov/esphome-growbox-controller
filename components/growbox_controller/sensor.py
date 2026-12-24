import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_HUMIDITY,
    DEVICE_CLASS_ILLUMINANCE,
    DEVICE_CLASS_MOISTURE,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_TEMPERATURE,
    DEVICE_CLASS_WATER,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_CELSIUS,
    UNIT_LUX,
    UNIT_MINUTE,
    UNIT_PERCENT,
    UNIT_WATT,
)

from . import CONF_GROWBOX_CONTROLLER_ID, GrowBoxController

CONF_AIR_VPD = "air_vpd"
CONF_HEAT_DUTY = "heat_duty"
CONF_HUMIDIFIER_DUTY = "humidifier_duty"
CONF_DAILY_PUMPED = "daily_pumped"
CONF_TOTAL_PUMPED = "total_pumped"
CONF_SOAK_REMAINING = "soak_remaining"
CONF_SOIL_MOISTURE = "soil_moisture"
CONF_SOIL_TEMPERATURE = "soil_temperature"
CONF_ILLUMINANCE = "illuminance"
CONF_AIR_TEMPERATURE = "air_temperature"
CONF_AIR_HUMIDITY = "air_humidity"
CONF_EXTERNAL_TEMPERATURE = "external_temperature"
CONF_SOIL_SIGNAL_AGE = "soil_signal_age"
CONF_EXTERNAL_TEMP_AGE = "external_temp_age"
CONF_TARGET_TEMPERATURE = "target_temperature"
CONF_HUMIDIFIER_NET_POWER = "humidifier_net_power"

SENSOR_DEFS = [
    (CONF_AIR_VPD, "set_air_vpd_sensor"),
    (CONF_HEAT_DUTY, "set_heat_duty_sensor"),
    (CONF_HUMIDIFIER_DUTY, "set_humidifier_duty_sensor"),
    (CONF_DAILY_PUMPED, "set_daily_pumped_sensor"),
    (CONF_TOTAL_PUMPED, "set_total_pumped_sensor"),
    (CONF_SOAK_REMAINING, "set_soak_remaining_sensor"),
    (CONF_SOIL_MOISTURE, "set_effective_soil_moisture_sensor"),
    (CONF_SOIL_TEMPERATURE, "set_effective_soil_temperature_sensor"),
    (CONF_ILLUMINANCE, "set_effective_illuminance_sensor"),
    (CONF_AIR_TEMPERATURE, "set_effective_air_temperature_sensor"),
    (CONF_AIR_HUMIDITY, "set_effective_air_humidity_sensor"),
    (CONF_EXTERNAL_TEMPERATURE, "set_effective_external_temperature_sensor"),
    (CONF_SOIL_SIGNAL_AGE, "set_soil_signal_age_sensor"),
    (CONF_EXTERNAL_TEMP_AGE, "set_external_temp_age_sensor"),
    (CONF_TARGET_TEMPERATURE, "set_target_temperature_sensor"),
    (CONF_HUMIDIFIER_NET_POWER, "set_humidifier_net_power_sensor"),
]

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        cv.Optional(CONF_AIR_VPD): sensor.sensor_schema(
            unit_of_measurement="kPa",
            icon="mdi:water-sync",
            accuracy_decimals=2,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_HEAT_DUTY): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:heating-coil",
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_HUMIDIFIER_DUTY): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:air-humidifier",
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_DAILY_PUMPED): sensor.sensor_schema(
            unit_of_measurement="mL",
            icon="mdi:cup-water",
            accuracy_decimals=0,
            state_class=STATE_CLASS_TOTAL,
        ),
        cv.Optional(CONF_TOTAL_PUMPED): sensor.sensor_schema(
            unit_of_measurement="mL",
            icon="mdi:water-circle",
            device_class=DEVICE_CLASS_WATER,
            accuracy_decimals=0,
            state_class=STATE_CLASS_TOTAL_INCREASING,
        ),
        cv.Optional(CONF_SOAK_REMAINING): sensor.sensor_schema(
            unit_of_measurement=UNIT_MINUTE,
            icon="mdi:timer-sand",
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_SOIL_MOISTURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:water-percent",
            device_class=DEVICE_CLASS_MOISTURE,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_SOIL_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            icon="mdi:thermometer",
            device_class=DEVICE_CLASS_TEMPERATURE,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_ILLUMINANCE): sensor.sensor_schema(
            unit_of_measurement=UNIT_LUX,
            icon="mdi:brightness-5",
            device_class=DEVICE_CLASS_ILLUMINANCE,
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_AIR_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            icon="mdi:thermometer",
            device_class=DEVICE_CLASS_TEMPERATURE,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_AIR_HUMIDITY): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:water-percent",
            device_class=DEVICE_CLASS_HUMIDITY,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_EXTERNAL_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            icon="mdi:home-thermometer-outline",
            device_class=DEVICE_CLASS_TEMPERATURE,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_SOIL_SIGNAL_AGE): sensor.sensor_schema(
            unit_of_measurement=UNIT_MINUTE,
            icon="mdi:bluetooth-audio",
            accuracy_decimals=1,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_EXTERNAL_TEMP_AGE): sensor.sensor_schema(
            unit_of_measurement=UNIT_MINUTE,
            icon="mdi:weather-cloudy-clock",
            accuracy_decimals=1,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_TARGET_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            icon="mdi:thermometer-check",
            device_class=DEVICE_CLASS_TEMPERATURE,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_HUMIDIFIER_NET_POWER): sensor.sensor_schema(
            unit_of_measurement=UNIT_WATT,
            icon="mdi:flash-outline",
            device_class=DEVICE_CLASS_POWER,
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    for key, setter_name in SENSOR_DEFS:
        if key in config:
            sens = await sensor.new_sensor(config[key])
            cg.add(getattr(hub, setter_name)(sens))
