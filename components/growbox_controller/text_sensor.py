import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv

from . import CONF_GROWBOX_CONTROLLER_ID, GrowBoxController

CONF_WATERING_STATUS = "watering_status"
CONF_HUMIDIFIER_TANKS = "humidifier_tanks"

TEXT_SENSOR_DEFS = [
    (CONF_WATERING_STATUS, "set_watering_status_text_sensor"),
    (CONF_HUMIDIFIER_TANKS, "set_humidifier_tanks_text_sensor"),
]

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        cv.Optional(CONF_WATERING_STATUS): text_sensor.text_sensor_schema(
            icon="mdi:state-machine",
        ),
        cv.Optional(CONF_HUMIDIFIER_TANKS): text_sensor.text_sensor_schema(
            icon="mdi:cup-water",
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    for key, setter_name in TEXT_SENSOR_DEFS:
        if key in config:
            ent = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(hub, setter_name)(ent))
