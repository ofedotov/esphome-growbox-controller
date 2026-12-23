import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_CONFIG

from . import ButtonKey, CONF_GROWBOX_CONTROLLER_ID, GrowBoxButton, GrowBoxController

BUTTON_SPECS = [
    ("manual_pulse", ButtonKey.MANUAL_PULSE, "mdi:water-plus", None),
    ("emergency_stop", ButtonKey.EMERGENCY_STOP, "mdi:octagon-outline", None),
    ("clear_lockout", ButtonKey.CLEAR_LOCKOUT, "mdi:lock-open-check", None),
    ("prime_tubing", ButtonKey.PRIME_TUBING, "mdi:pipe-valve", ENTITY_CATEGORY_CONFIG),
    ("reset_daily_volume", ButtonKey.RESET_DAILY_VOLUME, "mdi:counter", ENTITY_CATEGORY_CONFIG),
]


def _make_schema(icon, cat):
    kwargs = {"icon": icon}
    if cat is not None:
        kwargs["entity_category"] = cat
    return button.button_schema(GrowBoxButton, **kwargs)


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        **{cv.Optional(key): _make_schema(icon, cat) for key, _, icon, cat in BUTTON_SPECS},
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    for key, enum_key, _, _ in BUTTON_SPECS:
        if key in config:
            btn = await button.new_button(config[key])
            cg.add(btn.set_key(enum_key))
            cg.add(hub.register_button(btn))
