import esphome.codegen as cg
from esphome.components import fan, output, sensor, switch, time
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_NAME

CODEOWNERS = ["@ofedotov"]
MULTI_CONF = True
AUTO_LOAD = ["sensor", "binary_sensor", "text_sensor", "number", "switch", "select", "button"]

DOMAIN = "growbox_controller"
CONF_GROWBOX_CONTROLLER_ID = "growbox_controller_id"

CONF_CONTROL_INTERVAL = "control_interval"

# Optional input sensor pools (each accepts either a single sensor ID or a list of any length) & time
CONF_SOIL_MOISTURE_ID = "soil_moisture_id"
CONF_SOIL_MOISTURE_IDS = "soil_moisture_ids"
CONF_SOIL_TEMPERATURE_ID = "soil_temperature_id"
CONF_SOIL_TEMPERATURE_IDS = "soil_temperature_ids"
CONF_ILLUMINANCE_ID = "illuminance_id"
CONF_ILLUMINANCE_IDS = "illuminance_ids"
CONF_AIR_TEMPERATURE_ID = "air_temperature_id"
CONF_AIR_TEMPERATURE_IDS = "air_temperature_ids"
CONF_AIR_HUMIDITY_ID = "air_humidity_id"
CONF_AIR_HUMIDITY_IDS = "air_humidity_ids"
CONF_EXTERNAL_TEMPERATURE_ID = "external_temperature_id"
CONF_EXTERNAL_TEMPERATURE_IDS = "external_temperature_ids"
CONF_HUMIDIFIER_POWER_ID = "humidifier_power_id"
CONF_HUMIDIFIER_POWER_IDS = "humidifier_power_ids"
CONF_TIME_ID = "time_id"

SENSOR_POOL_KEY_PAIRS = (
    (CONF_SOIL_MOISTURE_ID, CONF_SOIL_MOISTURE_IDS),
    (CONF_SOIL_TEMPERATURE_ID, CONF_SOIL_TEMPERATURE_IDS),
    (CONF_ILLUMINANCE_ID, CONF_ILLUMINANCE_IDS),
    (CONF_AIR_TEMPERATURE_ID, CONF_AIR_TEMPERATURE_IDS),
    (CONF_AIR_HUMIDITY_ID, CONF_AIR_HUMIDITY_IDS),
    (CONF_EXTERNAL_TEMPERATURE_ID, CONF_EXTERNAL_TEMPERATURE_IDS),
    (CONF_HUMIDIFIER_POWER_ID, CONF_HUMIDIFIER_POWER_IDS),
)

# Optional actuators
CONF_PUMP_SWITCH_ID = "pump_switch_id"
CONF_LAMP_SWITCH_ID = "lamp_switch_id"
CONF_HUMIDIFIER_SWITCH_ID = "humidifier_switch_id"
CONF_HEAT_OUTPUT_ID = "heat_output_id"
CONF_CIRCULATION_FAN_ID = "circulation_fan_id"
CONF_EXHAUST_FAN_ID = "exhaust_fan_id"
CONF_STATUS_LED_ID = "status_led_id"

# Optional tuning blocks
CONF_HEATING = "heating"
CONF_COEF_INT = "coef_int"
CONF_COEF_EXT = "coef_ext"
CONF_KI_PER_MIN = "ki_per_min"
CONF_INTEGRAL_MAX = "integral_max"
CONF_OVERHEAT_TRIP = "overheat_trip"
CONF_OVERHEAT_RESUME = "overheat_resume"
CONF_SOIL_TEMP_STALE_TIMEOUT = "soil_temp_stale_timeout"
CONF_EXTERNAL_TEMP_STALE_TIMEOUT = "external_temp_stale_timeout"
CONF_AIR_TEMP_STALE_TIMEOUT = "air_temp_stale_timeout"

