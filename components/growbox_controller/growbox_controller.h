#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/button/button.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/number/number.h"
#include "esphome/components/output/binary_output.h"
#include "esphome/components/output/float_output.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/time/real_time_clock.h"

#include "control_engine.h"

namespace esphome {
namespace growbox_controller {

class GrowBoxController;

class GrowBoxNumber : public number::Number {
 public:
  void set_parent(GrowBoxController *parent) { parent_ = parent; }
  void set_key(growbox::SetpointKey key) { key_ = key; }
  growbox::SetpointKey key() const { return key_; }

 protected:
  void control(float value) override;

  GrowBoxController *parent_{nullptr};
  growbox::SetpointKey key_{growbox::SetpointKey::DAY_START_HOUR};
};

class GrowBoxSwitch : public switch_::Switch {
 public:
  void set_parent(GrowBoxController *parent) { parent_ = parent; }
  void set_key(growbox::SwitchKey key) { key_ = key; }
  growbox::SwitchKey key() const { return key_; }

 protected:
  void write_state(bool state) override;

  GrowBoxController *parent_{nullptr};
  growbox::SwitchKey key_{growbox::SwitchKey::AUTO_PHOTOPERIOD};
};

class GrowBoxSelect : public select::Select {
 public:
  void set_parent(GrowBoxController *parent) { parent_ = parent; }

 protected:
  void control(const std::string &value) override;

  GrowBoxController *parent_{nullptr};
};

class GrowBoxButton : public button::Button {
 public:
  void set_parent(GrowBoxController *parent) { parent_ = parent; }
  void set_key(growbox::ButtonKey key) { key_ = key; }

 protected:
  void press_action() override;

  GrowBoxController *parent_{nullptr};
  growbox::ButtonKey key_{growbox::ButtonKey::MANUAL_PULSE};
};

class GrowBoxController : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  // Config setters
  void set_control_interval_s(uint32_t s) { config_.control_interval_s = s; }

  // Heating config setters
  void set_heat_coef_int(float v) { config_.heating.coef_int = v; }
  void set_heat_coef_ext(float v) { config_.heating.coef_ext = v; }
  void set_heat_ki_per_min(float v) { config_.heating.ki_per_min = v; }
  void set_heat_integral_max(float v) { config_.heating.integral_max = v; }
  void set_heat_overheat_trip(float v) { config_.heating.overheat_trip_c = v; }
  void set_heat_overheat_resume(float v) { config_.heating.overheat_resume_c = v; }
  void set_heat_soil_temp_stale_s(uint32_t s) { config_.heating.soil_temp_stale_s = s; }
  void set_heat_ext_temp_stale_s(uint32_t s) { config_.heating.external_temp_stale_s = s; }
  void set_heat_air_temp_stale_s(uint32_t s) { config_.heating.air_temp_stale_s = s; }

  // Humidifier config setters
  void set_humid_pid_mode(bool v) { config_.humidifier.pid_mode = v; }
  void set_humid_vpd_on_offset(float v) { config_.humidifier.vpd_on_offset_kpa = v; }
  void set_humid_vpd_off_offset(float v) { config_.humidifier.vpd_off_offset_kpa = v; }
  void set_humid_min_holdoff_s(uint32_t s) { config_.humidifier.min_holdoff_s = s; }
  void set_humid_min_on_time_s(uint32_t s) { config_.humidifier.min_on_time_s = s; }
  void set_humid_kp(float v) { config_.humidifier.kp = v; }
  void set_humid_ki_per_min(float v) { config_.humidifier.ki_per_min = v; }
  void set_humid_kd_sec(float v) { config_.humidifier.kd_sec = v; }
  void set_humid_integral_max(float v) { config_.humidifier.integral_max = v; }
  void set_humid_derivative_tau_s(uint32_t s) { config_.humidifier.derivative_tau_s = s; }
  void set_humid_tpi_period_s(uint32_t s) { config_.humidifier.tpi_period_s = s; }
  void set_humid_min_pulse_s(uint32_t s) { config_.humidifier.min_pulse_s = s; }
  void set_humid_min_off_s(uint32_t s) { config_.humidifier.min_off_s = s; }
  void set_humid_settle_time_s(uint32_t s) { config_.humidifier.settle_time_s = s; }
  void set_humid_power_ok_min(float v) { config_.humidifier.power_ok_min_w = v; }
  void set_humid_power_empty_max(float v) { config_.humidifier.power_empty_max_w = v; }
  void set_humid_empty_checks_for_lockout(uint8_t n) { config_.humidifier.empty_checks_for_lockout = n; }
  void set_humid_power_baseline_subtraction(bool v) { config_.humidifier.power_baseline_subtraction = v; }
  void set_humid_co_load_settle_s(uint32_t s) { config_.humidifier.co_load_settle_s = s; }

