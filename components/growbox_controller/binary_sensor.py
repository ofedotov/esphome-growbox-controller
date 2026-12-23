import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import DEVICE_CLASS_PROBLEM, ENTITY_CATEGORY_DIAGNOSTIC

from . import CONF_GROWBOX_CONTROLLER_ID, GrowBoxController

CONF_FAULT_LOCKOUT = "fault_lockout"
CONF_WATERING_LOCKOUT = "watering_lockout"
CONF_HUMIDIFIER_LOCKOUT = "humidifier_lockout"
CONF_HUMIDIFIER_EMPTY = "humidifier_empty"
CONF_IS_DAY = "is_day"
CONF_OVERHEAT_ACTIVE = "overheat_active"
CONF_EXTERNAL_TEMP_ACTIVE = "external_temp_active"

BINARY_SENSOR_DEFS = [
    (CONF_FAULT_LOCKOUT, "set_fault_lockout_binary_sensor"),
    (CONF_WATERING_LOCKOUT, "set_watering_lockout_binary_sensor"),
    (CONF_HUMIDIFIER_LOCKOUT, "set_humidifier_lockout_binary_sensor"),
    (CONF_HUMIDIFIER_EMPTY, "set_humidifier_empty_binary_sensor"),
    (CONF_IS_DAY, "set_is_day_binary_sensor"),
    (CONF_OVERHEAT_ACTIVE, "set_overheat_active_binary_sensor"),
    (CONF_EXTERNAL_TEMP_ACTIVE, "set_external_temp_active_binary_sensor"),
]

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        cv.Optional(CONF_FAULT_LOCKOUT): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
        ),
        cv.Optional(CONF_WATERING_LOCKOUT): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
        ),
        cv.Optional(CONF_HUMIDIFIER_LOCKOUT): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
        ),
        cv.Optional(CONF_HUMIDIFIER_EMPTY): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
        ),
        cv.Optional(CONF_IS_DAY): binary_sensor.binary_sensor_schema(
            icon="mdi:weather-sunny",
        ),
        cv.Optional(CONF_OVERHEAT_ACTIVE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
            icon="mdi:thermometer-alert",
        ),
        cv.Optional(CONF_EXTERNAL_TEMP_ACTIVE): binary_sensor.binary_sensor_schema(
            icon="mdi:weather-partly-cloudy",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    for key, setter_name in BINARY_SENSOR_DEFS:
        if key in config:
            ent = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(hub, setter_name)(ent))
