#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace growbox {

constexpr uint32_t kPersistedStateMagic = 0x47425835u;  // "GBX5"
constexpr uint16_t kPersistedStateVersion = 2u;

class SensorPool {
 public:
  struct Sample {
    float value{0.0f};
    uint32_t last_sec{0u};
    bool has_value{false};
  };

  struct Resolution {
    bool has_any_seen{false};
    bool has_any_fresh{false};
    bool has_valid{false};
    float effective_value{0.0f};
    uint32_t freshest_age_s{0u};
    uint32_t min_seen_age_s{0u};
    size_t valid_count{0u};
    size_t fresh_count{0u};
    size_t seen_count{0u};
    size_t configured_count{0u};
  };

  void clear();
  void set_configured_count(size_t count);
  size_t configured_count() const { return samples_.size(); }
  void update(size_t index, float value, uint32_t now_sec);
  Resolution resolve(uint32_t now_sec, uint32_t stale_timeout_s, float min_valid, float max_valid) const;

 private:
  std::vector<Sample> samples_{};
};

enum class TankStatus : uint8_t {
  OK_2_OF_2 = 0,
  EMPTY_1_OF_2 = 1,
  EMPTY_2_OF_2 = 2,
};

enum class SetpointKey : uint8_t {
  DAY_START_HOUR = 0,
  PHOTOPERIOD_HOURS,
  DAY_TARGET_TEMP,
  NIGHT_TARGET_TEMP,
  TARGET_VPD,
  CIRCULATION_DAY_SPEED,
  CIRCULATION_NIGHT_SPEED,
  EXHAUST_BASE_SPEED,
  START_MOISTURE,
  TARGET_MOISTURE,
  PULSE_DURATION,
  SOAK_COOLDOWN,
  MAX_DAILY_CAP,
  PUMP_FLOW_RATE,
  COUNT,
};

enum class SwitchKey : uint8_t {
  AUTO_PHOTOPERIOD = 0,
  AUTO_HEATING,
  AUTO_HUMIDIFIER,
  AUTO_CIRCULATION,
  AUTO_EXHAUST,
  AUTO_WATERING,
  DAYTIME_ONLY_WATERING,
  COUNT,
};

enum class ButtonKey : uint8_t {
  MANUAL_PULSE = 0,
  EMERGENCY_STOP,
  CLEAR_LOCKOUT,
  PRIME_TUBING,
  RESET_DAILY_VOLUME,
  COUNT,
};

struct ProfilePreset {
  std::string name;
  float photoperiod_h{12.0f};
  float temp_day_c{22.0f};
  float temp_night_c{18.0f};
  float target_vpd_kpa{1.00f};
  float circ_day_pct{50.0f};
  float circ_night_pct{30.0f};
  float exhaust_base_pct{0.0f};
  float moisture_start_pct{30.0f};
  float moisture_target_pct{45.0f};
};

struct HeatingConfig {
  float coef_int{0.30f};
  float coef_ext{0.02f};
  float ki_per_min{0.015f};
  float integral_max{0.35f};
  float overheat_trip_c{35.0f};
  float overheat_resume_c{34.0f};
  uint32_t soil_temp_stale_s{1500u};
  uint32_t external_temp_stale_s{2700u};  // 45 min
  uint32_t air_temp_stale_s{300u};
};

struct HumidifierConfig {
  bool pid_mode{false};
  float vpd_on_offset_kpa{0.08f};
  float vpd_off_offset_kpa{0.07f};
  uint32_t min_holdoff_s{90u};
  uint32_t min_on_time_s{0u};  // 0 = use min_holdoff_s for both ON and OFF
  float kp{0.85f};
  float ki_per_min{0.25f};
  float kd_sec{10.0f};
  float integral_max{0.85f};
  uint32_t derivative_tau_s{45u};
  uint32_t tpi_period_s{45u};
  uint32_t min_pulse_s{10u};
  uint32_t min_off_s{10u};
  uint32_t settle_time_s{25u};
  float power_ok_min_w{15.0f};
  float power_empty_max_w{4.5f};
  uint8_t empty_checks_for_lockout{2u};
  bool power_baseline_subtraction{false};
  uint32_t co_load_settle_s{4u};
};

struct WateringConfig {
  uint32_t boot_stabilize_s{90u};
  uint32_t ble_stale_timeout_s{1800u};   // 30 min pause
  uint32_t ble_fault_timeout_s{2700u};   // 45 min fault flag
  float min_valid_moisture_pct{5.0f};
  float min_rise_pct{2.0f};
  uint8_t max_unresponsive_pulses{3u};
  float emergency_moisture_pct{18.0f};
  uint32_t max_pulse_duration_s{60u};
  uint32_t prime_duration_s{10u};
  float min_deadband_pct{3.0f};
  float default_pulse_duration_s{4.0f};
  float default_soak_cooldown_min{45.0f};
  float default_max_daily_ml{600.0f};
  float default_pump_flow_rate_ml_s{25.0f};
};