  // Watering config setters
  void set_water_boot_stabilize_s(uint32_t s) { config_.watering.boot_stabilize_s = s; }
  void set_water_ble_stale_timeout_s(uint32_t s) { config_.watering.ble_stale_timeout_s = s; }
  void set_water_ble_fault_timeout_s(uint32_t s) { config_.watering.ble_fault_timeout_s = s; }
  void set_water_min_valid_moisture(float v) { config_.watering.min_valid_moisture_pct = v; }
  void set_water_min_rise_pct(float v) { config_.watering.min_rise_pct = v; }
  void set_water_max_unresponsive_pulses(uint8_t n) { config_.watering.max_unresponsive_pulses = n; }
  void set_water_emergency_moisture(float v) { config_.watering.emergency_moisture_pct = v; }
  void set_water_default_pulse_duration(float v) { config_.watering.default_pulse_duration_s = v; }
  void set_water_default_soak_cooldown(float v) { config_.watering.default_soak_cooldown_min = v; }
  void set_water_default_max_daily_cap(float v) { config_.watering.default_max_daily_ml = v; }
  void set_water_default_pump_flow_rate(float v) { config_.watering.default_pump_flow_rate_ml_s = v; }

  // Fan config setters
  void set_fan_thermal_trigger_offset(float v) { config_.fans.thermal_trigger_offset_c = v; }
  void set_fan_thermal_ramp_span(float v) { config_.fans.thermal_ramp_span_c = v; }
  void set_fan_dehum_trigger_offset(float v) { config_.fans.dehum_trigger_offset_kpa = v; }
  void set_fan_dehum_ramp_span(float v) { config_.fans.dehum_ramp_span_kpa = v; }
  void set_fan_min_ramp_pct(int v) { config_.fans.min_ramp_pct = v; }
  void set_fan_humidifier_assist_pct(int v) { config_.fans.humidifier_assist_pct = v; }
  void set_fan_humidifier_overrun_s(uint32_t s) { config_.fans.humidifier_overrun_s = s; }

  // Profile preset registration
  void add_profile(const std::string &name, float photoperiod_h, float temp_day_c, float temp_night_c,
                   float target_vpd_kpa, float circ_day_pct, float circ_night_pct, float exhaust_base_pct,
                   float moisture_start_pct, float moisture_target_pct);
  void set_default_profile(const std::string &name) { config_.default_profile = name; }

  // Optional input sensor pools (any number of sensors per control line) & time source
  void set_soil_moisture_sensor(sensor::Sensor *s) {
    soil_moisture_sensors_.clear();
    add_soil_moisture_sensor(s);
  }
  void add_soil_moisture_sensor(sensor::Sensor *s) {
    if (s != nullptr) soil_moisture_sensors_.push_back(s);
  }
  void set_soil_temperature_sensor(sensor::Sensor *s) {
    soil_temperature_sensors_.clear();
    add_soil_temperature_sensor(s);
  }
  void add_soil_temperature_sensor(sensor::Sensor *s) {
    if (s != nullptr) soil_temperature_sensors_.push_back(s);
  }
  void set_illuminance_sensor(sensor::Sensor *s) {
    illuminance_sensors_.clear();
    add_illuminance_sensor(s);
  }
  void add_illuminance_sensor(sensor::Sensor *s) {
    if (s != nullptr) illuminance_sensors_.push_back(s);
  }
  void set_air_temperature_sensor(sensor::Sensor *s) {
    air_temperature_sensors_.clear();
    add_air_temperature_sensor(s);
  }
  void add_air_temperature_sensor(sensor::Sensor *s) {
    if (s != nullptr) air_temperature_sensors_.push_back(s);
  }
  void set_air_humidity_sensor(sensor::Sensor *s) {
    air_humidity_sensors_.clear();
    add_air_humidity_sensor(s);
  }
  void add_air_humidity_sensor(sensor::Sensor *s) {
    if (s != nullptr) air_humidity_sensors_.push_back(s);
  }
  void set_external_temperature_sensor(sensor::Sensor *s) {
    external_temperature_sensors_.clear();
    add_external_temperature_sensor(s);
  }
  void add_external_temperature_sensor(sensor::Sensor *s) {
    if (s != nullptr) external_temperature_sensors_.push_back(s);
  }
  void set_humidifier_power_sensor(sensor::Sensor *s) {
    humidifier_power_sensors_.clear();
    add_humidifier_power_sensor(s);
  }
  void add_humidifier_power_sensor(sensor::Sensor *s) {
    if (s != nullptr) humidifier_power_sensors_.push_back(s);
  }
  void set_time(time::RealTimeClock *t) { time_ = t; }