CONF_HUMIDIFIER = "humidifier"
CONF_MODE = "mode"
CONF_VPD_ON_OFFSET = "vpd_on_offset"
CONF_VPD_OFF_OFFSET = "vpd_off_offset"
CONF_MIN_HOLDOFF = "min_holdoff"
CONF_MIN_ON_TIME = "min_on_time"
CONF_KP = "kp"
CONF_KD_SEC = "kd_sec"
CONF_DERIVATIVE_TAU = "derivative_tau"
CONF_TPI_PERIOD = "tpi_period"
CONF_MIN_PULSE = "min_pulse"
CONF_MIN_OFF_TIME = "min_off_time"
CONF_SETTLE_TIME = "settle_time"
CONF_POWER_OK_MIN = "power_ok_min"
CONF_POWER_EMPTY_MAX = "power_empty_max"
CONF_EMPTY_CHECKS_FOR_LOCKOUT = "empty_checks_for_lockout"
CONF_POWER_BASELINE_SUBTRACTION = "power_baseline_subtraction"
CONF_CO_LOAD_SETTLE = "co_load_settle"

CONF_WATERING = "watering"
CONF_BOOT_STABILIZE = "boot_stabilize"
CONF_BLE_STALE_TIMEOUT = "ble_stale_timeout"
CONF_BLE_FAULT_TIMEOUT = "ble_fault_timeout"
CONF_MIN_VALID_MOISTURE = "min_valid_moisture"
CONF_MIN_RISE_PCT = "min_rise_pct"
CONF_MAX_UNRESPONSIVE_PULSES = "max_unresponsive_pulses"
CONF_EMERGENCY_MOISTURE = "emergency_moisture"
CONF_DEFAULT_PULSE_DURATION = "default_pulse_duration"
CONF_DEFAULT_SOAK_COOLDOWN = "default_soak_cooldown"
CONF_DEFAULT_MAX_DAILY_CAP = "default_max_daily_cap"
CONF_DEFAULT_PUMP_FLOW_RATE = "default_pump_flow_rate"

CONF_FANS = "fans"
CONF_THERMAL_TRIGGER_OFFSET = "thermal_trigger_offset"
CONF_THERMAL_RAMP_SPAN = "thermal_ramp_span"
CONF_DEHUM_TRIGGER_OFFSET = "dehum_trigger_offset"
CONF_DEHUM_RAMP_SPAN = "dehum_ramp_span"
CONF_MIN_RAMP_PCT = "min_ramp_pct"
CONF_HUMIDIFIER_ASSIST_PCT = "humidifier_assist_pct"
CONF_HUMIDIFIER_OVERRUN = "humidifier_overrun"

# Optional custom profiles
CONF_PROFILES = "profiles"
CONF_DEFAULT_PROFILE = "default_profile"
CONF_PHOTOPERIOD_H = "photoperiod_h"
CONF_TEMP_DAY_C = "temp_day_c"
CONF_TEMP_NIGHT_C = "temp_night_c"
CONF_TARGET_VPD_KPA = "target_vpd_kpa"
CONF_CIRC_DAY_PCT = "circ_day_pct"
CONF_CIRC_NIGHT_PCT = "circ_night_pct"
CONF_EXHAUST_BASE_PCT = "exhaust_base_pct"
CONF_MOISTURE_START_PCT = "moisture_start_pct"
CONF_MOISTURE_TARGET_PCT = "moisture_target_pct"

# Registry used by select.py during codegen to expose exact options for each hub ID.
REGISTERED_PROFILE_OPTIONS: dict[str, list[str]] = {}

growbox_ns = cg.esphome_ns.namespace("growbox_controller")
growbox_core_ns = cg.global_ns.namespace("growbox")

GrowBoxController = growbox_ns.class_("GrowBoxController", cg.Component)
GrowBoxNumber = growbox_ns.class_("GrowBoxNumber")
GrowBoxSwitch = growbox_ns.class_("GrowBoxSwitch")
GrowBoxSelect = growbox_ns.class_("GrowBoxSelect")
GrowBoxButton = growbox_ns.class_("GrowBoxButton")

SetpointKey = growbox_core_ns.enum("SetpointKey", is_class=True)
SwitchKey = growbox_core_ns.enum("SwitchKey", is_class=True)
ButtonKey = growbox_core_ns.enum("ButtonKey", is_class=True)

