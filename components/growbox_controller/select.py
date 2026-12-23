import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv

from . import (
    CONF_GROWBOX_CONTROLLER_ID,
    REGISTERED_PROFILE_OPTIONS,
    GrowBoxController,
    GrowBoxSelect,
)

CONF_PROFILE = "profile"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        cv.Optional(CONF_PROFILE): select.select_schema(
            GrowBoxSelect,
            icon="mdi:tune-variant",
        ),
    }
)


async def to_code(config):
    hub_id = str(config[CONF_GROWBOX_CONTROLLER_ID])
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    if CONF_PROFILE in config:
        options = REGISTERED_PROFILE_OPTIONS.get(hub_id, ["Custom"])
        sel = await select.new_select(config[CONF_PROFILE], options=options)
        cg.add(hub.set_profile_select(sel))