  // Optional actuators
  void set_pump_switch(switch_::Switch *sw) { pump_switch_ = sw; }
  void set_lamp_switch(switch_::Switch *sw) { lamp_switch_ = sw; }
  void set_humidifier_switch(switch_::Switch *sw) { humidifier_switch_ = sw; }
  void set_heat_output(output::FloatOutput *out) { heat_output_ = out; }
  void set_circulation_fan(fan::Fan *f) { circ_fan_ = f; }
  void set_exhaust_fan(fan::Fan *f) { exhaust_fan_ = f; }
  void set_status_led(output::BinaryOutput *led) { status_led_ = led; }

  // Optional published sensors
  void set_air_vpd_sensor(sensor::Sensor *s) { sensor_air_vpd_ = s; }
  void set_heat_duty_sensor(sensor::Sensor *s) { sensor_heat_duty_ = s; }
  void set_humidifier_duty_sensor(sensor::Sensor *s) { sensor_humidifier_duty_ = s; }
  void set_daily_pumped_sensor(sensor::Sensor *s) { sensor_daily_pumped_ = s; }
  void set_total_pumped_sensor(sensor::Sensor *s) { sensor_total_pumped_ = s; }
  void set_soak_remaining_sensor(sensor::Sensor *s) { sensor_soak_remaining_ = s; }
  void set_effective_soil_moisture_sensor(sensor::Sensor *s) { sensor_effective_soil_moisture_ = s; }
  void set_effective_soil_temperature_sensor(sensor::Sensor *s) { sensor_effective_soil_temp_ = s; }
  void set_effective_illuminance_sensor(sensor::Sensor *s) { sensor_effective_illuminance_ = s; }
  void set_effective_air_temperature_sensor(sensor::Sensor *s) { sensor_effective_air_temp_ = s; }
  void set_effective_air_humidity_sensor(sensor::Sensor *s) { sensor_effective_air_rh_ = s; }
  void set_effective_external_temperature_sensor(sensor::Sensor *s) { sensor_effective_ext_temp_ = s; }
  void set_soil_signal_age_sensor(sensor::Sensor *s) { sensor_soil_signal_age_ = s; }
  void set_external_temp_age_sensor(sensor::Sensor *s) { sensor_external_temp_age_ = s; }
  void set_target_temperature_sensor(sensor::Sensor *s) { sensor_target_temperature_ = s; }
  void set_humidifier_net_power_sensor(sensor::Sensor *s) { sensor_humidifier_net_power_ = s; }

  // Optional published binary sensors
  void set_fault_lockout_binary_sensor(binary_sensor::BinarySensor *b) { bin_fault_lockout_ = b; }
  void set_watering_lockout_binary_sensor(binary_sensor::BinarySensor *b) { bin_watering_lockout_ = b; }
  void set_humidifier_lockout_binary_sensor(binary_sensor::BinarySensor *b) { bin_humidifier_lockout_ = b; }
  void set_humidifier_empty_binary_sensor(binary_sensor::BinarySensor *b) { bin_humidifier_empty_ = b; }
  void set_is_day_binary_sensor(binary_sensor::BinarySensor *b) { bin_is_day_ = b; }
  void set_overheat_active_binary_sensor(binary_sensor::BinarySensor *b) { bin_overheat_active_ = b; }
  void set_external_temp_active_binary_sensor(binary_sensor::BinarySensor *b) { bin_external_temp_active_ = b; }

  // Optional published text sensors
  void set_watering_status_text_sensor(text_sensor::TextSensor *t) { txt_watering_status_ = t; }
  void set_humidifier_tanks_text_sensor(text_sensor::TextSensor *t) { txt_humidifier_tanks_ = t; }

  // Optional control entities
  void register_number(GrowBoxNumber *n);
  void register_switch(GrowBoxSwitch *sw);
  void set_profile_select(GrowBoxSelect *sel) {
    sel_profile_ = sel;
    if (sel_profile_ != nullptr) sel_profile_->set_parent(this);
  }
  void register_button(GrowBoxButton *btn);