HEATING_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_COEF_INT, default=0.30): cv.float_range(min=0.0, max=2.0),
        cv.Optional(CONF_COEF_EXT, default=0.02): cv.float_range(min=0.0, max=0.5),
        cv.Optional(CONF_KI_PER_MIN, default=0.015): cv.float_range(min=0.0, max=0.5),
        cv.Optional(CONF_INTEGRAL_MAX, default=0.35): cv.float_range(min=0.0, max=1.0),
        cv.Optional(CONF_OVERHEAT_TRIP, default=35.0): cv.temperature,
        cv.Optional(CONF_OVERHEAT_RESUME, default=34.0): cv.temperature,
        cv.Optional(CONF_SOIL_TEMP_STALE_TIMEOUT, default="25min"): cv.positive_time_period_seconds,
        cv.Optional(CONF_EXTERNAL_TEMP_STALE_TIMEOUT, default="45min"): cv.positive_time_period_seconds,
        cv.Optional(CONF_AIR_TEMP_STALE_TIMEOUT, default="5min"): cv.positive_time_period_seconds,
    }
)

HUMIDIFIER_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_MODE, default="hysteresis"): cv.one_of("hysteresis", "pid", lower=True),
        cv.Optional(CONF_VPD_ON_OFFSET, default=0.08): cv.float_range(min=0.01, max=1.0),
        cv.Optional(CONF_VPD_OFF_OFFSET, default=0.07): cv.float_range(min=-0.50, max=1.0),
        cv.Optional(CONF_MIN_HOLDOFF, default="90s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_MIN_ON_TIME, default="0s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_KP, default=0.85): cv.float_range(min=0.0, max=20.0),
        cv.Optional(CONF_KI_PER_MIN, default=0.25): cv.float_range(min=0.0, max=5.0),
        cv.Optional(CONF_KD_SEC, default=10.0): cv.float_range(min=0.0, max=300.0),
        cv.Optional(CONF_INTEGRAL_MAX, default=0.85): cv.float_range(min=0.0, max=1.0),
        cv.Optional(CONF_DERIVATIVE_TAU, default="45s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_TPI_PERIOD, default="45s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_MIN_PULSE, default="10s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_MIN_OFF_TIME, default="10s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_SETTLE_TIME, default="25s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_POWER_OK_MIN, default=15.0): cv.float_range(min=0.0, max=500.0),
        cv.Optional(CONF_POWER_EMPTY_MAX, default=4.5): cv.float_range(min=0.0, max=500.0),
        cv.Optional(CONF_EMPTY_CHECKS_FOR_LOCKOUT, default=2): cv.int_range(min=1, max=10),
        cv.Optional(CONF_POWER_BASELINE_SUBTRACTION, default=False): cv.boolean,
        cv.Optional(CONF_CO_LOAD_SETTLE, default="4s"): cv.positive_time_period_seconds,
    }
)

WATERING_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_BOOT_STABILIZE, default="90s"): cv.positive_time_period_seconds,
        cv.Optional(CONF_BLE_STALE_TIMEOUT, default="30min"): cv.positive_time_period_seconds,
        cv.Optional(CONF_BLE_FAULT_TIMEOUT, default="45min"): cv.positive_time_period_seconds,
        cv.Optional(CONF_MIN_VALID_MOISTURE, default=5.0): cv.float_range(min=0.0, max=30.0),
        cv.Optional(CONF_MIN_RISE_PCT, default=2.0): cv.float_range(min=0.5, max=20.0),
        cv.Optional(CONF_MAX_UNRESPONSIVE_PULSES, default=3): cv.int_range(min=1, max=10),
        cv.Optional(CONF_EMERGENCY_MOISTURE, default=18.0): cv.float_range(min=0.0, max=50.0),
        cv.Optional(CONF_DEFAULT_PULSE_DURATION, default=4.0): cv.float_range(min=1.0, max=60.0),
        cv.Optional(CONF_DEFAULT_SOAK_COOLDOWN, default=45.0): cv.float_range(min=10.0, max=240.0),
        cv.Optional(CONF_DEFAULT_MAX_DAILY_CAP, default=600.0): cv.float_range(min=100.0, max=5000.0),
        cv.Optional(CONF_DEFAULT_PUMP_FLOW_RATE, default=25.0): cv.float_range(min=1.0, max=60.0),
    }
)

