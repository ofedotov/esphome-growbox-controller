#include <cassert>
#include <cmath>
#include <cstdio>

#include "growbox_controller.h"

using namespace esphome;
using namespace esphome::growbox_controller;

int main() {
  // 1. Minimal partial config (all pointers null except heat output + auto_heating)
  {
    g_mock_prefs_instance.blob_.clear();
    g_mock_millis = 0u;
    GrowBoxController minimal;
    output::FloatOutput heat;
    GrowBoxSwitch sw_heat;
    sw_heat.set_key(growbox::SwitchKey::AUTO_HEATING);
    minimal.set_heat_output(&heat);
    minimal.register_switch(&sw_heat);
    minimal.setup();
    assert(minimal.engine().current_profile_name() == "Custom");
    minimal.dump_config();
    sw_heat.turn_on();
    g_mock_millis = 16000u;
    minimal.loop();
    assert(std::fabs(heat.level) < 1e-5f);
  }

  // 2. Full 6-channel adapter integration & NVS persistence test
  {
    g_mock_prefs_instance.blob_.clear();
    g_mock_millis = 0u;
    GrowBoxController ctrl;

    sensor::Sensor s_moist, s_moist2, s_moist3, s_soil_t, s_air_t, s_air_t2, s_air_rh, s_ext_t, s_pwr;
    time::RealTimeClock rtc;
    rtc.fake_now = {true, 2026, 12, 22, 10, 0};

    switch_::Switch sw_pump, sw_lamp, sw_humid;
    output::FloatOutput out_heat;
    output::BinaryOutput out_led;
    fan::Fan f_circ, f_exh;

    sensor::Sensor o_vpd, o_duty, o_hduty, o_daily, o_total, o_soak, o_eff_m, o_eff_at, o_sage, o_eage, o_target, o_hnet;
    binary_sensor::BinarySensor b_fault, b_wlock, b_hlock, b_hempty, b_day, b_oh, b_ext;
    text_sensor::TextSensor t_status, t_tanks;

    GrowBoxSelect sel_prof;
    GrowBoxSwitch sw_auto_heat, sw_auto_humid, sw_auto_light, sw_auto_circ, sw_auto_exh, sw_auto_water;
    sw_auto_heat.set_key(growbox::SwitchKey::AUTO_HEATING);
    sw_auto_humid.set_key(growbox::SwitchKey::AUTO_HUMIDIFIER);
    sw_auto_light.set_key(growbox::SwitchKey::AUTO_PHOTOPERIOD);
    sw_auto_circ.set_key(growbox::SwitchKey::AUTO_CIRCULATION);
    sw_auto_exh.set_key(growbox::SwitchKey::AUTO_EXHAUST);
    sw_auto_water.set_key(growbox::SwitchKey::AUTO_WATERING);

    GrowBoxNumber num_day_t;
    num_day_t.set_key(growbox::SetpointKey::DAY_TARGET_TEMP);
    GrowBoxButton btn_clear, btn_pulse;
    btn_clear.set_key(growbox::ButtonKey::CLEAR_LOCKOUT);
    btn_pulse.set_key(growbox::ButtonKey::MANUAL_PULSE);

    ctrl.add_soil_moisture_sensor(&s_moist);
    ctrl.add_soil_moisture_sensor(&s_moist2);
    ctrl.add_soil_moisture_sensor(&s_moist3);
    ctrl.set_soil_temperature_sensor(&s_soil_t);
    ctrl.add_air_temperature_sensor(&s_air_t);
    ctrl.add_air_temperature_sensor(&s_air_t2);
    ctrl.set_air_humidity_sensor(&s_air_rh);
    ctrl.set_external_temperature_sensor(&s_ext_t);
    ctrl.set_humidifier_power_sensor(&s_pwr);
    ctrl.set_time(&rtc);

    ctrl.set_pump_switch(&sw_pump);
    ctrl.set_lamp_switch(&sw_lamp);
    ctrl.set_humidifier_switch(&sw_humid);
    ctrl.set_heat_output(&out_heat);
    ctrl.set_circulation_fan(&f_circ);
    ctrl.set_exhaust_fan(&f_exh);
    ctrl.set_status_led(&out_led);

    ctrl.set_air_vpd_sensor(&o_vpd);
    ctrl.set_heat_duty_sensor(&o_duty);
    ctrl.set_humidifier_duty_sensor(&o_hduty);
    ctrl.set_daily_pumped_sensor(&o_daily);
    ctrl.set_total_pumped_sensor(&o_total);
    ctrl.set_soak_remaining_sensor(&o_soak);
    ctrl.set_effective_soil_moisture_sensor(&o_eff_m);
    ctrl.set_effective_air_temperature_sensor(&o_eff_at);
    ctrl.set_soil_signal_age_sensor(&o_sage);
    ctrl.set_external_temp_age_sensor(&o_eage);
    ctrl.set_target_temperature_sensor(&o_target);
    ctrl.set_humidifier_net_power_sensor(&o_hnet);
    ctrl.set_humid_power_baseline_subtraction(true);
    ctrl.set_humid_co_load_settle_s(4u);
    ctrl.set_humid_min_on_time_s(30u);

    ctrl.set_fault_lockout_binary_sensor(&b_fault);
    ctrl.set_watering_lockout_binary_sensor(&b_wlock);
    ctrl.set_humidifier_lockout_binary_sensor(&b_hlock);
    ctrl.set_humidifier_empty_binary_sensor(&b_hempty);
    ctrl.set_is_day_binary_sensor(&b_day);
    ctrl.set_overheat_active_binary_sensor(&b_oh);
    ctrl.set_external_temp_active_binary_sensor(&b_ext);

    ctrl.set_watering_status_text_sensor(&t_status);
    ctrl.set_humidifier_tanks_text_sensor(&t_tanks);

    ctrl.set_profile_select(&sel_prof);
    ctrl.register_switch(&sw_auto_heat);
    ctrl.register_switch(&sw_auto_humid);
    ctrl.register_switch(&sw_auto_light);
    ctrl.register_switch(&sw_auto_circ);
    ctrl.register_switch(&sw_auto_exh);
    ctrl.register_switch(&sw_auto_water);
    ctrl.register_number(&num_day_t);
    ctrl.register_button(&btn_clear);
    ctrl.register_button(&btn_pulse);

    ctrl.add_profile("Preset A", 16.0f, 23.5f, 20.0f, 0.95f, 50.0f, 30.0f, 0.0f, 30.0f, 44.0f);
    ctrl.add_profile("Preset B", 16.0f, 23.0f, 19.0f, 1.10f, 65.0f, 35.0f, 15.0f, 28.0f, 44.0f);
    ctrl.set_default_profile("Preset A");

    ctrl.setup();
    assert(sel_prof.state == "Preset A");
    sel_prof.call_control("Preset B");
    assert(std::fabs(num_day_t.state - 23.0f) < 1e-3f);

    sw_auto_heat.turn_on();
    sw_auto_humid.turn_on();
    sw_auto_light.turn_on();
    sw_auto_circ.turn_on();
    sw_auto_exh.turn_on();
    sw_auto_water.turn_on();

    s_soil_t.publish_state(21.0f);
    s_air_t.publish_state(24.0f);
    s_air_t2.publish_state(25.0f);
    s_air_rh.publish_state(45.0f);
    s_ext_t.publish_state(10.0f);
    s_moist.publish_state(35.0f);
    s_moist2.publish_state(2.0f);   // in-air outlier (< 5%) rejected
    s_moist3.publish_state(41.0f);
    assert(std::fabs(o_eff_m.state - 38.0f) < 1e-3f);
    assert(std::fabs(o_eff_at.state - 24.5f) < 1e-3f);

    g_mock_millis = 15000u;
    ctrl.loop();
    assert(sw_lamp.state);
    assert(sw_humid.state);
    assert(out_heat.level > 0.5f);
    assert(f_circ.state && f_circ.speed == 65);
    assert(b_ext.state);
    assert(b_day.state);
    assert(t_tanks.state == "2/2 OK");
    ctrl.notify_heat_conducting(true);

    // Pump button & 4 s watchdog shutdown via loop()
    btn_pulse.press();
    assert(sw_pump.state);
    ctrl.loop();  // latch pump ON + LED ON
    assert(out_led.state);
    for (int i = 1; i <= 4; ++i) {
      g_mock_millis += 1000u;
      ctrl.loop();
    }
    assert(!sw_pump.state);
    ctrl.loop();
    assert(!out_led.state);

    // Reboot & confirm persisted profile + auto flags restore
    GrowBoxController rebooted;
    GrowBoxSelect sel2;
    GrowBoxSwitch sw_heat2;
    sw_heat2.set_key(growbox::SwitchKey::AUTO_HEATING);
    rebooted.add_profile("Preset A", 16.0f, 23.5f, 20.0f, 0.95f, 50.0f, 30.0f, 0.0f, 30.0f, 44.0f);
    rebooted.add_profile("Preset B", 16.0f, 23.0f, 19.0f, 1.10f, 65.0f, 35.0f, 15.0f, 28.0f, 44.0f);
    rebooted.set_default_profile("Preset A");
    rebooted.set_profile_select(&sel2);
    rebooted.register_switch(&sw_heat2);
    rebooted.setup();
    assert(sel2.state == "Preset B");
    assert(sw_heat2.state);
  }

  std::printf("PASS: adapter compile, nullptr-safety, and NVS persistence tests passed.\n");
  return 0;
}
