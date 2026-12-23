import esphome.codegen as cg
from esphome.components import number
import esphome.config_validation as cv
from esphome.const import (
    ENTITY_CATEGORY_CONFIG,
    UNIT_CELSIUS,
    UNIT_HOUR,
    UNIT_MINUTE,
    UNIT_PERCENT,
    UNIT_SECOND,
)

from . import CONF_GROWBOX_CONTROLLER_ID, GrowBoxController, GrowBoxNumber, SetpointKey

NUMBER_SPECS = [
    ("day_start_hour", SetpointKey.DAY_START_HOUR, 0.0, 23.0, 1.0, UNIT_HOUR, "mdi:weather-sunset-up", None),
    ("photoperiod_hours", SetpointKey.PHOTOPERIOD_HOURS, 0.0, 24.0, 0.5, UNIT_HOUR, "mdi:clock-time-eight-outline", None),
    ("day_target_temp", SetpointKey.DAY_TARGET_TEMP, 5.0, 45.0, 0.5, UNIT_CELSIUS, "mdi:thermometer-high", None),
    ("night_target_temp", SetpointKey.NIGHT_TARGET_TEMP, 5.0, 45.0, 0.5, UNIT_CELSIUS, "mdi:thermometer-low", None),
    ("target_vpd", SetpointKey.TARGET_VPD, 0.10, 3.00, 0.05, "kPa", "mdi:water-thermometer-outline", None),
    ("circulation_day_speed", SetpointKey.CIRCULATION_DAY_SPEED, 0.0, 100.0, 5.0, UNIT_PERCENT, "mdi:weather-windy", None),
    ("circulation_night_speed", SetpointKey.CIRCULATION_NIGHT_SPEED, 0.0, 100.0, 5.0, UNIT_PERCENT, "mdi:weather-night", None),
    ("exhaust_base_speed", SetpointKey.EXHAUST_BASE_SPEED, 0.0, 100.0, 5.0, UNIT_PERCENT, "mdi:fan-chevron-up", None),
    ("start_moisture", SetpointKey.START_MOISTURE, 5.0, 95.0, 1.0, UNIT_PERCENT, "mdi:water-minus", None),
    ("target_moisture", SetpointKey.TARGET_MOISTURE, 5.0, 95.0, 1.0, UNIT_PERCENT, "mdi:water-check", None),
    ("pulse_duration", SetpointKey.PULSE_DURATION, 1.0, 60.0, 1.0, UNIT_SECOND, "mdi:timer-sand", None),
    ("soak_cooldown", SetpointKey.SOAK_COOLDOWN, 10.0, 240.0, 5.0, UNIT_MINUTE, "mdi:timer-outline", None),
    ("max_daily_cap", SetpointKey.MAX_DAILY_CAP, 100.0, 5000.0, 50.0, "mL", "mdi:cup-water", None),
    ("pump_flow_rate", SetpointKey.PUMP_FLOW_RATE, 1.0, 60.0, 0.5, "mL/s", "mdi:gauge", ENTITY_CATEGORY_CONFIG),
]


def _make_schema(unit, icon, cat):
    kwargs = {"unit_of_measurement": unit, "icon": icon}
    if cat is not None:
        kwargs["entity_category"] = cat
    return number.number_schema(GrowBoxNumber, **kwargs)


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_GROWBOX_CONTROLLER_ID): cv.use_id(GrowBoxController),
        **{
            cv.Optional(key): _make_schema(unit, icon, cat)
            for key, _, _, _, _, unit, icon, cat in NUMBER_SPECS
        },
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_GROWBOX_CONTROLLER_ID])
    for key, enum_key, min_v, max_v, step_v, _, _, _ in NUMBER_SPECS:
        if key in config:
            num = await number.new_number(
                config[key],
                min_value=min_v,
                max_value=max_v,
                step=step_v,
            )
            cg.add(num.set_key(enum_key))
            cg.add(hub.register_number(num))