FANS_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_THERMAL_TRIGGER_OFFSET, default=1.5): cv.float_range(min=0.1, max=15.0),
        cv.Optional(CONF_THERMAL_RAMP_SPAN, default=3.0): cv.float_range(min=0.5, max=20.0),
        cv.Optional(CONF_DEHUM_TRIGGER_OFFSET, default=0.25): cv.float_range(min=0.05, max=2.0),
        cv.Optional(CONF_DEHUM_RAMP_SPAN, default=0.35): cv.float_range(min=0.05, max=2.0),
        cv.Optional(CONF_MIN_RAMP_PCT, default=25): cv.int_range(min=0, max=100),
        cv.Optional(CONF_HUMIDIFIER_ASSIST_PCT, default=0): cv.int_range(min=0, max=100),
        cv.Optional(CONF_HUMIDIFIER_OVERRUN, default="15s"): cv.positive_time_period_seconds,
    }
)

PROFILE_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_NAME): cv.string_strict,
        cv.Optional(CONF_PHOTOPERIOD_H, default=12.0): cv.float_range(min=0.0, max=24.0),
        cv.Optional(CONF_TEMP_DAY_C, default=22.0): cv.float_range(min=5.0, max=45.0),
        cv.Optional(CONF_TEMP_NIGHT_C, default=18.0): cv.float_range(min=5.0, max=45.0),
        cv.Optional(CONF_TARGET_VPD_KPA, default=1.00): cv.float_range(min=0.10, max=3.00),
        cv.Optional(CONF_CIRC_DAY_PCT, default=50.0): cv.float_range(min=0.0, max=100.0),
        cv.Optional(CONF_CIRC_NIGHT_PCT, default=30.0): cv.float_range(min=0.0, max=100.0),
        cv.Optional(CONF_EXHAUST_BASE_PCT, default=0.0): cv.float_range(min=0.0, max=100.0),
        cv.Optional(CONF_MOISTURE_START_PCT, default=30.0): cv.float_range(min=5.0, max=95.0),
        cv.Optional(CONF_MOISTURE_TARGET_PCT, default=45.0): cv.float_range(min=5.0, max=95.0),
    }
)


def _validate_config(config):
    for single_key, plural_key in SENSOR_POOL_KEY_PAIRS:
        if single_key in config and plural_key in config:
            raise cv.Invalid(
                f"Specify either {single_key} or {plural_key} (both accept a single ID or a list of IDs), not both"
            )

    if heating := config.get(CONF_HEATING):
        if heating[CONF_OVERHEAT_RESUME] >= heating[CONF_OVERHEAT_TRIP]:
            raise cv.Invalid(
                f"{CONF_OVERHEAT_RESUME} ({heating[CONF_OVERHEAT_RESUME]}) must be less than "
                f"{CONF_OVERHEAT_TRIP} ({heating[CONF_OVERHEAT_TRIP]})"
            )

    if humid := config.get(CONF_HUMIDIFIER):
        if humid[CONF_MODE] == "hysteresis":
            if humid[CONF_VPD_ON_OFFSET] + humid[CONF_VPD_OFF_OFFSET] <= 0.01:
                raise cv.Invalid(
                    f"{CONF_VPD_ON_OFFSET} + {CONF_VPD_OFF_OFFSET} must be > 0.01 kPa for positive hysteresis"
                )
        else:
            if humid[CONF_TPI_PERIOD].total_seconds < 15:
                raise cv.Invalid(f"{CONF_TPI_PERIOD} must be >= 15s in pid mode")
            if (
                humid[CONF_MIN_PULSE].total_seconds + humid[CONF_MIN_OFF_TIME].total_seconds
                > humid[CONF_TPI_PERIOD].total_seconds
            ):
                raise cv.Invalid(f"{CONF_MIN_PULSE} + {CONF_MIN_OFF_TIME} must not exceed {CONF_TPI_PERIOD}")

    seen_names: set[str] = set()
    for p in config.get(CONF_PROFILES, []):
        name = p[CONF_NAME]
        if name == "Custom":
            raise cv.Invalid('Profile name "Custom" is reserved')
        if name in seen_names:
            raise cv.Invalid(f'Duplicate profile name "{name}"')
        seen_names.add(name)

    if default_prof := config.get(CONF_DEFAULT_PROFILE):
        if default_prof != "Custom" and default_prof not in seen_names:
            raise cv.Invalid(f'{CONF_DEFAULT_PROFILE} "{default_prof}" is not defined in {CONF_PROFILES}')

    return config