struct FanConfig {
  float thermal_trigger_offset_c{1.5f};
  float thermal_ramp_span_c{3.0f};
  float dehum_trigger_offset_kpa{0.25f};
  float dehum_ramp_span_kpa{0.35f};
  int min_ramp_pct{25};
  int humidifier_assist_pct{0};
  uint32_t humidifier_overrun_s{15u};
};

struct EngineConfig {
  uint32_t control_interval_s{15u};
  HeatingConfig heating{};
  HumidifierConfig humidifier{};
  WateringConfig watering{};
  FanConfig fans{};
  std::vector<ProfilePreset> profiles{};
  std::string default_profile{};
};

// Plain-old-data layout suitable for ESPHome NVS preferences persistence.
struct PersistedState {
  uint32_t magic{kPersistedStateMagic};
  uint16_t version{kPersistedStateVersion};
  uint16_t reserved{0u};

  // Profile & tunable setpoints
  uint8_t profile_index{0u};  // 0 = "Custom", 1..N = user-configured presets
  uint8_t auto_flags{0x40u};  // bit per SwitchKey; default daytime_only_watering ON (bit 6)
  uint8_t tank_status{0u};    // TankStatus
  uint8_t flags{0u};          // bit0=in_watering_cycle, bit1=watering_lockout, bit2=humidifier_lockout, bit3=overheat_active

  int32_t saved_min_of_day{720};
  int32_t unresponsive_pulses{0};

  float day_start_hour{7.0f};
  float photoperiod_h{12.0f};
  float temp_day_c{22.0f};
  float temp_night_c{18.0f};
  float target_vpd_kpa{1.00f};
  float circ_day_pct{50.0f};
  float circ_night_pct{30.0f};
  float exhaust_base_pct{0.0f};
  float moisture_start_pct{30.0f};
  float moisture_target_pct{45.0f};
  float pulse_duration_s{4.0f};
  float soak_cooldown_min{45.0f};
  float max_daily_ml{600.0f};
  float pump_flow_rate_ml_s{25.0f};

  float cycle_baseline_moisture{100.0f};
  float daily_pumped_ml{0.0f};
  float total_pumped_ml{0.0f};
};

struct TimeSample {
  bool valid{false};
  int hour{0};
  int minute{0};
  int year{0};
  int month{0};
  int day{0};
};

struct ActuatorCommands {
  bool set_pump_on{false};
  bool set_pump_off{false};
  bool has_lamp_cmd{false};
  bool lamp_on{false};
  bool has_heat_cmd{false};
  float heat_duty{0.0f};  // 0.0 .. 1.0
  bool has_humidifier_cmd{false};
  bool humidifier_on{false};
  bool has_circ_fan_cmd{false};
  int circ_fan_pct{0};
  bool has_exhaust_fan_cmd{false};
  int exhaust_fan_pct{0};
};

struct TelemetrySnapshot {
  float air_vpd_kpa{0.0f};
  bool air_vpd_valid{false};
  float heat_duty_pct{0.0f};
  float humidifier_duty_pct{0.0f};
  float target_temperature_c{0.0f};
  float daily_pumped_ml{0.0f};
  float total_pumped_ml{0.0f};
  float soak_remaining_min{0.0f};
  float soil_moisture_pct{0.0f};
  bool soil_moisture_valid{false};
  size_t active_soil_probes{0u};
  size_t configured_soil_probes{0u};
  float soil_temperature_c{0.0f};
  bool soil_temperature_valid{false};
  float illuminance_lux{0.0f};
  bool illuminance_valid{false};
  float air_temperature_c{0.0f};
  bool air_temperature_valid{false};
  float air_humidity_pct{0.0f};
  bool air_humidity_valid{false};
  float external_temperature_c{0.0f};
  bool external_temperature_valid{false};
  float soil_signal_age_min{0.0f};
  bool soil_signal_age_valid{false};
  float external_temp_age_min{0.0f};
  bool external_temp_age_valid{false};
  float humidifier_net_power_w{0.0f};
  bool humidifier_net_power_valid{false};

  bool fault_lockout{false};
  bool watering_lockout{false};
  bool humidifier_lockout{false};
  bool humidifier_empty{false};
  bool is_day{true};
  bool overheat_active{false};
  bool external_temp_active{false};