  // Handlers invoked by sub-platform entities
  void handle_number_control(growbox::SetpointKey key, float value);
  void handle_switch_write(growbox::SwitchKey key, bool state);
  void handle_profile_select(const std::string &value);
  void handle_button_press(growbox::ButtonKey key);
  void notify_heat_conducting(bool conducting) { engine_.sync_heat_conducting(conducting); }

  const growbox::ControlEngine &engine() const { return engine_; }

 protected:
  void apply_commands(const growbox::ActuatorCommands &cmds);
  void sync_entities();
  void publish_telemetry(bool force);
  void persist_if_needed();
  growbox::TimeSample read_time() const;

  growbox::EngineConfig config_{};
  growbox::ControlEngine engine_{};
  ESPPreferenceObject pref_{};

  uint32_t last_1s_ms_{0u};
  uint32_t last_control_ms_{0u};
  uint32_t last_periodic_save_ms_{0u};
  bool last_pump_hw_state_{false};
  bool last_humid_hw_state_{false};

  std::string last_watering_status_{};
  std::string last_humid_tanks_{};

  // Input sensor pools & clock
  std::vector<sensor::Sensor *> soil_moisture_sensors_{};
  std::vector<sensor::Sensor *> soil_temperature_sensors_{};
  std::vector<sensor::Sensor *> illuminance_sensors_{};
  std::vector<sensor::Sensor *> air_temperature_sensors_{};
  std::vector<sensor::Sensor *> air_humidity_sensors_{};
  std::vector<sensor::Sensor *> external_temperature_sensors_{};
  std::vector<sensor::Sensor *> humidifier_power_sensors_{};
  time::RealTimeClock *time_{nullptr};

  // Actuators
  switch_::Switch *pump_switch_{nullptr};
  switch_::Switch *lamp_switch_{nullptr};
  switch_::Switch *humidifier_switch_{nullptr};
  output::FloatOutput *heat_output_{nullptr};
  fan::Fan *circ_fan_{nullptr};
  fan::Fan *exhaust_fan_{nullptr};
  output::BinaryOutput *status_led_{nullptr};

  // Published sensors
  sensor::Sensor *sensor_air_vpd_{nullptr};
  sensor::Sensor *sensor_heat_duty_{nullptr};
  sensor::Sensor *sensor_humidifier_duty_{nullptr};
  sensor::Sensor *sensor_daily_pumped_{nullptr};
  sensor::Sensor *sensor_total_pumped_{nullptr};
  sensor::Sensor *sensor_soak_remaining_{nullptr};
  sensor::Sensor *sensor_effective_soil_moisture_{nullptr};
  sensor::Sensor *sensor_effective_soil_temp_{nullptr};
  sensor::Sensor *sensor_effective_illuminance_{nullptr};
  sensor::Sensor *sensor_effective_air_temp_{nullptr};
  sensor::Sensor *sensor_effective_air_rh_{nullptr};
  sensor::Sensor *sensor_effective_ext_temp_{nullptr};
  sensor::Sensor *sensor_soil_signal_age_{nullptr};
  sensor::Sensor *sensor_external_temp_age_{nullptr};
  sensor::Sensor *sensor_target_temperature_{nullptr};
  sensor::Sensor *sensor_humidifier_net_power_{nullptr};

  // Published binary sensors
  binary_sensor::BinarySensor *bin_fault_lockout_{nullptr};
  binary_sensor::BinarySensor *bin_watering_lockout_{nullptr};
  binary_sensor::BinarySensor *bin_humidifier_lockout_{nullptr};
  binary_sensor::BinarySensor *bin_humidifier_empty_{nullptr};
  binary_sensor::BinarySensor *bin_is_day_{nullptr};
  binary_sensor::BinarySensor *bin_overheat_active_{nullptr};
  binary_sensor::BinarySensor *bin_external_temp_active_{nullptr};

  // Published text sensors
  text_sensor::TextSensor *txt_watering_status_{nullptr};
  text_sensor::TextSensor *txt_humidifier_tanks_{nullptr};

  // Bound control entities
  GrowBoxNumber *numbers_[static_cast<size_t>(growbox::SetpointKey::COUNT)]{};
  GrowBoxSwitch *switches_[static_cast<size_t>(growbox::SwitchKey::COUNT)]{};
  GrowBoxSelect *sel_profile_{nullptr};
};

}  // namespace growbox_controller
}  // namespace esphome
