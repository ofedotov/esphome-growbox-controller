#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

#include "control_engine.h"

using namespace growbox;

namespace {

int g_tests = 0;

void advance_s(ControlEngine &eng, uint32_t seconds) {
  for (uint32_t i = 0; i < seconds; ++i) {
    auto cmds = eng.tick_1s();
    if (cmds.set_pump_off && eng.pump_state()) {
      eng.on_pump_state_changed(false);
    }
    if (cmds.has_humidifier_cmd) {
      auto fan_cmds = eng.on_humidifier_state_changed(cmds.humidifier_on);
      if (fan_cmds.has_circ_fan_cmd) {
        eng.sync_circ_fan_state(fan_cmds.circ_fan_pct > 0, fan_cmds.circ_fan_pct);
      }
    }
    if (cmds.has_circ_fan_cmd) {
      eng.sync_circ_fan_state(cmds.circ_fan_pct > 0, cmds.circ_fan_pct);
    }
  }
}

void apply_basic(ControlEngine &eng, const ActuatorCommands &cmds) {
  if (cmds.set_pump_off && eng.pump_state()) eng.on_pump_state_changed(false);
  else if (cmds.set_pump_on && !eng.pump_state()) eng.on_pump_state_changed(true);
  if (cmds.has_lamp_cmd) eng.sync_lamp_state(cmds.lamp_on);
  if (cmds.has_humidifier_cmd) eng.on_humidifier_state_changed(cmds.humidifier_on);
  if (cmds.has_circ_fan_cmd) eng.sync_circ_fan_state(cmds.circ_fan_pct > 0, cmds.circ_fan_pct);
  if (cmds.has_exhaust_fan_cmd) eng.sync_exhaust_fan_state(cmds.exhaust_fan_pct > 0, cmds.exhaust_fan_pct);
}

bool near(float a, float b, float eps = 1e-2f) { return std::fabs(a - b) <= eps; }

void test_profiles_and_custom_switch() {
  // Zero-preset boot starts in "Custom" with neutral physical defaults
  ControlEngine zero;
  zero.init();
  assert(zero.profile_options().size() == 1u);
  assert(zero.profile_options()[0] == "Custom");
  assert(zero.current_profile_name() == "Custom");
  assert(near(zero.get_setpoint(SetpointKey::PHOTOPERIOD_HOURS), 12.0f));
  assert(near(zero.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 22.0f));
  assert(near(zero.get_setpoint(SetpointKey::NIGHT_TARGET_TEMP), 18.0f));
  assert(near(zero.get_setpoint(SetpointKey::TARGET_VPD), 1.00f));
  assert(near(zero.get_setpoint(SetpointKey::START_MOISTURE), 30.0f));
  assert(near(zero.get_setpoint(SetpointKey::TARGET_MOISTURE), 45.0f));

  // Widened physical bounds accommodate cold stratification, dry, and wet regimes
  zero.set_setpoint(SetpointKey::DAY_TARGET_TEMP, 6.0f);
  zero.set_setpoint(SetpointKey::NIGHT_TARGET_TEMP, 6.0f);
  zero.set_setpoint(SetpointKey::TARGET_VPD, 0.20f);
  zero.set_setpoint(SetpointKey::START_MOISTURE, 10.0f);
  zero.set_setpoint(SetpointKey::TARGET_MOISTURE, 85.0f);
  assert(near(zero.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 6.0f));
  assert(near(zero.get_setpoint(SetpointKey::NIGHT_TARGET_TEMP), 6.0f));
  assert(near(zero.get_setpoint(SetpointKey::TARGET_VPD), 0.20f));
  assert(near(zero.get_setpoint(SetpointKey::START_MOISTURE), 10.0f));
  assert(near(zero.get_setpoint(SetpointKey::TARGET_MOISTURE), 85.0f));
  zero.set_setpoint(SetpointKey::TARGET_VPD, 2.50f);
  assert(near(zero.get_setpoint(SetpointKey::TARGET_VPD), 2.50f));

  // User-defined presets with explicit default_profile
  EngineConfig cfg{};
  cfg.profiles = {
      {"Preset A", 16.0f, 26.5f, 24.0f, 0.75f, 30.0f, 15.0f, 0.0f, 35.0f, 50.0f},
      {"Preset B", 14.0f, 23.0f, 19.5f, 1.00f, 55.0f, 30.0f, 10.0f, 28.0f, 44.0f},
      {"Cold Stratification", 8.0f, 6.0f, 5.0f, 0.25f, 20.0f, 10.0f, 0.0f, 60.0f, 80.0f},
  };
  cfg.default_profile = "Preset B";

  ControlEngine eng;
  eng.init(cfg);
  assert(eng.current_profile_name() == "Preset B");
  assert(near(eng.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 23.0f));
  assert(near(eng.get_setpoint(SetpointKey::START_MOISTURE), 28.0f));

  assert(eng.select_profile("Preset A"));
  assert(eng.current_profile_name() == "Preset A");
  assert(near(eng.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 26.5f));
  assert(near(eng.get_setpoint(SetpointKey::TARGET_VPD), 0.75f));

  // Changing a profile-linked setpoint switches to Custom
  eng.set_setpoint(SetpointKey::TARGET_VPD, 0.85f);
  assert(eng.current_profile_name() == "Custom");

  // Selecting an unknown profile returns false and leaves state untouched
  assert(!eng.select_profile("Does Not Exist"));
  assert(eng.current_profile_name() == "Custom");

  // Changing non-profile parameter preserves active preset
  assert(eng.select_profile("Cold Stratification"));
  assert(near(eng.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 6.0f));
  assert(near(eng.get_setpoint(SetpointKey::TARGET_MOISTURE), 80.0f));
  eng.set_setpoint(SetpointKey::MAX_DAILY_CAP, 900.0f);
  assert(eng.current_profile_name() == "Cold Stratification");
  ++g_tests;
}

void test_heating_tpi_integral_and_feedforward() {
  EngineConfig cfg{};
  cfg.heating.overheat_trip_c = 29.0f;
  cfg.heating.overheat_resume_c = 28.5f;
  ControlEngine eng;
  eng.init(cfg);
  eng.set_auto_mode(SwitchKey::AUTO_HEATING, true);
  eng.set_setpoint(SetpointKey::DAY_TARGET_TEMP, 23.5f);
  eng.set_setpoint(SetpointKey::DAY_START_HOUR, 7.0f);
  eng.set_setpoint(SetpointKey::PHOTOPERIOD_HOURS, 16.0f);

  TimeSample day{true, 10, 0, 2026, 12, 22};

  // Steady-state error without external temp: integral builds smoothly
  eng.on_soil_temp(22.5f);  // err = +1.0 -> p = 0.30
  auto c1 = eng.tick_control(day);
  assert(c1.has_heat_cmd);
  assert(c1.heat_duty > 0.30f && c1.heat_duty < 0.32f);
  float i1 = eng.heat_integral();
  assert(i1 > 0.0f);

  // Run 40 more ticks (10 min): integral grows and stays clamped <= 0.35
  for (int i = 0; i < 40; ++i) {
    advance_s(eng, 15);
    eng.on_soil_temp(22.5f);
    c1 = eng.tick_control(day);
  }
  assert(eng.heat_integral() > i1);
  assert(eng.heat_integral() <= 0.35f + 1e-4f);
  float duty_no_ext = c1.heat_duty;

  // Cold external temperature adds feedforward (coef_ext * (23.5 - 3.5) = 0.40)
  eng.on_external_temp(3.5f);
  auto c2 = eng.tick_control(day);
  assert(c2.heat_duty > duty_no_ext + 0.25f);
  assert(eng.telemetry().external_temp_active);

  // External temp goes stale after > 45 min (2700 s) -> drops cleanly to internal-only
  advance_s(eng, 2705);
  eng.on_soil_temp(22.5f);
  auto c3 = eng.tick_control(day);
  assert(!eng.telemetry().external_temp_active);
  assert(c3.heat_duty < c2.heat_duty);
  assert(near(c3.heat_duty, duty_no_ext, 0.35f));

  // Soil temp stale -> falls back to air temp
  advance_s(eng, 1505);
  eng.on_air_temp(21.5f);  // err = 2.0
  auto c4 = eng.tick_control(day);
  assert(c4.heat_duty >= 0.60f);

  // Overheat cutoff hysteresis (trip >= 29.0, stay off at 28.7, resume <= 28.5)
  eng.on_soil_temp(29.1f);
  auto c5 = eng.tick_control(day);
  assert(c5.heat_duty == 0.0f);
  assert(eng.telemetry().overheat_active);
  assert(near(eng.heat_integral(), 0.0f));

  eng.on_soil_temp(28.7f);
  auto c6 = eng.tick_control(day);
  assert(c6.heat_duty == 0.0f);
  assert(eng.telemetry().overheat_active);

  eng.on_soil_temp(22.0f);
  auto c7 = eng.tick_control(day);
  assert(!eng.telemetry().overheat_active);
  assert(c7.heat_duty > 0.30f);

  // Turning auto heating off clears duty and integral
  eng.set_auto_mode(SwitchKey::AUTO_HEATING, false);
  assert(near(eng.heat_integral(), 0.0f));
  assert(near(eng.telemetry().heat_duty_pct, 0.0f));
  ++g_tests;
}

void test_anti_windup_saturation() {
  ControlEngine eng;
  eng.init();
  eng.set_auto_mode(SwitchKey::AUTO_HEATING, true);
  eng.set_setpoint(SetpointKey::DAY_TARGET_TEMP, 28.0f);
  TimeSample day{true, 12, 0, 2026, 12, 22};

  // Large positive error saturates P=0.30*10=3.0 -> >= 1.0 -> integral must NOT wind up
  for (int i = 0; i < 20; ++i) {
    advance_s(eng, 15);
    eng.on_soil_temp(18.0f);
    auto c = eng.tick_control(day);
    assert(near(c.heat_duty, 1.0f));
  }
  assert(near(eng.heat_integral(), 0.0f));

  // Negative error saturates low at 0.0 -> integral must NOT wind up negative
  eng.set_setpoint(SetpointKey::DAY_TARGET_TEMP, 18.0f);
  for (int i = 0; i < 20; ++i) {
    advance_s(eng, 15);
    eng.on_soil_temp(24.0f);
    auto c = eng.tick_control(day);
    assert(near(c.heat_duty, 0.0f));
  }
  assert(near(eng.heat_integral(), 0.0f));
  ++g_tests;
}

void test_humidifier_vpd_and_pzem_lockout() {
  ControlEngine eng;
  eng.init();
  eng.set_auto_mode(SwitchKey::AUTO_HUMIDIFIER, true);
  eng.set_setpoint(SetpointKey::TARGET_VPD, 0.95f);

  // At T=25 °C, RH=50%, VPD ~= 1.58 kPa > 0.95 + 0.08 -> turn ON
  eng.on_air_temp(25.0f);
  eng.on_air_humidity(50.0f);
  auto c1 = eng.tick_control();
  assert(c1.has_humidifier_cmd && c1.humidifier_on);
  apply_basic(eng, c1);
  assert(eng.humidifier_state());

  // Inside 90 s holdoff: must NOT toggle OFF even if VPD drops
  advance_s(eng, 30);
  eng.on_air_temp(25.0f);
  eng.on_air_humidity(85.0f);
  auto c2 = eng.tick_control();
  assert(!c2.has_humidifier_cmd);

  // PZEM reading during settle time (< 25 s) is ignored; after 25 s it classifies
  auto p0 = eng.on_humidifier_power(19.5f);  // 30 s elapsed since turn_on
  assert(!p0.has_humidifier_cmd);
  assert(eng.format_humidifier_tanks() == "2/2 OK");
  assert(!eng.telemetry().humidifier_empty);

  eng.on_humidifier_power(9.5f);
  assert(eng.format_humidifier_tanks() == "1/2 Empty");
  assert(eng.telemetry().humidifier_empty);
  assert(!eng.telemetry().humidifier_lockout);

  // Single < 4.5 W reading must NOT lock out yet
  advance_s(eng, 10);
  auto p1 = eng.on_humidifier_power(2.0f);
  assert(!p1.has_humidifier_cmd);
  assert(eng.format_humidifier_tanks() == "2/2 Empty");
  assert(!eng.telemetry().humidifier_lockout);

  // Second consecutive settled < 4.5 W reading -> shutoff + independent humidifier lockout
  advance_s(eng, 10);
  auto p2 = eng.on_humidifier_power(1.8f);
  assert(p2.has_humidifier_cmd && !p2.humidifier_on);
  apply_basic(eng, p2);
  assert(eng.telemetry().humidifier_lockout);
  assert(!eng.telemetry().watering_lockout);

  // Stays locked out even if VPD is high again after holdoff
  advance_s(eng, 100);
  eng.on_air_temp(25.0f);
  eng.on_air_humidity(40.0f);
  auto c3 = eng.tick_control();
  assert(!c3.has_humidifier_cmd || !c3.humidifier_on);

  // Toggle Auto Humidifier OFF -> ON clears lockout
  eng.set_auto_mode(SwitchKey::AUTO_HUMIDIFIER, false);
  eng.set_auto_mode(SwitchKey::AUTO_HUMIDIFIER, true);
  assert(!eng.telemetry().humidifier_lockout);
  auto c4 = eng.tick_control();
  assert(c4.has_humidifier_cmd && c4.humidifier_on);
  apply_basic(eng, c4);

  // Trigger lockout again, verify Clear Lockout button clears it
  advance_s(eng, 30);
  eng.on_humidifier_power(1.0f);
  advance_s(eng, 10);
  auto p3 = eng.on_humidifier_power(1.0f);
  apply_basic(eng, p3);
  assert(eng.telemetry().humidifier_lockout);
  eng.handle_button(ButtonKey::CLEAR_LOCKOUT);
  assert(!eng.telemetry().humidifier_lockout);
  ++g_tests;
}

void test_photoperiod_clock_and_fans() {
  ControlEngine eng;
  eng.init();
  eng.set_auto_mode(SwitchKey::AUTO_PHOTOPERIOD, true);
  eng.set_auto_mode(SwitchKey::AUTO_CIRCULATION, true);
  eng.set_auto_mode(SwitchKey::AUTO_EXHAUST, true);
  eng.set_setpoint(SetpointKey::DAY_START_HOUR, 7.0f);
  eng.set_setpoint(SetpointKey::PHOTOPERIOD_HOURS, 16.0f);
  eng.set_setpoint(SetpointKey::CIRCULATION_DAY_SPEED, 60.0f);
  eng.set_setpoint(SetpointKey::CIRCULATION_NIGHT_SPEED, 25.0f);
  eng.set_setpoint(SetpointKey::EXHAUST_BASE_SPEED, 10.0f);
  eng.set_setpoint(SetpointKey::DAY_TARGET_TEMP, 23.0f);
  eng.set_setpoint(SetpointKey::TARGET_VPD, 1.00f);

  // Daytime at 10:00
  auto c1 = eng.tick_control({true, 10, 0, 2026, 12, 22});
  assert(c1.has_lamp_cmd && c1.lamp_on);
  assert(c1.has_circ_fan_cmd && c1.circ_fan_pct == 60);
  assert(c1.has_exhaust_fan_cmd && c1.exhaust_fan_pct == 10);
  apply_basic(eng, c1);

  // Over-temperature drives exhaust fan up
  eng.on_soil_temp(27.5f);  // 4.5 C above target -> over_t = 3.0 -> 100%
  auto c2 = eng.tick_control({true, 10, 5, 2026, 12, 22});
  assert(c2.has_exhaust_fan_cmd && c2.exhaust_fan_pct == 100);
  apply_basic(eng, c2);

  // Return to nominal conditions so exhaust drops back to base 10%
  eng.on_soil_temp(23.0f);
  eng.on_air_temp(23.0f);
  eng.on_air_humidity(65.0f);  // VPD ~= 0.98 kPa
  auto c_norm = eng.tick_control({true, 10, 8, 2026, 12, 22});
  assert(c_norm.has_exhaust_fan_cmd && c_norm.exhaust_fan_pct == 10);
  apply_basic(eng, c_norm);

  // Excess humidity (low VPD) drives exhaust when humidifier is OFF
  eng.on_air_humidity(92.0f);  // VPD ~= 0.22 kPa << 0.75 -> high dehum exhaust
  auto c3 = eng.tick_control({true, 10, 10, 2026, 12, 22});
  assert(c3.has_exhaust_fan_cmd && c3.exhaust_fan_pct > 70);
  apply_basic(eng, c3);

  // Nighttime at 02:00 turns lamp OFF and drops circ fan to night speed
  eng.on_air_humidity(65.0f);
  auto c4 = eng.tick_control({true, 2, 0, 2026, 12, 23});
  assert(c4.has_lamp_cmd && !c4.lamp_on);
  assert(c4.has_circ_fan_cmd && c4.circ_fan_pct == 25);
  apply_basic(eng, c4);

  // Idempotent enforcement: manual lamp toggle while Auto Photoperiod is ON gets corrected next tick
  eng.sync_lamp_state(true);
  auto c5 = eng.tick_control({true, 2, 1, 2026, 12, 23});
  assert(c5.has_lamp_cmd && !c5.lamp_on);
  ++g_tests;
}

void test_watering_guards_and_lockout() {
  ControlEngine eng;
  eng.init();
  eng.set_auto_mode(SwitchKey::AUTO_WATERING, true);
  eng.set_auto_mode(SwitchKey::DAYTIME_ONLY_WATERING, true);
  eng.set_setpoint(SetpointKey::START_MOISTURE, 30.0f);
  eng.set_setpoint(SetpointKey::TARGET_MOISTURE, 44.0f);
  eng.set_setpoint(SetpointKey::PULSE_DURATION, 4.0f);
  eng.set_setpoint(SetpointKey::SOAK_COOLDOWN, 45.0f);
  eng.set_setpoint(SetpointKey::PUMP_FLOW_RATE, 25.0f);
  eng.set_setpoint(SetpointKey::MAX_DAILY_CAP, 600.0f);

  TimeSample day{true, 12, 0, 2026, 12, 22};
  TimeSample night{true, 2, 0, 2026, 12, 22};

  // Guard 1: boot stabilize (< 90 s)
  eng.on_soil_moisture(25.0f);
  assert(!eng.tick_control(day).set_pump_on);
  assert(eng.format_watering_status().find("Boot Stabilizing") == 0);

  // Guard 2: probe in air (< 5%)
  advance_s(eng, 95);
  eng.on_soil_moisture(2.0f);
  assert(!eng.tick_control(day).set_pump_on);
  assert(eng.format_watering_status().find("Probe in Air") != std::string::npos);

  // Guard 3: daytime-only pauses night watering >= 18%, but emergency < 18% bypasses
  eng.on_soil_moisture(25.0f);
  assert(!eng.tick_control(night).set_pump_on);
  eng.on_soil_moisture(16.0f);
  auto cem = eng.tick_control(night);
  assert(cem.set_pump_on);
  apply_basic(eng, cem);
  advance_s(eng, 4);  // watchdog turns off after 4 s (100 mL pumped)
  assert(!eng.pump_state());
  assert(near(eng.telemetry().daily_pumped_ml, 100.0f));

  // Guard 4: soak cooldown blocks immediate re-pulse
  eng.on_soil_moisture(16.5f);
  assert(!eng.tick_control(day).set_pump_on);
  assert(eng.telemetry().soak_remaining_min > 40.0f);

  // Guard 5: 3 unresponsive pulses -> Watering Lockout
  advance_s(eng, 45 * 60 + 5);
  eng.on_soil_moisture(16.5f);  // < 16 + 2 -> pulse #2
  auto p2 = eng.tick_control(day);
  assert(p2.set_pump_on);
  apply_basic(eng, p2);
  advance_s(eng, 4);

  advance_s(eng, 45 * 60 + 5);
  eng.on_soil_moisture(17.0f);  // < 16 + 2 -> pulse #3
  auto p3 = eng.tick_control(day);
  assert(p3.set_pump_on);
  apply_basic(eng, p3);
  advance_s(eng, 4);

  advance_s(eng, 45 * 60 + 5);
  eng.on_soil_moisture(17.0f);  // 3rd failed rise -> LOCKOUT
  auto p4 = eng.tick_control(day);
  assert(!p4.set_pump_on);
  assert(eng.telemetry().watering_lockout);
  assert(eng.telemetry().fault_lockout);

  // Clear lockout, verify priming does NOT add to daily volume
  eng.handle_button(ButtonKey::CLEAR_LOCKOUT);
  assert(!eng.telemetry().watering_lockout);
  float before_ml = eng.telemetry().daily_pumped_ml;
  auto pr = eng.handle_button(ButtonKey::PRIME_TUBING);
  assert(pr.set_pump_on);
  apply_basic(eng, pr);
  advance_s(eng, 10);
  assert(!eng.pump_state());
  assert(near(eng.telemetry().daily_pumped_ml, before_ml));

  // Verify midnight reset
  eng.on_midnight();
  assert(near(eng.telemetry().daily_pumped_ml, 0.0f));
  assert(eng.telemetry().total_pumped_ml >= 299.0f);
  ++g_tests;
}

void test_persistence_roundtrip_and_invalid_header() {
  EngineConfig cfg{};
  cfg.profiles = {
      {"Preset A", 16.0f, 23.5f, 20.0f, 0.95f, 50.0f, 30.0f, 0.0f, 30.0f, 44.0f},
      {"Preset B", 16.0f, 23.0f, 19.0f, 1.10f, 65.0f, 35.0f, 15.0f, 28.0f, 44.0f},
  };
  cfg.default_profile = "Preset A";

  ControlEngine eng;
  eng.init(cfg);
  assert(eng.select_profile("Preset B"));
  eng.set_auto_mode(SwitchKey::AUTO_HEATING, true);
  eng.set_setpoint(SetpointKey::MAX_DAILY_CAP, 1200.0f);
  auto saved = eng.save_state();

  // Corrupted magic rejected
  PersistedState bad = saved;
  bad.magic = 0x12345678u;
  ControlEngine eng2;
  eng2.init(cfg);
  assert(!eng2.load_state(bad));
  assert(eng2.current_profile_name() == "Preset A");

  // Valid roundtrip restores profile, auto flags, and setpoints
  assert(eng2.load_state(saved));
  assert(eng2.current_profile_name() == "Preset B");
  assert(eng2.get_auto_mode(SwitchKey::AUTO_HEATING));
  assert(near(eng2.get_setpoint(SetpointKey::MAX_DAILY_CAP), 1200.0f));

  // Loading state into zero-preset engine falls back cleanly to "Custom"
  ControlEngine eng_zero;
  eng_zero.init();
  assert(eng_zero.load_state(saved));
  assert(eng_zero.current_profile_name() == "Custom");
  assert(eng_zero.get_auto_mode(SwitchKey::AUTO_HEATING));
  assert(near(eng_zero.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 23.0f));

  // Reflash with modified preset values switches restored state to "Custom"
  EngineConfig cfg_mod = cfg;
  cfg_mod.profiles[1].temp_day_c = 25.0f;
  ControlEngine eng_mod;
  eng_mod.init(cfg_mod);
  assert(eng_mod.load_state(saved));
  assert(eng_mod.current_profile_name() == "Custom");
  assert(near(eng_mod.get_setpoint(SetpointKey::DAY_TARGET_TEMP), 23.0f));
  ++g_tests;
}

void test_configurable_watering_defaults_and_60s_pulse() {
  EngineConfig cfg{};
  cfg.watering.default_pulse_duration_s = 12.0f;
  cfg.watering.default_soak_cooldown_min = 60.0f;
  cfg.watering.default_max_daily_ml = 600.0f;
  cfg.watering.default_pump_flow_rate_ml_s = 26.5f;

  ControlEngine eng;
  eng.init(cfg);
  assert(near(eng.get_setpoint(SetpointKey::PULSE_DURATION), 12.0f));
  assert(near(eng.get_setpoint(SetpointKey::SOAK_COOLDOWN), 60.0f));
  assert(near(eng.get_setpoint(SetpointKey::MAX_DAILY_CAP), 600.0f));
  assert(near(eng.get_setpoint(SetpointKey::PUMP_FLOW_RATE), 26.5f));

  // Sub-irrigation trays support up to 60 s pulse duration (clamped at max_pulse_duration_s)
  eng.set_setpoint(SetpointKey::PULSE_DURATION, 55.0f);
  assert(near(eng.get_setpoint(SetpointKey::PULSE_DURATION), 55.0f));
  eng.set_setpoint(SetpointKey::PULSE_DURATION, 75.0f);
  assert(near(eng.get_setpoint(SetpointKey::PULSE_DURATION), 60.0f));
  ++g_tests;
}

void test_humidifier_blower_assist_and_overrun() {
  EngineConfig cfg{};
  cfg.fans.humidifier_assist_pct = 85;
  cfg.fans.humidifier_overrun_s = 15u;

  ControlEngine eng;
  eng.init(cfg);
  eng.set_setpoint(SetpointKey::CIRCULATION_DAY_SPEED, 0.0f);
  eng.set_setpoint(SetpointKey::CIRCULATION_NIGHT_SPEED, 0.0f);
  eng.set_setpoint(SetpointKey::EXHAUST_BASE_SPEED, 20.0f);

  // 1. When AUTO_CIRCULATION is OFF, manual fan control is untouched even if humidifier toggles
  auto c_manual = eng.on_humidifier_state_changed(true);
  assert(!c_manual.has_circ_fan_cmd);
  eng.on_humidifier_state_changed(false);

  // 2. Independent channel control: AUTO_CIRCULATION ON while AUTO_EXHAUST stays OFF
  eng.set_auto_mode(SwitchKey::AUTO_CIRCULATION, true);
  assert(!eng.get_auto_mode(SwitchKey::AUTO_EXHAUST));

  auto c_ctrl_idle = eng.tick_control(TimeSample{true, 12, 0, 2026, 12, 24});
  assert(!c_ctrl_idle.has_circ_fan_cmd);
  assert(!c_ctrl_idle.has_exhaust_fan_cmd);  // Exhaust untouched because AUTO_EXHAUST is OFF

  auto c_on = eng.on_humidifier_state_changed(true);
  assert(c_on.has_circ_fan_cmd && c_on.circ_fan_pct == 85);
  eng.sync_circ_fan_state(true, 85);

  auto c_ctrl_active = eng.tick_control(TimeSample{true, 12, 1, 2026, 12, 24});
  assert(!c_ctrl_active.has_circ_fan_cmd);  // Stays at 85%
  assert(!c_ctrl_active.has_exhaust_fan_cmd);

  // 3. Turning humidifier OFF keeps blower running during 15 s post-purge overrun
  auto c_off = eng.on_humidifier_state_changed(false);
  assert(!c_off.has_circ_fan_cmd);

  for (int i = 0; i < 14; ++i) {
    auto tick = eng.tick_1s();
    assert(!tick.has_circ_fan_cmd);
  }
  // At t = +15 s, post-purge finishes and returns blower to 0% (OFF)
  auto tick_done = eng.tick_1s();
  assert(tick_done.has_circ_fan_cmd && tick_done.circ_fan_pct == 0);
  eng.sync_circ_fan_state(false, 0);

  // 4. Conversely: AUTO_CIRCULATION OFF + AUTO_EXHAUST ON controls exhaust only
  eng.set_auto_mode(SwitchKey::AUTO_CIRCULATION, false);
  eng.set_auto_mode(SwitchKey::AUTO_EXHAUST, true);
  eng.set_setpoint(SetpointKey::CIRCULATION_DAY_SPEED, 50.0f);
  auto c_exh_only = eng.tick_control(TimeSample{true, 12, 2, 2026, 12, 24});
  assert(!c_exh_only.has_circ_fan_cmd);
  assert(c_exh_only.has_exhaust_fan_cmd && c_exh_only.exhaust_fan_pct == 20);
  ++g_tests;
}

void test_shared_meter_power_baseline_subtraction() {
  EngineConfig cfg{};
  cfg.humidifier.power_baseline_subtraction = true;
  cfg.humidifier.co_load_settle_s = 4u;
  cfg.humidifier.settle_time_s = 25u;
  cfg.humidifier.power_ok_min_w = 15.0f;
  cfg.humidifier.power_empty_max_w = 4.5f;
  cfg.humidifier.empty_checks_for_lockout = 2u;

  ControlEngine eng;
  eng.init(cfg);

  // 1. Daytime boot: lamp turns ON (62 W), heater TPI cycles OFF -> ON (62 W -> 213 W) while humidifier is OFF
  eng.sync_lamp_state(true);
  advance_s(eng, 2u);
  // Transitional sample at +2 s (< 4 s co_load_settle) is ignored
  eng.on_humidifier_power(45.0f);
  float base_w = 0.0f;
  assert(!eng.resolve_power_baseline(base_w));

  // Settled lamp-only sample at +5 s learns bucket (lamp=1, heat=0) = 62.0 W
  advance_s(eng, 3u);
  eng.on_humidifier_power(62.0f);
  assert(eng.resolve_power_baseline(base_w) && near(base_w, 62.0f));
  assert(eng.telemetry().humidifier_net_power_valid && near(eng.telemetry().humidifier_net_power_w, 0.0f));

  // Heater SSR switches ON (+151 W -> 213.0 W total)
  eng.sync_heat_conducting(true);
  advance_s(eng, 5u);
  eng.on_humidifier_power(213.0f);
  assert(eng.resolve_power_baseline(base_w) && near(base_w, 213.0f));

  // 2. Humidifiers turn ON (+19.9 W) while both lamp (62 W) and heater (151 W) are ON -> 232.9 W total
  eng.on_humidifier_state_changed(true);
  advance_s(eng, 26u);
  auto c_ok1 = eng.on_humidifier_power(232.9f);
  assert(!c_ok1.has_humidifier_cmd);
  assert(eng.telemetry().tank_status == TankStatus::OK_2_OF_2);
  assert(near(eng.telemetry().humidifier_net_power_w, 19.9f, 0.2f));

  // Mid-humidification slow_pwm switches heater OFF (232.9 W -> transitional 140 W -> settled 81.9 W)
  eng.sync_heat_conducting(false);
  advance_s(eng, 2u);
  auto c_trans = eng.on_humidifier_power(140.0f);  // ignored during 4 s settle
  assert(!c_trans.has_humidifier_cmd);
  advance_s(eng, 3u);
  auto c_ok2 = eng.on_humidifier_power(81.9f);
  assert(!c_ok2.has_humidifier_cmd);
  assert(eng.telemetry().tank_status == TankStatus::OK_2_OF_2);
  assert(near(eng.telemetry().humidifier_net_power_w, 19.9f, 0.2f));

  // 3. One tank runs dry during daytime (81.9 W -> 72.3 W -> net 10.3 W -> 1/2 Empty)
  advance_s(eng, 5u);
  eng.on_humidifier_power(72.3f);
  assert(eng.telemetry().tank_status == TankStatus::EMPTY_1_OF_2);
  assert(eng.telemetry().humidifier_empty);
  assert(!eng.telemetry().humidifier_lockout);
  assert(near(eng.telemetry().humidifier_net_power_w, 10.3f, 0.2f));

  // 4. Second tank runs dry while heater switches back ON (213 W + 1.5 W blower = 214.5 W -> net 1.5 W < 4.5 W)
  eng.sync_heat_conducting(true);
  advance_s(eng, 5u);
  auto c_e1 = eng.on_humidifier_power(214.5f);  // empty check #1
  assert(!c_e1.has_humidifier_cmd);
  assert(eng.telemetry().tank_status == TankStatus::EMPTY_2_OF_2);
  assert(!eng.telemetry().humidifier_lockout);

  advance_s(eng, 5u);
  auto c_e2 = eng.on_humidifier_power(214.5f);  // empty check #2 -> dry-run lockout!
  assert(c_e2.has_humidifier_cmd && !c_e2.humidifier_on);
  assert(eng.telemetry().humidifier_lockout);
  assert(near(eng.telemetry().humidifier_net_power_w, 1.5f, 0.2f));

  // Turning humidifier OFF resets net power telemetry to 0.0 W
  eng.on_humidifier_state_changed(false);
  assert(near(eng.telemetry().humidifier_net_power_w, 0.0f));

  // 5. Asymmetric min_on_time (30 s) + zero/lead vpd_off_offset (0.00 kPa) allows early cutoff while preserving 90 s min_off holdoff
  EngineConfig cfg_asym{};
  cfg_asym.humidifier.min_on_time_s = 30u;
  cfg_asym.humidifier.min_holdoff_s = 90u;
  cfg_asym.humidifier.vpd_on_offset_kpa = 0.08f;
  cfg_asym.humidifier.vpd_off_offset_kpa = 0.00f;

  ControlEngine asym;
  asym.init(cfg_asym);
  asym.set_auto_mode(SwitchKey::AUTO_HUMIDIFIER, true);
  asym.set_setpoint(SetpointKey::TARGET_VPD, 1.10f);

  // VPD = 1.24 kPa (> 1.18) -> turns ON
  asym.on_air_temp(24.0f);
  asym.on_air_humidity(58.4f);
  auto ca1 = asym.tick_control();
  assert(ca1.has_humidifier_cmd && ca1.humidifier_on);
  apply_basic(asym, ca1);

  // At +20 s (< 30 s min_on_time): holds ON even if VPD <= 1.10
  advance_s(asym, 20u);
  asym.on_air_humidity(64.0f);  // VPD ~ 1.07 <= 1.10
  assert(!asym.tick_control().has_humidifier_cmd);

  // At +35 s (>= 30 s min_on_time, < 90 s): cuts OFF early without waiting 90 s!
  advance_s(asym, 15u);
  auto ca_off = asym.tick_control();
  assert(ca_off.has_humidifier_cmd && !ca_off.humidifier_on);
  apply_basic(asym, ca_off);

  // At +50 s after turn-off (< 90 s min_holdoff): stays OFF even if VPD > 1.18
  advance_s(asym, 50u);
  asym.on_air_humidity(55.0f);  // VPD ~ 1.34 > 1.18
  assert(!asym.tick_control().has_humidifier_cmd);

  // At +95 s after turn-off (>= 90 s min_holdoff): turns ON again
  advance_s(asym, 45u);
  auto ca_on2 = asym.tick_control();
  assert(ca_on2.has_humidifier_cmd && ca_on2.humidifier_on);

  // 6. Nighttime load_state restores is_day_window_ = false immediately at boot
  PersistedState night_st = asym.save_state();
  night_st.day_start_hour = 7.0f;
  night_st.photoperiod_h = 16.0f;
  night_st.saved_min_of_day = 150;  // 02:30 night
  ControlEngine night_boot;
  night_boot.init(cfg_asym);
  assert(night_boot.load_state(night_st));
  assert(!night_boot.telemetry().is_day);
  ++g_tests;
}

void test_humidifier_pid_tpi_and_lockout() {
  EngineConfig cfg{};
  cfg.control_interval_s = 5u;
  cfg.humidifier.pid_mode = true;
  cfg.humidifier.kp = 1.0f;
  cfg.humidifier.ki_per_min = 0.30f;
  cfg.humidifier.kd_sec = 10.0f;
  cfg.humidifier.integral_max = 0.85f;
  cfg.humidifier.derivative_tau_s = 45u;
  cfg.humidifier.tpi_period_s = 45u;
  cfg.humidifier.min_pulse_s = 12u;
  cfg.humidifier.min_off_s = 10u;
  cfg.humidifier.settle_time_s = 8u;
  cfg.humidifier.power_ok_min_w = 15.0f;
  cfg.humidifier.power_empty_max_w = 4.5f;
  cfg.humidifier.empty_checks_for_lockout = 2u;
  cfg.fans.humidifier_assist_pct = 85;
  cfg.fans.humidifier_overrun_s = 6u;

  ControlEngine eng;
  eng.init(cfg);
  eng.set_auto_mode(SwitchKey::AUTO_HUMIDIFIER, true);
  eng.set_auto_mode(SwitchKey::AUTO_CIRCULATION, true);
  eng.set_auto_mode(SwitchKey::AUTO_EXHAUST, true);
  eng.set_setpoint(SetpointKey::CIRCULATION_DAY_SPEED, 0.0f);
  eng.set_setpoint(SetpointKey::EXHAUST_BASE_SPEED, 0.0f);
  eng.set_setpoint(SetpointKey::TARGET_VPD, 1.10f);

  // 1. Small positive error below min_pulse (12/45 = 26.7%): stays OFF (PFM sub-threshold)
  eng.on_air_temp(25.0f);
  eng.on_air_humidity(63.0f);  // VPD ~= 1.172 -> err = +0.072 -> duty ~7.4% (< 12s/45s)
  auto c_sub = eng.tick_control();
  assert(!c_sub.has_humidifier_cmd);
  assert(!eng.humidifier_state());
  assert(eng.telemetry().humidifier_duty_pct > 5.0f && eng.telemetry().humidifier_duty_pct < 12.0f);

  // 2. Moderate dry error (~45% duty -> ~20 s pulse in 45 s window): starts ON immediately without waiting for wrap
  advance_s(eng, 15u);
  eng.on_air_temp(25.0f);
  eng.on_air_humidity(51.5f);  // VPD ~= 1.536 -> err = +0.436 -> duty ~45% (~20 s ON / 25 s OFF)
  auto c_on = eng.tick_control();
  assert(c_on.has_humidifier_cmd && c_on.humidifier_on);
  apply_basic(eng, c_on);
  assert(eng.humidifier_state());
  float duty1 = eng.telemetry().humidifier_duty_pct;
  assert(duty1 > 35.0f && duty1 < 60.0f);

  // Settled PZEM check at +10 s (>= 8 s settle_time) inside the TPI pulse classifies 2/2 OK
  advance_s(eng, 10u);
  assert(eng.humidifier_state());
  auto p_ok = eng.on_humidifier_power(19.6f);
  assert(!p_ok.has_humidifier_cmd);
  assert(eng.format_humidifier_tanks() == "2/2 OK");

  // Advance past pulse end (+15 s -> 25 s into 45 s window): TPI turns humidifier OFF automatically via tick_1s()
  advance_s(eng, 15u);
  assert(!eng.humidifier_state());

  // While PID demand is active (humid_tpi_on_s_ > 0), exhaust dehumidification does NOT fight during OFF phase
  auto c_mid = eng.tick_control();
  apply_basic(eng, c_mid);
  assert(!c_mid.has_exhaust_fan_cmd);

  // Completing the 45 s window starts the next TPI pulse automatically
  advance_s(eng, 21u);
  assert(eng.humidifier_state());

  // 3. Changing TARGET_VPD setpoint does NOT cause derivative kick (derivative is on measurement only)
  apply_basic(eng, eng.tick_control());
  float duty_before_sp = eng.telemetry().humidifier_duty_pct;
  advance_s(eng, 5u);
  eng.set_setpoint(SetpointKey::TARGET_VPD, 1.20f);  // ΔSP = +0.10 -> ΔP = -10%, ΔI = +0.84%, ΔD = 0
  auto c_sp = eng.tick_control();
  apply_basic(eng, c_sp);
  float duty_after_sp = eng.telemetry().humidifier_duty_pct;
  assert(duty_before_sp - duty_after_sp > 8.0f && duty_before_sp - duty_after_sp < 11.0f);

  // 4. Anti-windup & unilateral [0, integral_max] clamp: sustained humid air decays integral cleanly to 0.0
  for (int i = 0; i < 30; ++i) {
    advance_s(eng, 5u);
    eng.on_air_temp(25.0f);
    eng.on_air_humidity(75.0f);  // VPD ~= 0.79 < 1.20
    apply_basic(eng, eng.tick_control());
  }
  assert(near(eng.humidifier_integral(), 0.0f));
  assert(near(eng.telemetry().humidifier_duty_pct, 0.0f));
  assert(!eng.humidifier_state());

  // 5. Dry-tank lockout inside PID+TPI resets integral and duty to 0% and shuts off SSR immediately
  advance_s(eng, 15u);
  eng.on_air_temp(25.0f);
  eng.on_air_humidity(42.0f);  // VPD ~= 1.84 -> high duty
  apply_basic(eng, eng.tick_control());
  assert(eng.humidifier_state());
  advance_s(eng, 9u);
  assert(!eng.on_humidifier_power(1.2f).has_humidifier_cmd);  // empty check #1
  advance_s(eng, 5u);
  auto p_lock = eng.on_humidifier_power(1.1f);                // empty check #2 -> lockout
  assert(p_lock.has_humidifier_cmd && !p_lock.humidifier_on);
  apply_basic(eng, p_lock);
  assert(eng.telemetry().humidifier_lockout);
  assert(near(eng.humidifier_integral(), 0.0f));
  assert(near(eng.telemetry().humidifier_duty_pct, 0.0f));

  // Stays OFF across subsequent 1s and control ticks until cleared
  advance_s(eng, 60u);
  assert(!eng.humidifier_state());
  ++g_tests;
}

void test_universal_multi_sensor_pools() {
  EngineConfig cfg{};
  cfg.control_interval_s = 5u;
  cfg.watering.boot_stabilize_s = 10u;
  cfg.watering.ble_stale_timeout_s = 1800u;
  cfg.watering.ble_fault_timeout_s = 2700u;
  cfg.watering.min_valid_moisture_pct = 5.0f;

  ControlEngine eng;
  eng.init(cfg);
  eng.set_configured_soil_probes(3u);
  eng.set_configured_air_temp_sensors(4u);
  eng.set_configured_air_humidity_sensors(3u);
  eng.set_configured_external_temp_sensors(3u);
  eng.set_configured_illuminance_sensors(3u);
  eng.set_configured_humidifier_power_sensors(3u);
  eng.set_auto_mode(SwitchKey::AUTO_WATERING, true);
  eng.set_auto_mode(SwitchKey::AUTO_HEATING, true);
  eng.set_auto_mode(SwitchKey::AUTO_PHOTOPERIOD, false);
  eng.set_setpoint(SetpointKey::START_MOISTURE, 30.0f);
  eng.set_setpoint(SetpointKey::TARGET_MOISTURE, 45.0f);
  eng.set_setpoint(SetpointKey::DAY_TARGET_TEMP, 25.0f);

  advance_s(eng, 15u);

  // 1. Soil moisture with 3 probes: probe #2 in air pocket (2.0% < 5.0% rejected) -> mean of remaining 2 (48, 53) = 50.5%
  eng.on_soil_moisture(0u, 48.0f);
  eng.on_soil_moisture(1u, 53.0f);
  eng.on_soil_moisture(2u, 2.0f);
  auto t1 = eng.telemetry();
  assert(t1.soil_moisture_valid);
  assert(t1.active_soil_probes == 2u);
  assert(t1.configured_soil_probes == 3u);
  assert(near(t1.soil_moisture_pct, 50.5f));
  assert(eng.format_watering_status().find("50.5% [2/3]") != std::string::npos);

  // 2. When probe #2 reads 12% (>= 5% valid outlier), 3-probe median(12, 48, 53) = 48.0% (no false watering!)
  eng.on_soil_moisture(2u, 12.0f);
  auto t2 = eng.telemetry();
  assert(t2.active_soil_probes == 3u);
  assert(near(t2.soil_moisture_pct, 48.0f));
  assert(!eng.tick_control().set_pump_on);

  // 3. Arbitrary N > 8 probes (e.g. 11 probes) works dynamically without fixed array limit
  for (size_t i = 3u; i < 11u; ++i) {
    eng.on_soil_moisture(i, 40.0f + static_cast<float>(i));
  }
  auto t11 = eng.telemetry();
  assert(t11.active_soil_probes == 11u);
  assert(t11.configured_soil_probes == 11u);

  // 4. Air temp (4 sensors -> trimmed mean of middle 2), Air RH (3 sensors -> median), External temp (3 -> median)
  eng.on_air_temp(0u, 19.0f);   // low outlier
  eng.on_air_temp(1u, 23.0f);
  eng.on_air_temp(2u, 24.0f);
  eng.on_air_temp(3u, 38.0f);   // high outlier
  eng.on_air_humidity(0u, 65.0f);
  eng.on_air_humidity(1u, 70.0f);
  eng.on_air_humidity(2u, 99.0f);  // outlier
  eng.on_external_temp(0u, -30.0f);
  eng.on_external_temp(1u, 15.0f);
  eng.on_external_temp(2u, 16.0f);
  eng.on_illuminance(0u, 80.0f);    // shaded by leaf
  eng.on_illuminance(1u, 6200.0f);
  eng.on_illuminance(2u, 9100.0f);

  auto c_multi = eng.tick_control();
  apply_basic(eng, c_multi);
  auto tm = eng.telemetry();
  assert(tm.air_temperature_valid && near(tm.air_temperature_c, 23.5f));  // (23 + 24) / 2
  assert(tm.air_humidity_valid && near(tm.air_humidity_pct, 70.0f));      // median(65, 70, 99)
  assert(tm.external_temperature_valid && near(tm.external_temperature_c, 15.0f));
  assert(tm.illuminance_valid && near(tm.illuminance_lux, 6200.0f));
  assert(tm.is_day);  // 6200 lx >= 500 lx fallback

  // 5. Stale degradation: advance 2000s (> 1800s ble_stale_timeout), refresh only 1 moisture probe -> seamlessly falls back to N=1
  advance_s(eng, 2000u);
  eng.on_soil_moisture(1u, 26.0f);  // below 30% start
  eng.on_air_temp(0u, 23.5f);
  eng.on_air_humidity(0u, 70.0f);
  auto t_deg = eng.telemetry();
  assert(t_deg.active_soil_probes == 1u);
  assert(near(t_deg.soil_moisture_pct, 26.0f));
  assert(!t_deg.fault_lockout);
  auto c_water = eng.tick_control();
  assert(c_water.set_pump_on);  // single fresh probe at 26% < 30% triggers pulse
  ++g_tests;
}

}  // namespace

int main() {
  test_profiles_and_custom_switch();
  test_heating_tpi_integral_and_feedforward();
  test_anti_windup_saturation();
  test_humidifier_vpd_and_pzem_lockout();
  test_photoperiod_clock_and_fans();
  test_watering_guards_and_lockout();
  test_persistence_roundtrip_and_invalid_header();
  test_configurable_watering_defaults_and_60s_pulse();
  test_humidifier_blower_assist_and_overrun();
  test_shared_meter_power_baseline_subtraction();
  test_humidifier_pid_tpi_and_lockout();
  test_universal_multi_sensor_pools();
  std::printf("PASS: %d/12 control_engine test groups passed.\n", g_tests);
  return 0;
}