  TankStatus tank_status{TankStatus::OK_2_OF_2};
  uint8_t profile_index{0u};
  std::string profile_name{"Custom"};
};

class ControlEngine {
 public:
  ControlEngine() = default;

  void init(const EngineConfig &config = EngineConfig{});

  bool load_state(const PersistedState &state);
  PersistedState save_state() const;

  bool consume_dirty_immediate();
  bool consume_dirty_periodic();

  // Clock / periodic ticks
  ActuatorCommands tick_1s();
  ActuatorCommands tick_control(const TimeSample &time_now = TimeSample{});

  // Sensor pool configuration & updates (arbitrary N sensors per control line)
  void set_configured_soil_probes(size_t count) { soil_moisture_pool_.set_configured_count(count); }
  void set_configured_soil_temp_sensors(size_t count) { soil_temp_pool_.set_configured_count(count); }
  void set_configured_illuminance_sensors(size_t count) { illuminance_pool_.set_configured_count(count); }
  void set_configured_air_temp_sensors(size_t count) { air_temp_pool_.set_configured_count(count); }
  void set_configured_air_humidity_sensors(size_t count) { air_rh_pool_.set_configured_count(count); }
  void set_configured_external_temp_sensors(size_t count) { external_temp_pool_.set_configured_count(count); }
  void set_configured_humidifier_power_sensors(size_t count) { humidifier_power_pool_.set_configured_count(count); }

  void on_soil_moisture(float pct) { on_soil_moisture(0u, pct); }
  void on_soil_moisture(size_t probe_index, float pct);
  void on_soil_temp(float temp_c) { on_soil_temp(0u, temp_c); }
  void on_soil_temp(size_t probe_index, float temp_c);
  void on_illuminance(float lux) { on_illuminance(0u, lux); }
  void on_illuminance(size_t probe_index, float lux);
  void on_air_temp(float temp_c) { on_air_temp(0u, temp_c); }
  void on_air_temp(size_t probe_index, float temp_c);
  void on_air_humidity(float rh_pct) { on_air_humidity(0u, rh_pct); }
  void on_air_humidity(size_t probe_index, float rh_pct);
  void on_external_temp(float temp_c) { on_external_temp(0u, temp_c); }
  void on_external_temp(size_t probe_index, float temp_c);
  ActuatorCommands on_humidifier_power(float watts) { return on_humidifier_power(0u, watts); }
  ActuatorCommands on_humidifier_power(size_t probe_index, float watts);

  // Actuator feedback (actual hardware state transitions)
  void on_pump_state_changed(bool on);
  ActuatorCommands on_humidifier_state_changed(bool on);
  void sync_lamp_state(bool on);
  void sync_heat_conducting(bool conducting);
  void sync_circ_fan_state(bool on, int speed_pct) {
    circ_fan_on_ = on;
    circ_fan_pct_ = speed_pct;
  }
  void sync_exhaust_fan_state(bool on, int speed_pct) {
    exhaust_fan_on_ = on;
    exhaust_fan_pct_ = speed_pct;
  }

  // Operator controls
  bool select_profile(const std::string &name);
  void set_setpoint(SetpointKey key, float value);
  float get_setpoint(SetpointKey key) const;
  void set_auto_mode(SwitchKey key, bool enabled);
  bool get_auto_mode(SwitchKey key) const;
  ActuatorCommands handle_button(ButtonKey key);

  ActuatorCommands trigger_timed_pulse(int duration_s, bool priming);
  ActuatorCommands emergency_stop();
  void clear_lockouts();
  void reset_daily_volume();
  void on_midnight();

  // Profile metadata helpers
  std::vector<std::string> profile_options() const;
  std::string current_profile_name() const;

  // Inspection / telemetry
  TelemetrySnapshot telemetry() const;
  std::string format_watering_status() const;
  std::string format_humidifier_tanks() const;

  uint32_t mono_sec() const { return mono_sec_; }
  float heat_integral() const { return heat_integral_; }
  float humidifier_integral() const { return humid_integral_; }
  float humidifier_duty_pct() const {
    return config_.humidifier.pid_mode ? current_humid_duty_pct_ : (humidifier_state_ ? 100.0f : 0.0f);
  }
  bool pump_state() const { return pump_state_; }
  bool humidifier_state() const { return humidifier_state_; }
  bool lamp_state() const { return lamp_state_; }
  bool heat_conducting() const { return heat_conducting_; }
  bool resolve_power_baseline(float &out_baseline_w) const;

  static float compute_vpd_kpa(float temp_c, float rh_pct);

