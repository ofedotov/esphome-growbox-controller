# esphome-growbox-controller

Standalone, reusable ESPHome external component implementing an autonomous 6-channel growbox control engine in C++17. All real-time control loops, safety lockouts, VPD regulation, and profile presets run on the microcontroller independently of Home Assistant. Home Assistant is optional and used only for external outdoor temperature feedforward (and optional dashboards/alerts).

## Features

- **Domain-agnostic control core (`control_engine.h/.cpp`):** Zero ESPHome header dependencies, zero hardcoded crop/stage presets, fully unit-tested on the host with `clang++ -Wall -Wextra -Werror`.
- **Optional hardware channels & universal multi-sensor pools:** Wire all 6 channels or any subset (e.g. heating + lamp only). Every input sensor line (`soil_moisture_id` / `soil_moisture_ids`, `soil_temperature_id` / `soil_temperature_ids`, `illuminance_id` / `illuminance_ids`, `air_temperature_id` / `air_temperature_ids`, `air_humidity_id` / `air_humidity_ids`, `external_temperature_id` / `external_temperature_ids`, `humidifier_power_id` / `humidifier_power_ids`) accepts either a single sensor ID or a list of any number of sensors and applies one unified `SensorPool` filter (freshness + physical validity bounds -> statistical median: middle value for odd `N`, mean of middle pair for even `N`, seamless single-sensor fallback).
- **Heating mat TPI + Integral + External Feedforward:**
  `duty = clamp(coef_int * err + integral + coef_ext * (T_target - T_ext), 0, 1)`
  with conditional anti-windup, configurable overheat cutoff hysteresis (default `35.0 / 34.0 °C`), `soil_temp -> air_temp` fallback, and automatic zeroing of the external feedforward term if `external_temperature_id` is missing or stale (`> 45 min`).
- **Humidifier VPD loop (Hysteresis or PID+TPI) + PZEM-004T dry-run lockout:**
  On-chip Tetens VPD calculation with selectable `mode: hysteresis` (`90 s` anti-short-cycle holdoff, `+0.08 / -0.07 kPa` hysteresis) or `mode: pid` (PI/PID with filtered measurement derivative, unilateral `[0, integral_max]` anti-windup, `45 s` TPI window, and `min_pulse` / `min_off_time` PSU protection), settled power classification (`2/2 OK`, `1/2 Empty`, `2/2 Empty`), optional shared-inlet baseline subtraction (`power_baseline_subtraction: true` + `co_load_settle: 4s` + `notify_heat_conducting(bool)` for meters placed upstream of lamp/heater loads), and automatic SSR shutoff + independent lockout after `2` consecutive settled checks `< 4.5 W`. Cleared via `Clear Lockout` or toggling `Auto Humidifier VPD` off and on.
- **Coordinated 12V PWM fans with independent channel switches:** Independent `auto_circulation` (day/night circulation speed plus optional humidifier-coupled blower assist `humidifier_assist_pct` + `humidifier_overrun` post-purge) and `auto_exhaust` (base speed ramped by over-temperature or excess humidity while humidifier is OFF).
- **Pulse-and-soak watering state machine:** Independent `1 s` pump watchdog (max `60 s`), `90 s` boot stabilize, stale soil sensor pause/fault, `< 5%` probe-in-air guard, soak cooldown, daily mL cap with midnight/24 h rollover, daytime-only with `< 18%` emergency bypass, and 3-pulse no-rise lockout.
- **Strict idempotent auto loops:** When an `Auto ...` switch is ON, the engine enforces the desired state every control tick. Manual control requires turning that loop's `Auto` switch OFF (except `Manual Pulse`, `Prime Tubing`, and `Emergency Stop`).
- **Phenophase- and plant-type-agnostic presets:** No built-in botanical presets are shipped. Define any custom `profiles:` and optional `default_profile:` in YAML; when `profiles:` is omitted, the controller starts in `Custom` with neutral physical defaults (`12 h` photoperiod, `22/18 °C`, `1.00 kPa` VPD, `30/45%` moisture). Wide physical setpoint bounds (`5–45 °C`, `0.10–3.00 kPa` VPD, `5–95%` moisture) accommodate cold stratification, dry climates, or high-humidity chambers. Editing any profile-linked setpoint automatically switches the active profile to `Custom`.
- **Wear-safe NVS persistence:** Saves immediately on discrete user/lockout changes and throttles clock anchor saves to every `15 min`.

## Installation

### From GitHub
```yaml
external_components:
  - source: github://ofedotov/esphome-growbox-controller@main
    components: [growbox_controller]
```

### Local path
```yaml
external_components:
  - source:
      type: local
      path: esphome-growbox-controller/components
    components: [growbox_controller]
```

See [examples/growbox_controller_full.yaml](examples/growbox_controller_full.yaml) and [examples/growbox_controller_minimal.yaml](examples/growbox_controller_minimal.yaml).

## Sub-Platforms

All sub-platform entities are optional under `platform: growbox_controller` with `growbox_controller_id`:

- **`sensor`:** `air_vpd`, `heat_duty`, `humidifier_duty`, `daily_pumped`, `total_pumped`, `soak_remaining`, `soil_moisture`, `soil_temperature`, `illuminance`, `air_temperature`, `air_humidity`, `external_temperature`, `soil_signal_age`, `external_temp_age`, `target_temperature`, `humidifier_net_power`
- **`binary_sensor`:** `fault_lockout`, `watering_lockout`, `humidifier_lockout`, `humidifier_empty`, `is_day`, `overheat_active`, `external_temp_active`
- **`text_sensor`:** `watering_status`, `humidifier_tanks`
- **`number`:** `day_start_hour`, `photoperiod_hours`, `day_target_temp`, `night_target_temp`, `target_vpd`, `circulation_day_speed`, `circulation_night_speed`, `exhaust_base_speed`, `start_moisture`, `target_moisture`, `pulse_duration`, `soak_cooldown`, `max_daily_cap`, `pump_flow_rate`
- **`switch`:** `auto_photoperiod`, `auto_heating`, `auto_humidifier`, `auto_circulation`, `auto_exhaust`, `auto_watering`, `daytime_only_watering`
- **`select`:** `profile`
- **`button`:** `manual_pulse`, `emergency_stop`, `clear_lockout`, `prime_tubing`, `reset_daily_volume`

## Running Host Tests

```bash
# Pure C++17 control engine unit tests
clang++ -std=c++17 -Wall -Wextra -Werror \
  -I components/growbox_controller \
  components/growbox_controller/control_engine.cpp \
  tests/test_control_engine.cpp \
  -o /tmp/test_control_engine && /tmp/test_control_engine

# Mock-ESPHome adapter compile & integration test
clang++ -std=c++17 -Wall -Wextra -Werror \
  -I tests/mock_esphome -I components/growbox_controller \
  components/growbox_controller/control_engine.cpp \
  components/growbox_controller/growbox_controller.cpp \
  tests/test_adapter_compile.cpp \
  -o /tmp/test_adapter_compile && /tmp/test_adapter_compile

# Python schema, C++ binding, enum parity, and YAML checks
python3 tests/test_schema.py
```

## License

MIT
