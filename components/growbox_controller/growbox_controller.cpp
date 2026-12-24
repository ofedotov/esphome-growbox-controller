#include "growbox_controller.h"

#include <cmath>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome {
namespace growbox_controller {

static const char *const TAG = "growbox_controller";
static constexpr uint32_t kPeriodicSaveIntervalMs = 15u * 60u * 1000u;

void GrowBoxNumber::control(float value) {
  if (parent_ != nullptr) {
    parent_->handle_number_control(key_, value);
  }
}

void GrowBoxSwitch::write_state(bool state) {
  if (parent_ != nullptr) {
    parent_->handle_switch_write(key_, state);
  }
}

void GrowBoxSelect::control(const std::string &value) {
  if (parent_ != nullptr) {
    parent_->handle_profile_select(value);
  }
}

void GrowBoxButton::press_action() {
  if (parent_ != nullptr) {
    parent_->handle_button_press(key_);
  }
}

void GrowBoxController::add_profile(const std::string &name, float photoperiod_h, float temp_day_c,
                                    float temp_night_c, float target_vpd_kpa, float circ_day_pct,
                                    float circ_night_pct, float exhaust_base_pct, float moisture_start_pct,
                                    float moisture_target_pct) {
  growbox::ProfilePreset p{};
  p.name = name;
  p.photoperiod_h = photoperiod_h;
  p.temp_day_c = temp_day_c;
  p.temp_night_c = temp_night_c;
  p.target_vpd_kpa = target_vpd_kpa;
  p.circ_day_pct = circ_day_pct;
  p.circ_night_pct = circ_night_pct;
  p.exhaust_base_pct = exhaust_base_pct;
  p.moisture_start_pct = moisture_start_pct;
  p.moisture_target_pct = moisture_target_pct;
  config_.profiles.push_back(p);
}

void GrowBoxController::register_number(GrowBoxNumber *n) {
  if (n == nullptr) return;
  n->set_parent(this);
  size_t idx = static_cast<size_t>(n->key());
  if (idx < static_cast<size_t>(growbox::SetpointKey::COUNT)) {
    numbers_[idx] = n;
  }
}

void GrowBoxController::register_switch(GrowBoxSwitch *sw) {
  if (sw == nullptr) return;
  sw->set_parent(this);
  size_t idx = static_cast<size_t>(sw->key());
  if (idx < static_cast<size_t>(growbox::SwitchKey::COUNT)) {
    switches_[idx] = sw;
  }
}

void GrowBoxController::register_button(GrowBoxButton *btn) {
  if (btn == nullptr) return;
  btn->set_parent(this);
}

void GrowBoxController::setup() {
  engine_.init(config_);

  pref_ = global_preferences->make_preference<growbox::PersistedState>(fnv1_hash("growbox_ctrl_v1"));
  growbox::PersistedState loaded{};
  if (pref_.load(&loaded)) {
    if (engine_.load_state(loaded)) {
      ESP_LOGI(TAG, "Restored persisted state (profile=%s, daily=%.0f mL, total=%.0f mL)",
               engine_.current_profile_name().c_str(), loaded.daily_pumped_ml, loaded.total_pumped_ml);
    } else {
      ESP_LOGW(TAG, "Persisted state header mismatch; using defaults");
    }
  }

  // Safe boot outputs
  if (pump_switch_ != nullptr) pump_switch_->turn_off();
  if (heat_output_ != nullptr) heat_output_->set_level(0.0f);
  if (humidifier_switch_ != nullptr) humidifier_switch_->turn_off();
  if (status_led_ != nullptr) status_led_->turn_off();

  // Seed hardware state mirrors
  last_pump_hw_state_ = (pump_switch_ != nullptr) ? pump_switch_->state : false;
  last_humid_hw_state_ = (humidifier_switch_ != nullptr) ? humidifier_switch_->state : false;
  engine_.sync_lamp_state((lamp_switch_ != nullptr) ? lamp_switch_->state : false);
  if (circ_fan_ != nullptr) engine_.sync_circ_fan_state(circ_fan_->state, circ_fan_->speed);
  if (exhaust_fan_ != nullptr) engine_.sync_exhaust_fan_state(exhaust_fan_->state, exhaust_fan_->speed);

  // Subscribe to universal multi-sensor pools (identical callback pattern for any N sensors on any line)
  engine_.set_configured_soil_probes(soil_moisture_sensors_.size());
  for (size_t i = 0u; i < soil_moisture_sensors_.size(); ++i) {
    if (soil_moisture_sensors_[i] != nullptr) {
      soil_moisture_sensors_[i]->add_on_state_callback([this, i](float v) {
        engine_.on_soil_moisture(i, v);
        persist_if_needed();
        publish_telemetry(false);
      });
    }
  }
  engine_.set_configured_soil_temp_sensors(soil_temperature_sensors_.size());
  for (size_t i = 0u; i < soil_temperature_sensors_.size(); ++i) {
    if (soil_temperature_sensors_[i] != nullptr) {
      soil_temperature_sensors_[i]->add_on_state_callback([this, i](float v) {
        engine_.on_soil_temp(i, v);
        publish_telemetry(false);
      });
    }
  }
  engine_.set_configured_illuminance_sensors(illuminance_sensors_.size());
  for (size_t i = 0u; i < illuminance_sensors_.size(); ++i) {
    if (illuminance_sensors_[i] != nullptr) {
      illuminance_sensors_[i]->add_on_state_callback([this, i](float v) {
        engine_.on_illuminance(i, v);
        publish_telemetry(false);
      });
    }
  }
  engine_.set_configured_air_temp_sensors(air_temperature_sensors_.size());
  for (size_t i = 0u; i < air_temperature_sensors_.size(); ++i) {
    if (air_temperature_sensors_[i] != nullptr) {
      air_temperature_sensors_[i]->add_on_state_callback([this, i](float v) {
        engine_.on_air_temp(i, v);
        publish_telemetry(false);
      });
    }
  }
  engine_.set_configured_air_humidity_sensors(air_humidity_sensors_.size());
  for (size_t i = 0u; i < air_humidity_sensors_.size(); ++i) {
    if (air_humidity_sensors_[i] != nullptr) {
      air_humidity_sensors_[i]->add_on_state_callback([this, i](float v) {
        engine_.on_air_humidity(i, v);
        publish_telemetry(false);
      });
    }
  }
  engine_.set_configured_external_temp_sensors(external_temperature_sensors_.size());
  for (size_t i = 0u; i < external_temperature_sensors_.size(); ++i) {
    if (external_temperature_sensors_[i] != nullptr) {
      external_temperature_sensors_[i]->add_on_state_callback([this, i](float v) {
        engine_.on_external_temp(i, v);
        publish_telemetry(false);
      });
    }
  }
  engine_.set_configured_humidifier_power_sensors(humidifier_power_sensors_.size());
  for (size_t i = 0u; i < humidifier_power_sensors_.size(); ++i) {
    if (humidifier_power_sensors_[i] != nullptr) {
      humidifier_power_sensors_[i]->add_on_state_callback([this, i](float v) {
        auto cmds = engine_.on_humidifier_power(i, v);
        apply_commands(cmds);
        persist_if_needed();
        publish_telemetry(false);
      });
    }
  }

  uint32_t now_ms = millis();
  last_1s_ms_ = now_ms;
  last_control_ms_ = now_ms;
  last_periodic_save_ms_ = now_ms;

  sync_entities();
  publish_telemetry(true);
}

void GrowBoxController::loop() {
  // Mirror external pump / humidifier state changes (e.g. manual toggle via UI or HASS)
  if (pump_switch_ != nullptr && pump_switch_->state != last_pump_hw_state_) {
    last_pump_hw_state_ = pump_switch_->state;
    engine_.on_pump_state_changed(last_pump_hw_state_);
    if (status_led_ != nullptr) {
      if (last_pump_hw_state_) status_led_->turn_on();
      else status_led_->turn_off();
    }
    publish_telemetry(false);
    persist_if_needed();
  }
  if (lamp_switch_ != nullptr) {
    engine_.sync_lamp_state(lamp_switch_->state);
  }
  if (circ_fan_ != nullptr) {
    engine_.sync_circ_fan_state(circ_fan_->state, circ_fan_->speed);
  }
  if (exhaust_fan_ != nullptr) {
    engine_.sync_exhaust_fan_state(exhaust_fan_->state, exhaust_fan_->speed);
  }
  if (humidifier_switch_ != nullptr && humidifier_switch_->state != last_humid_hw_state_) {
    last_humid_hw_state_ = humidifier_switch_->state;
    auto cmds = engine_.on_humidifier_state_changed(last_humid_hw_state_);
    apply_commands(cmds);
    publish_telemetry(false);
  }

  uint32_t now_ms = millis();
  if ((now_ms - last_1s_ms_) >= 1000u) {
    last_1s_ms_ += 1000u;
    if ((now_ms - last_1s_ms_) >= 5000u) {
      last_1s_ms_ = now_ms;
    }
    auto cmds = engine_.tick_1s();
    apply_commands(cmds);
  }

  uint32_t ctrl_ms = config_.control_interval_s * 1000u;
  if (ctrl_ms == 0u) ctrl_ms = 15000u;
  if ((now_ms - last_control_ms_) >= ctrl_ms) {
    last_control_ms_ = now_ms;
    auto cmds = engine_.tick_control(read_time());
    apply_commands(cmds);
    publish_telemetry(false);
    persist_if_needed();
  }
}

void GrowBoxController::dump_config() {
  ESP_LOGCONFIG(TAG, "GrowBox Controller:");
  ESP_LOGCONFIG(TAG, "  Control Interval: %us", static_cast<unsigned>(config_.control_interval_s));
  ESP_LOGCONFIG(TAG, "  Heating: coef_int=%.3f coef_ext=%.3f ki_per_min=%.4f integral_max=%.2f overheat=%.1f/%.1f C",
                config_.heating.coef_int, config_.heating.coef_ext, config_.heating.ki_per_min,
                config_.heating.integral_max, config_.heating.overheat_trip_c, config_.heating.overheat_resume_c);
  if (config_.humidifier.pid_mode) {
    ESP_LOGCONFIG(TAG,
                  "  Humidifier (PID+TPI): kp=%.2f ki_per_min=%.3f kd_sec=%.1f tau=%us period=%us min_pulse=%us "
                  "min_off=%us settle=%us empty_checks=%u",
                  config_.humidifier.kp, config_.humidifier.ki_per_min, config_.humidifier.kd_sec,
                  static_cast<unsigned>(config_.humidifier.derivative_tau_s),
                  static_cast<unsigned>(config_.humidifier.tpi_period_s),
                  static_cast<unsigned>(config_.humidifier.min_pulse_s),
                  static_cast<unsigned>(config_.humidifier.min_off_s),
                  static_cast<unsigned>(config_.humidifier.settle_time_s),
                  static_cast<unsigned>(config_.humidifier.empty_checks_for_lockout));
  } else {
    ESP_LOGCONFIG(TAG, "  Humidifier (Hysteresis): vpd_on=+%.2f vpd_off=-%.2f holdoff=%us settle=%us empty_checks=%u",
                  config_.humidifier.vpd_on_offset_kpa, config_.humidifier.vpd_off_offset_kpa,
                  static_cast<unsigned>(config_.humidifier.min_holdoff_s),
                  static_cast<unsigned>(config_.humidifier.settle_time_s),
                  static_cast<unsigned>(config_.humidifier.empty_checks_for_lockout));
  }
  ESP_LOGCONFIG(TAG, "  Profiles: %u configured (Active: %s)", static_cast<unsigned>(config_.profiles.size()),
                engine_.current_profile_name().c_str());
}

void GrowBoxController::handle_number_control(growbox::SetpointKey key, float value) {
  engine_.set_setpoint(key, value);
  sync_entities();
  publish_telemetry(false);
  persist_if_needed();
}

void GrowBoxController::handle_switch_write(growbox::SwitchKey key, bool state) {
  engine_.set_auto_mode(key, state);
  size_t idx = static_cast<size_t>(key);
  if (idx < static_cast<size_t>(growbox::SwitchKey::COUNT) && switches_[idx] != nullptr) {
    switches_[idx]->publish_state(state);
  }
  if (key == growbox::SwitchKey::AUTO_HEATING && !state && heat_output_ != nullptr) {
    heat_output_->set_level(0.0f);
  }
  if (key == growbox::SwitchKey::AUTO_HUMIDIFIER && !state && config_.humidifier.pid_mode &&
      humidifier_switch_ != nullptr && humidifier_switch_->state) {
    humidifier_switch_->turn_off();
  }
  publish_telemetry(false);
  persist_if_needed();
}

void GrowBoxController::handle_profile_select(const std::string &value) {
  if (engine_.select_profile(value)) {
    sync_entities();
    publish_telemetry(false);
    persist_if_needed();
  }
}

void GrowBoxController::handle_button_press(growbox::ButtonKey key) {
  auto cmds = engine_.handle_button(key);
  apply_commands(cmds);
  publish_telemetry(true);
  persist_if_needed();
}

void GrowBoxController::apply_commands(const growbox::ActuatorCommands &cmds) {
  if (cmds.set_pump_off && pump_switch_ != nullptr) {
    pump_switch_->turn_off();
  } else if (cmds.set_pump_on && pump_switch_ != nullptr) {
    pump_switch_->turn_on();
  }

  if (cmds.has_lamp_cmd && lamp_switch_ != nullptr) {
    if (cmds.lamp_on) lamp_switch_->turn_on();
    else lamp_switch_->turn_off();
    engine_.sync_lamp_state(cmds.lamp_on);
  }

  if (cmds.has_heat_cmd && heat_output_ != nullptr) {
    heat_output_->set_level(cmds.heat_duty);
    if (cmds.heat_duty <= 0.0f) {
      engine_.sync_heat_conducting(false);
    }
  }

  if (cmds.has_humidifier_cmd && humidifier_switch_ != nullptr) {
    if (cmds.humidifier_on) humidifier_switch_->turn_on();
    else humidifier_switch_->turn_off();
  }

  if (cmds.has_circ_fan_cmd && circ_fan_ != nullptr) {
    if (cmds.circ_fan_pct <= 0) {
      if (circ_fan_->state) circ_fan_->turn_off().perform();
    } else if (!circ_fan_->state || circ_fan_->speed != cmds.circ_fan_pct) {
      auto call = circ_fan_->turn_on();
      call.set_speed(cmds.circ_fan_pct);
      call.perform();
    }
    engine_.sync_circ_fan_state(cmds.circ_fan_pct > 0, cmds.circ_fan_pct);
  }

  if (cmds.has_exhaust_fan_cmd && exhaust_fan_ != nullptr) {
    if (cmds.exhaust_fan_pct <= 0) {
      if (exhaust_fan_->state) exhaust_fan_->turn_off().perform();
    } else if (!exhaust_fan_->state || exhaust_fan_->speed != cmds.exhaust_fan_pct) {
      auto call = exhaust_fan_->turn_on();
      call.set_speed(cmds.exhaust_fan_pct);
      call.perform();
    }
    engine_.sync_exhaust_fan_state(cmds.exhaust_fan_pct > 0, cmds.exhaust_fan_pct);
  }
}

void GrowBoxController::sync_entities() {
  for (size_t i = 0; i < static_cast<size_t>(growbox::SetpointKey::COUNT); ++i) {
    if (numbers_[i] != nullptr) {
      numbers_[i]->publish_state(engine_.get_setpoint(static_cast<growbox::SetpointKey>(i)));
    }
  }
  for (size_t i = 0; i < static_cast<size_t>(growbox::SwitchKey::COUNT); ++i) {
    if (switches_[i] != nullptr) {
      switches_[i]->publish_state(engine_.get_auto_mode(static_cast<growbox::SwitchKey>(i)));
    }
  }
  if (sel_profile_ != nullptr) {
    sel_profile_->publish_state(engine_.current_profile_name());
  }
}

void GrowBoxController::publish_telemetry(bool force) {
  auto t = engine_.telemetry();

  if (sensor_air_vpd_ != nullptr) {
    sensor_air_vpd_->publish_state(t.air_vpd_valid ? t.air_vpd_kpa : NAN);
  }
  if (sensor_heat_duty_ != nullptr) {
    sensor_heat_duty_->publish_state(t.heat_duty_pct);
  }
  if (sensor_humidifier_duty_ != nullptr) {
    sensor_humidifier_duty_->publish_state(t.humidifier_duty_pct);
  }
  if (sensor_daily_pumped_ != nullptr) {
    sensor_daily_pumped_->publish_state(t.daily_pumped_ml);
  }
  if (sensor_total_pumped_ != nullptr) {
    sensor_total_pumped_->publish_state(t.total_pumped_ml);
  }
  if (sensor_soak_remaining_ != nullptr) {
    sensor_soak_remaining_->publish_state(t.soak_remaining_min);
  }
  if (sensor_effective_soil_moisture_ != nullptr) {
    sensor_effective_soil_moisture_->publish_state(t.soil_moisture_valid ? t.soil_moisture_pct : NAN);
  }
  if (sensor_effective_soil_temp_ != nullptr) {
    sensor_effective_soil_temp_->publish_state(t.soil_temperature_valid ? t.soil_temperature_c : NAN);
  }
  if (sensor_effective_illuminance_ != nullptr) {
    sensor_effective_illuminance_->publish_state(t.illuminance_valid ? t.illuminance_lux : NAN);
  }
  if (sensor_effective_air_temp_ != nullptr) {
    sensor_effective_air_temp_->publish_state(t.air_temperature_valid ? t.air_temperature_c : NAN);
  }
  if (sensor_effective_air_rh_ != nullptr) {
    sensor_effective_air_rh_->publish_state(t.air_humidity_valid ? t.air_humidity_pct : NAN);
  }
  if (sensor_effective_ext_temp_ != nullptr) {
    sensor_effective_ext_temp_->publish_state(t.external_temperature_valid ? t.external_temperature_c : NAN);
  }
  if (sensor_soil_signal_age_ != nullptr) {
    sensor_soil_signal_age_->publish_state(t.soil_signal_age_valid ? t.soil_signal_age_min : NAN);
  }
  if (sensor_external_temp_age_ != nullptr) {
    sensor_external_temp_age_->publish_state(t.external_temp_age_valid ? t.external_temp_age_min : NAN);
  }
  if (sensor_target_temperature_ != nullptr) {
    sensor_target_temperature_->publish_state(t.target_temperature_c);
  }
  if (sensor_humidifier_net_power_ != nullptr && t.humidifier_net_power_valid) {
    sensor_humidifier_net_power_->publish_state(t.humidifier_net_power_w);
  }

  if (bin_fault_lockout_ != nullptr) bin_fault_lockout_->publish_state(t.fault_lockout);
  if (bin_watering_lockout_ != nullptr) bin_watering_lockout_->publish_state(t.watering_lockout);
  if (bin_humidifier_lockout_ != nullptr) bin_humidifier_lockout_->publish_state(t.humidifier_lockout);
  if (bin_humidifier_empty_ != nullptr) bin_humidifier_empty_->publish_state(t.humidifier_empty);
  if (bin_is_day_ != nullptr) bin_is_day_->publish_state(t.is_day);
  if (bin_overheat_active_ != nullptr) bin_overheat_active_->publish_state(t.overheat_active);
  if (bin_external_temp_active_ != nullptr) bin_external_temp_active_->publish_state(t.external_temp_active);

  if (txt_watering_status_ != nullptr) {
    std::string status = engine_.format_watering_status();
    if (force || status != last_watering_status_) {
      last_watering_status_ = status;
      txt_watering_status_->publish_state(status);
    }
  }
  if (txt_humidifier_tanks_ != nullptr) {
    std::string tanks = engine_.format_humidifier_tanks();
    if (force || tanks != last_humid_tanks_) {
      last_humid_tanks_ = tanks;
      txt_humidifier_tanks_->publish_state(tanks);
    }
  }
}

void GrowBoxController::persist_if_needed() {
  uint32_t now_ms = millis();
  if (engine_.consume_dirty_immediate()) {
    engine_.consume_dirty_periodic();
    auto s = engine_.save_state();
    pref_.save(&s);
    last_periodic_save_ms_ = now_ms;
    return;
  }
  if ((now_ms - last_periodic_save_ms_) >= kPeriodicSaveIntervalMs && engine_.consume_dirty_periodic()) {
    auto s = engine_.save_state();
    pref_.save(&s);
    last_periodic_save_ms_ = now_ms;
  }
}

growbox::TimeSample GrowBoxController::read_time() const {
  growbox::TimeSample sample{};
  if (time_ == nullptr) return sample;
  auto now = time_->now();
  if (!now.is_valid()) return sample;
  sample.valid = true;
  sample.hour = now.hour;
  sample.minute = now.minute;
  sample.year = now.year;
  sample.month = now.month;
  sample.day = now.day_of_month;
  return sample;
}

}  // namespace growbox_controller
}  // namespace esphome