 private:
  SensorPool::Resolution resolve_soil_moisture() const;
  SensorPool::Resolution resolve_soil_temp() const;
  SensorPool::Resolution resolve_illuminance() const;
  SensorPool::Resolution resolve_air_temp() const;
  SensorPool::Resolution resolve_air_humidity() const;
  SensorPool::Resolution resolve_external_temp() const;
  SensorPool::Resolution resolve_humidifier_power() const;
  ActuatorCommands evaluate_humidifier_power(float watts);
  void apply_preset_values(const ProfilePreset &preset);
  bool matches_preset(const ProfilePreset &preset) const;
  void maybe_switch_to_custom();
  void set_auto_flag(SwitchKey key, bool enabled);
  bool has_auto_flag(SwitchKey key) const;
  bool is_ble_moisture_stale_fault() const;
  bool is_external_temp_fresh() const;
  bool is_soil_temp_fresh() const;
  bool is_air_temp_fresh() const;
  bool is_air_hum_fresh() const;
  float effective_target_temp(bool day_win) const;
  int base_circulation_pct() const;
  bool is_humidifier_assist_active(bool humid_eff_on) const;
  uint8_t power_bucket_index() const;
  bool is_co_load_settled() const;
  bool resolve_day_window(const TimeSample &time_now);
  void update_heating(bool day_win, ActuatorCommands &cmds);
  void update_humidifier(float vpd_kpa, bool vpd_valid, ActuatorCommands &cmds);
  void evaluate_humidifier_tpi(ActuatorCommands &cmds);
  void update_fans(bool day_win, bool temp_fresh, float curr_temp, float target_temp, float vpd_kpa, bool vpd_valid,
                   ActuatorCommands &cmds);
  void update_watering(bool day_win, ActuatorCommands &cmds);
  void mark_dirty_immediate() { dirty_immediate_ = true; }
  void mark_dirty_periodic() { dirty_periodic_ = true; }

  EngineConfig config_{};
  PersistedState state_{};

  uint32_t mono_sec_{0u};
  uint32_t quota_window_start_sec_{0u};
  uint32_t clock_anchor_sec_{0u};
  uint32_t last_clock_save_sec_{0u};

  // Universal multi-sensor pools (identical validity + statistical median selection on every line)
  SensorPool soil_moisture_pool_{};
  SensorPool soil_temp_pool_{};
  SensorPool illuminance_pool_{};
  SensorPool air_temp_pool_{};
  SensorPool air_rh_pool_{};
  SensorPool external_temp_pool_{};
  SensorPool humidifier_power_pool_{};

  // Pump runtime state
  bool pump_state_{false};
  uint32_t pulse_started_sec_{0u};
  uint32_t pump_off_at_sec_{0u};
  uint32_t last_pulse_end_sec_{0u};
  bool has_soak_timer_{false};
  bool is_priming_run_{false};

  // Heating runtime state
  float heat_integral_{0.0f};
  float current_heat_duty_pct_{0.0f};
  bool overheat_active_{false};
  bool last_ext_temp_active_{false};

  // Humidifier runtime state
  bool humidifier_state_{false};
  uint32_t humid_on_since_sec_{0u};
  uint32_t last_humid_toggle_sec_{0u};
  bool has_humid_toggle_{false};
  uint8_t consecutive_empty_checks_{0u};
  uint32_t last_empty_check_sec_{0u};
  bool has_empty_check_{false};
  uint32_t humid_overrun_until_sec_{0u};
  bool has_humid_overrun_{false};
  float humid_integral_{0.0f};
  float current_humid_duty_pct_{0.0f};
  float humid_dvpd_filt_{0.0f};
  float prev_humid_vpd_{0.0f};
  uint32_t last_humid_pid_sec_{0u};
  bool has_prev_humid_vpd_{false};
  uint32_t humid_tpi_on_s_{0u};
  uint32_t humid_tpi_anchor_sec_{0u};

  // Lamp / heat / fan mirrored states & shared-meter baseline buckets
  bool lamp_state_{false};
  bool heat_conducting_{false};
  uint32_t last_co_load_change_sec_{0u};
  bool has_co_load_change_{false};
  float power_baseline_w_[4]{0.0f, 0.0f, 0.0f, 0.0f};
  bool has_power_baseline_[4]{false, false, false, false};
  float humidifier_net_power_w_{0.0f};
  bool has_humidifier_net_power_{false};
  bool circ_fan_on_{false};
  int circ_fan_pct_{0};
  bool exhaust_fan_on_{false};
  int exhaust_fan_pct_{0};

  // Day/night & midnight tracking
  bool is_day_window_{true};
  int last_sntp_day_key_{-1};

  // Persistence dirty flags
  bool dirty_immediate_{false};
  bool dirty_periodic_{false};
};

}  // namespace growbox
