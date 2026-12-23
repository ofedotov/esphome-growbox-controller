import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv

from . import CONF_GROWBOX_CONTROLLER_ID, GrowBoxController, GrowBoxSwitch, SwitchKey

SWITCH_SPECS = [
    ("auto_photoperiod", SwitchKey.AUTO_PHOTOPERIOD, "mdi:clock-check-outline"),
    ("auto_heating", SwitchKey.AUTO_HEATING, "mdi:radiator"),
    ("auto_humidifier", SwitchKey.AUTO_HUMIDIFIER, "mdi:water-sync"),
    ("auto_circulation", SwitchKey.AUTO_CIRCULATION, "mdi:weather-windy"),
    ("auto_exhaust", SwitchKey.AUTO_EXHAUST, "mdi:fan-chevron-up"),
    ("auto_watering", SwitchKey.AUTO_WATERING, "mdi:water-check-outline"),
    ("daytime_only_watering", SwitchKey.DAYTIME_ONLY_WATERING, "mdi:weather-sunny-alert"),
]

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        **{
            cv.Optional(key): switch.switch_schema(GrowBoxSwitch, icon=icon)
            for key, _, icon in SWITCH_SPECS
        },
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    for key, enum_key, _ in SWITCH_SPECS:
        if key in config:
            sw = await switch.new_switch(config[key])
            cg.add(sw.set_key(enum_key))
            cg.add(hub.register_switch(sw))