SENSOR_POOL_SCHEMA = cv.All(
    cv.ensure_list(cv.use_id(sensor.Sensor)),
    cv.Length(min=1),
)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(GrowBoxController),
            cv.Optional(CONF_CONTROL_INTERVAL, default="15s"): cv.positive_time_period_seconds,
            cv.Optional(CONF_SOIL_MOISTURE_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_SOIL_MOISTURE_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_SOIL_TEMPERATURE_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_SOIL_TEMPERATURE_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_ILLUMINANCE_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_ILLUMINANCE_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_AIR_TEMPERATURE_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_AIR_TEMPERATURE_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_AIR_HUMIDITY_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_AIR_HUMIDITY_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_EXTERNAL_TEMPERATURE_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_EXTERNAL_TEMPERATURE_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_HUMIDIFIER_POWER_ID): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_HUMIDIFIER_POWER_IDS): SENSOR_POOL_SCHEMA,
            cv.Optional(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
            cv.Optional(CONF_PUMP_SWITCH_ID): cv.use_id(switch.Switch),
            cv.Optional(CONF_LAMP_SWITCH_ID): cv.use_id(switch.Switch),
            cv.Optional(CONF_HUMIDIFIER_SWITCH_ID): cv.use_id(switch.Switch),
            cv.Optional(CONF_HEAT_OUTPUT_ID): cv.use_id(output.FloatOutput),
            cv.Optional(CONF_CIRCULATION_FAN_ID): cv.use_id(fan.Fan),
            cv.Optional(CONF_EXHAUST_FAN_ID): cv.use_id(fan.Fan),
            cv.Optional(CONF_STATUS_LED_ID): cv.use_id(output.BinaryOutput),
            cv.Optional(CONF_HEATING): HEATING_SCHEMA,
            cv.Optional(CONF_HUMIDIFIER): HUMIDIFIER_SCHEMA,
            cv.Optional(CONF_WATERING): WATERING_SCHEMA,
            cv.Optional(CONF_FANS): FANS_SCHEMA,
            cv.Optional(CONF_PROFILES): cv.ensure_list(PROFILE_SCHEMA),
            cv.Optional(CONF_DEFAULT_PROFILE): cv.string_strict,
        }
    ).extend(cv.COMPONENT_SCHEMA),
    _validate_config,
)


async def to_code(config):
    hub = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(hub, config)

    cg.add(hub.set_control_interval_s(config[CONF_CONTROL_INTERVAL]))

    sensor_pool_bindings = [
        (CONF_SOIL_MOISTURE_ID, CONF_SOIL_MOISTURE_IDS, hub.add_soil_moisture_sensor),
        (CONF_SOIL_TEMPERATURE_ID, CONF_SOIL_TEMPERATURE_IDS, hub.add_soil_temperature_sensor),
        (CONF_ILLUMINANCE_ID, CONF_ILLUMINANCE_IDS, hub.add_illuminance_sensor),
        (CONF_AIR_TEMPERATURE_ID, CONF_AIR_TEMPERATURE_IDS, hub.add_air_temperature_sensor),
        (CONF_AIR_HUMIDITY_ID, CONF_AIR_HUMIDITY_IDS, hub.add_air_humidity_sensor),
        (CONF_EXTERNAL_TEMPERATURE_ID, CONF_EXTERNAL_TEMPERATURE_IDS, hub.add_external_temperature_sensor),
        (CONF_HUMIDIFIER_POWER_ID, CONF_HUMIDIFIER_POWER_IDS, hub.add_humidifier_power_sensor),
    ]
    for single_key, plural_key, adder in sensor_pool_bindings:
        for sensor_id in config.get(single_key, config.get(plural_key, [])):
            ent = await cg.get_variable(sensor_id)
            cg.add(adder(ent))

    actuator_bindings = [
        (CONF_TIME_ID, hub.set_time),
        (CONF_PUMP_SWITCH_ID, hub.set_pump_switch),
        (CONF_LAMP_SWITCH_ID, hub.set_lamp_switch),
        (CONF_HUMIDIFIER_SWITCH_ID, hub.set_humidifier_switch),
        (CONF_HEAT_OUTPUT_ID, hub.set_heat_output),
        (CONF_CIRCULATION_FAN_ID, hub.set_circulation_fan),
        (CONF_EXHAUST_FAN_ID, hub.set_exhaust_fan),
        (CONF_STATUS_LED_ID, hub.set_status_led),
    ]
    for key, setter in actuator_bindings:
        if key in config:
            ent = await cg.get_variable(config[key])
            cg.add(setter(ent))

    if heating := config.get(CONF_HEATING):
        cg.add(hub.set_heat_coef_int(heating[CONF_COEF_INT]))
        cg.add(hub.set_heat_coef_ext(heating[CONF_COEF_EXT]))
        cg.add(hub.set_heat_ki_per_min(heating[CONF_KI_PER_MIN]))
        cg.add(hub.set_heat_integral_max(heating[CONF_INTEGRAL_MAX]))
        cg.add(hub.set_heat_overheat_trip(heating[CONF_OVERHEAT_TRIP]))
        cg.add(hub.set_heat_overheat_resume(heating[CONF_OVERHEAT_RESUME]))
        cg.add(hub.set_heat_soil_temp_stale_s(heating[CONF_SOIL_TEMP_STALE_TIMEOUT]))
        cg.add(hub.set_heat_ext_temp_stale_s(heating[CONF_EXTERNAL_TEMP_STALE_TIMEOUT]))
        cg.add(hub.set_heat_air_temp_stale_s(heating[CONF_AIR_TEMP_STALE_TIMEOUT]))

    if humid := config.get(CONF_HUMIDIFIER):
        cg.add(hub.set_humid_pid_mode(humid[CONF_MODE] == "pid"))
        cg.add(hub.set_humid_vpd_on_offset(humid[CONF_VPD_ON_OFFSET]))
        cg.add(hub.set_humid_vpd_off_offset(humid[CONF_VPD_OFF_OFFSET]))
        cg.add(hub.set_humid_min_holdoff_s(humid[CONF_MIN_HOLDOFF]))
        cg.add(hub.set_humid_min_on_time_s(humid[CONF_MIN_ON_TIME]))
        cg.add(hub.set_humid_kp(humid[CONF_KP]))
        cg.add(hub.set_humid_ki_per_min(humid[CONF_KI_PER_MIN]))
        cg.add(hub.set_humid_kd_sec(humid[CONF_KD_SEC]))
        cg.add(hub.set_humid_integral_max(humid[CONF_INTEGRAL_MAX]))
        cg.add(hub.set_humid_derivative_tau_s(humid[CONF_DERIVATIVE_TAU]))
        cg.add(hub.set_humid_tpi_period_s(humid[CONF_TPI_PERIOD]))
        cg.add(hub.set_humid_min_pulse_s(humid[CONF_MIN_PULSE]))
        cg.add(hub.set_humid_min_off_s(humid[CONF_MIN_OFF_TIME]))
        cg.add(hub.set_humid_settle_time_s(humid[CONF_SETTLE_TIME]))
        cg.add(hub.set_humid_power_ok_min(humid[CONF_POWER_OK_MIN]))
        cg.add(hub.set_humid_power_empty_max(humid[CONF_POWER_EMPTY_MAX]))
        cg.add(hub.set_humid_empty_checks_for_lockout(humid[CONF_EMPTY_CHECKS_FOR_LOCKOUT]))
        cg.add(hub.set_humid_power_baseline_subtraction(humid[CONF_POWER_BASELINE_SUBTRACTION]))
        cg.add(hub.set_humid_co_load_settle_s(humid[CONF_CO_LOAD_SETTLE]))

    if water := config.get(CONF_WATERING):
        cg.add(hub.set_water_boot_stabilize_s(water[CONF_BOOT_STABILIZE]))
        cg.add(hub.set_water_ble_stale_timeout_s(water[CONF_BLE_STALE_TIMEOUT]))
        cg.add(hub.set_water_ble_fault_timeout_s(water[CONF_BLE_FAULT_TIMEOUT]))
        cg.add(hub.set_water_min_valid_moisture(water[CONF_MIN_VALID_MOISTURE]))
        cg.add(hub.set_water_min_rise_pct(water[CONF_MIN_RISE_PCT]))
        cg.add(hub.set_water_max_unresponsive_pulses(water[CONF_MAX_UNRESPONSIVE_PULSES]))
        cg.add(hub.set_water_emergency_moisture(water[CONF_EMERGENCY_MOISTURE]))
        cg.add(hub.set_water_default_pulse_duration(water[CONF_DEFAULT_PULSE_DURATION]))
        cg.add(hub.set_water_default_soak_cooldown(water[CONF_DEFAULT_SOAK_COOLDOWN]))
        cg.add(hub.set_water_default_max_daily_cap(water[CONF_DEFAULT_MAX_DAILY_CAP]))
        cg.add(hub.set_water_default_pump_flow_rate(water[CONF_DEFAULT_PUMP_FLOW_RATE]))

    if fans := config.get(CONF_FANS):
        cg.add(hub.set_fan_thermal_trigger_offset(fans[CONF_THERMAL_TRIGGER_OFFSET]))
        cg.add(hub.set_fan_thermal_ramp_span(fans[CONF_THERMAL_RAMP_SPAN]))
        cg.add(hub.set_fan_dehum_trigger_offset(fans[CONF_DEHUM_TRIGGER_OFFSET]))
        cg.add(hub.set_fan_dehum_ramp_span(fans[CONF_DEHUM_RAMP_SPAN]))
        cg.add(hub.set_fan_min_ramp_pct(fans[CONF_MIN_RAMP_PCT]))
        cg.add(hub.set_fan_humidifier_assist_pct(fans[CONF_HUMIDIFIER_ASSIST_PCT]))
        cg.add(hub.set_fan_humidifier_overrun_s(fans[CONF_HUMIDIFIER_OVERRUN]))

    if default_profile := config.get(CONF_DEFAULT_PROFILE):
        cg.add(hub.set_default_profile(default_profile))

    if profiles := config.get(CONF_PROFILES):
        options = ["Custom"]
        for p in profiles:
            cg.add(
                hub.add_profile(
                    p[CONF_NAME],
                    p[CONF_PHOTOPERIOD_H],
                    p[CONF_TEMP_DAY_C],
                    p[CONF_TEMP_NIGHT_C],
                    p[CONF_TARGET_VPD_KPA],
                    p[CONF_CIRC_DAY_PCT],
                    p[CONF_CIRC_NIGHT_PCT],
                    p[CONF_EXHAUST_BASE_PCT],
                    p[CONF_MOISTURE_START_PCT],
                    p[CONF_MOISTURE_TARGET_PCT],
                )
            )
            if p[CONF_NAME] not in options:
                options.append(p[CONF_NAME])
        REGISTERED_PROFILE_OPTIONS[str(config[CONF_ID])] = options
    else:
        REGISTERED_PROFILE_OPTIONS[str(config[CONF_ID])] = ["Custom"]
