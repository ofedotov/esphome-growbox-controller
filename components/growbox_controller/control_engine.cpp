#include "control_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace growbox {
namespace {

constexpr uint8_t kFlagInWateringCycle = 1u << 0;
constexpr uint8_t kFlagWateringLockout = 1u << 1;
constexpr uint8_t kFlagHumidifierLockout = 1u << 2;
constexpr uint8_t kFlagOverheatActive = 1u << 3;

float clampf(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

bool approx_eq(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

float median_of_vector(std::vector<float> &vals) {
  if (vals.empty()) return NAN;
  std::sort(vals.begin(), vals.end());
  size_t n = vals.size();
  if ((n % 2u) == 1u) return vals[n / 2u];
  return 0.5f * (vals[n / 2u - 1u] + vals[n / 2u]);
}

}  // namespace

void SensorPool::clear() { samples_.clear(); }

void SensorPool::set_configured_count(size_t count) {
  if (count > samples_.size()) {
    samples_.resize(count);
  }
}

void SensorPool::update(size_t index, float value, uint32_t now_sec) {
  if (std::isnan(value)) return;
  if (index >= samples_.size()) {
    samples_.resize(index + 1u);
  }
  samples_[index].value = value;
  samples_[index].last_sec = now_sec;
  samples_[index].has_value = true;
}

SensorPool::Resolution SensorPool::resolve(uint32_t now_sec, uint32_t stale_timeout_s, float min_valid,
                                           float max_valid) const {
  Resolution out{};
  out.configured_count = samples_.size();
  std::vector<float> valid_vals;
  std::vector<float> fresh_vals;
  valid_vals.reserve(samples_.size());
  fresh_vals.reserve(samples_.size());

  uint32_t min_seen_age = UINT32_MAX;
  uint32_t min_fresh_age = UINT32_MAX;
  uint32_t min_valid_age = UINT32_MAX;

  for (const auto &s : samples_) {
    if (!s.has_value || std::isnan(s.value)) continue;
    uint32_t age_s = (now_sec >= s.last_sec) ? (now_sec - s.last_sec) : 0u;
    out.seen_count += 1u;
    if (age_s < min_seen_age) min_seen_age = age_s;

    bool is_fresh = (stale_timeout_s == 0u) || (age_s <= stale_timeout_s);
    if (is_fresh) {
      fresh_vals.push_back(s.value);
      out.fresh_count += 1u;
      if (age_s < min_fresh_age) min_fresh_age = age_s;

      if (s.value >= min_valid && s.value <= max_valid) {
        valid_vals.push_back(s.value);
        out.valid_count += 1u;
        if (age_s < min_valid_age) min_valid_age = age_s;
      }
    }
  }

  if (out.seen_count > 0u) {
    out.has_any_seen = true;
    out.min_seen_age_s = min_seen_age;
  }

  if (!valid_vals.empty()) {
    out.has_any_fresh = true;
    out.has_valid = true;
    out.effective_value = median_of_vector(valid_vals);
    out.freshest_age_s = min_valid_age;
  } else if (!fresh_vals.empty()) {
    out.has_any_fresh = true;
    out.has_valid = false;
    out.effective_value = median_of_vector(fresh_vals);
    out.freshest_age_s = min_fresh_age;
  } else if (out.seen_count > 0u) {
    out.has_any_fresh = false;
    out.has_valid = false;
    out.effective_value = NAN;
    out.freshest_age_s = min_seen_age;
  } else {
    out.effective_value = NAN;
  }
  return out;
}

void ControlEngine::init(const EngineConfig &config) {
  config_ = config;
  if (config_.control_interval_s == 0u) {
    config_.control_interval_s = 15u;
  }

  state_ = PersistedState{};
  state_.magic = kPersistedStateMagic;
  state_.version = kPersistedStateVersion;
  state_.profile_index = 0u;  // Default to "Custom" with neutral physical defaults
  float max_pulse_s = static_cast<float>(std::max<uint32_t>(1u, config_.watering.max_pulse_duration_s));
  state_.pulse_duration_s = clampf(config_.watering.default_pulse_duration_s, 1.0f, max_pulse_s);
  state_.soak_cooldown_min = clampf(config_.watering.default_soak_cooldown_min, 10.0f, 240.0f);
  state_.max_daily_ml = clampf(config_.watering.default_max_daily_ml, 100.0f, 5000.0f);
  state_.pump_flow_rate_ml_s = clampf(config_.watering.default_pump_flow_rate_ml_s, 1.0f, 60.0f);

  if (!config_.default_profile.empty() && config_.default_profile != "Custom") {
    for (size_t i = 0; i < config_.profiles.size(); ++i) {
      if (config_.profiles[i].name == config_.default_profile) {
        apply_preset_values(config_.profiles[i]);
        state_.profile_index = static_cast<uint8_t>(i + 1u);
        break;
      }
    }
  }

  mono_sec_ = 0u;
  quota_window_start_sec_ = 0u;
  clock_anchor_sec_ = 0u;
  last_clock_save_sec_ = 0u;

  soil_moisture_pool_.clear();
  soil_temp_pool_.clear();
  illuminance_pool_.clear();
  air_temp_pool_.clear();
  air_rh_pool_.clear();
  external_temp_pool_.clear();
  humidifier_power_pool_.clear();

  pump_state_ = false;
  pulse_started_sec_ = 0u;
  pump_off_at_sec_ = 0u;
  last_pulse_end_sec_ = 0u;
  has_soak_timer_ = false;
  is_priming_run_ = false;

  heat_integral_ = 0.0f;
  current_heat_duty_pct_ = 0.0f;
  overheat_active_ = false;
  last_ext_temp_active_ = false;

  humidifier_state_ = false;
  humid_on_since_sec_ = 0u;
  last_humid_toggle_sec_ = 0u;
  has_humid_toggle_ = false;
  consecutive_empty_checks_ = 0u;
  last_empty_check_sec_ = 0u;
  has_empty_check_ = false;
  humid_overrun_until_sec_ = 0u;
  has_humid_overrun_ = false;
  humid_integral_ = 0.0f;
  current_humid_duty_pct_ = 0.0f;
  humid_dvpd_filt_ = 0.0f;
  prev_humid_vpd_ = 0.0f;
  last_humid_pid_sec_ = 0u;
  has_prev_humid_vpd_ = false;
  humid_tpi_on_s_ = 0u;
  humid_tpi_anchor_sec_ = 0u;

  lamp_state_ = false;
  heat_conducting_ = false;
  last_co_load_change_sec_ = 0u;
  has_co_load_change_ = false;
  for (int i = 0; i < 4; ++i) {
    power_baseline_w_[i] = 0.0f;
    has_power_baseline_[i] = false;
  }
  humidifier_net_power_w_ = 0.0f;
  has_humidifier_net_power_ = false;
  circ_fan_on_ = false;
  circ_fan_pct_ = 0;
  exhaust_fan_on_ = false;
  exhaust_fan_pct_ = 0;

  is_day_window_ = true;
  last_sntp_day_key_ = -1;
  dirty_immediate_ = false;
  dirty_periodic_ = false;
}

bool ControlEngine::load_state(const PersistedState &state) {
  if (state.magic != kPersistedStateMagic || state.version != kPersistedStateVersion) {
    return false;
  }
  state_ = state;
  if (state_.profile_index > config_.profiles.size()) {
    state_.profile_index = 0u;
  }
  maybe_switch_to_custom();
  if (state_.tank_status > static_cast<uint8_t>(TankStatus::EMPTY_2_OF_2)) {
    state_.tank_status = static_cast<uint8_t>(TankStatus::OK_2_OF_2);
  }
  if (state_.saved_min_of_day < 0 || state_.saved_min_of_day >= 1440) {
    state_.saved_min_of_day = 720;
  }
  {
    int start_m = static_cast<int>(state_.day_start_hour * 60.0f);
    int dur_m = static_cast<int>(state_.photoperiod_h * 60.0f);
    if (dur_m >= 1440) is_day_window_ = true;
    else if (dur_m <= 0) is_day_window_ = false;
    else is_day_window_ = (((state_.saved_min_of_day - start_m + 1440) % 1440) < dur_m);
  }
  overheat_active_ = (state_.flags & kFlagOverheatActive) != 0u;
  // On reboot, resume soak cooldown guard if a watering cycle was active.
  if ((state_.flags & kFlagInWateringCycle) != 0u) {
    last_pulse_end_sec_ = mono_sec_;
    has_soak_timer_ = true;
  }
  quota_window_start_sec_ = mono_sec_;
  clock_anchor_sec_ = mono_sec_;
  last_clock_save_sec_ = mono_sec_;
  return true;
}

PersistedState ControlEngine::save_state() const {
  PersistedState out = state_;
  out.magic = kPersistedStateMagic;
  out.version = kPersistedStateVersion;
  return out;
}

bool ControlEngine::consume_dirty_immediate() {
  bool d = dirty_immediate_;
  dirty_immediate_ = false;
  return d;
}

bool ControlEngine::consume_dirty_periodic() {
  bool d = dirty_periodic_;
  dirty_periodic_ = false;
  return d;
}

float ControlEngine::compute_vpd_kpa(float temp_c, float rh_pct) {
  if (std::isnan(temp_c) || std::isnan(rh_pct)) return NAN;
  float svp = 0.61078f * std::exp((17.27f * temp_c) / (temp_c + 237.3f));
  float vpd = svp * (1.0f - (clampf(rh_pct, 0.0f, 100.0f) / 100.0f));
  return (vpd < 0.0f) ? 0.0f : vpd;
}

void ControlEngine::set_auto_flag(SwitchKey key, bool enabled) {
  uint8_t mask = static_cast<uint8_t>(1u << static_cast<uint8_t>(key));
  if (enabled) state_.auto_flags |= mask;
  else state_.auto_flags &= static_cast<uint8_t>(~mask);
}

bool ControlEngine::has_auto_flag(SwitchKey key) const {
  uint8_t mask = static_cast<uint8_t>(1u << static_cast<uint8_t>(key));
  return (state_.auto_flags & mask) != 0u;
}

void ControlEngine::apply_preset_values(const ProfilePreset &preset) {
  state_.photoperiod_h = clampf(preset.photoperiod_h, 0.0f, 24.0f);
  state_.temp_day_c = clampf(preset.temp_day_c, 5.0f, 45.0f);
  state_.temp_night_c = clampf(preset.temp_night_c, 5.0f, 45.0f);
  state_.target_vpd_kpa = clampf(preset.target_vpd_kpa, 0.10f, 3.00f);
  state_.circ_day_pct = clampf(preset.circ_day_pct, 0.0f, 100.0f);
  state_.circ_night_pct = clampf(preset.circ_night_pct, 0.0f, 100.0f);
  state_.exhaust_base_pct = clampf(preset.exhaust_base_pct, 0.0f, 100.0f);
  state_.moisture_start_pct = clampf(preset.moisture_start_pct, 5.0f, 95.0f);
  state_.moisture_target_pct = clampf(preset.moisture_target_pct, 5.0f, 95.0f);
}

bool ControlEngine::matches_preset(const ProfilePreset &preset) const {
  return approx_eq(state_.photoperiod_h, preset.photoperiod_h) &&
         approx_eq(state_.temp_day_c, preset.temp_day_c) &&
         approx_eq(state_.temp_night_c, preset.temp_night_c) &&
         approx_eq(state_.target_vpd_kpa, preset.target_vpd_kpa) &&
         approx_eq(state_.circ_day_pct, preset.circ_day_pct) &&
         approx_eq(state_.circ_night_pct, preset.circ_night_pct) &&
         approx_eq(state_.exhaust_base_pct, preset.exhaust_base_pct) &&
         approx_eq(state_.moisture_start_pct, preset.moisture_start_pct) &&
         approx_eq(state_.moisture_target_pct, preset.moisture_target_pct);
}

void ControlEngine::maybe_switch_to_custom() {
  if (state_.profile_index == 0u || state_.profile_index > config_.profiles.size()) {
    state_.profile_index = 0u;
    return;
  }
  const ProfilePreset &active = config_.profiles[state_.profile_index - 1u];
  if (!matches_preset(active)) {
    state_.profile_index = 0u;
  }
}

std::vector<std::string> ControlEngine::profile_options() const {
  std::vector<std::string> opts;
  opts.reserve(config_.profiles.size() + 1u);
  opts.emplace_back("Custom");
  for (const auto &p : config_.profiles) {
    opts.push_back(p.name);
  }
  return opts;
}

std::string ControlEngine::current_profile_name() const {
  if (state_.profile_index == 0u || state_.profile_index > config_.profiles.size()) {
    return "Custom";
  }
  return config_.profiles[state_.profile_index - 1u].name;
}

bool ControlEngine::select_profile(const std::string &name) {
  if (name == "Custom") {
    if (state_.profile_index != 0u) {
      state_.profile_index = 0u;
      mark_dirty_immediate();
    }
    return true;
  }
  for (size_t i = 0; i < config_.profiles.size(); ++i) {
    if (config_.profiles[i].name == name) {
      apply_preset_values(config_.profiles[i]);
      state_.profile_index = static_cast<uint8_t>(i + 1u);
      mark_dirty_immediate();
      return true;
    }
  }
  return false;
}

void ControlEngine::set_setpoint(SetpointKey key, float value) {
  if (std::isnan(value)) return;
  bool affects_profile = false;
  switch (key) {
    case SetpointKey::DAY_START_HOUR:
      state_.day_start_hour = clampf(value, 0.0f, 23.0f);
      break;
    case SetpointKey::PHOTOPERIOD_HOURS:
      state_.photoperiod_h = clampf(value, 0.0f, 24.0f);
      affects_profile = true;
      break;
    case SetpointKey::DAY_TARGET_TEMP:
      state_.temp_day_c = clampf(value, 5.0f, 45.0f);
      affects_profile = true;
      break;
    case SetpointKey::NIGHT_TARGET_TEMP:
      state_.temp_night_c = clampf(value, 5.0f, 45.0f);
      affects_profile = true;
      break;
    case SetpointKey::TARGET_VPD:
      state_.target_vpd_kpa = clampf(value, 0.10f, 3.00f);
      affects_profile = true;
      break;
    case SetpointKey::CIRCULATION_DAY_SPEED:
      state_.circ_day_pct = clampf(value, 0.0f, 100.0f);
      affects_profile = true;
      break;
    case SetpointKey::CIRCULATION_NIGHT_SPEED:
      state_.circ_night_pct = clampf(value, 0.0f, 100.0f);
      affects_profile = true;
      break;
    case SetpointKey::EXHAUST_BASE_SPEED:
      state_.exhaust_base_pct = clampf(value, 0.0f, 100.0f);
      affects_profile = true;
      break;
    case SetpointKey::START_MOISTURE:
      state_.moisture_start_pct = clampf(value, 5.0f, 95.0f);
      affects_profile = true;
      break;
    case SetpointKey::TARGET_MOISTURE:
      state_.moisture_target_pct = clampf(value, 5.0f, 95.0f);
      affects_profile = true;
      break;
    case SetpointKey::PULSE_DURATION:
      state_.pulse_duration_s =
          clampf(value, 1.0f, static_cast<float>(std::max<uint32_t>(1u, config_.watering.max_pulse_duration_s)));
      break;
    case SetpointKey::SOAK_COOLDOWN:
      state_.soak_cooldown_min = clampf(value, 10.0f, 240.0f);
      break;
    case SetpointKey::MAX_DAILY_CAP:
      state_.max_daily_ml = clampf(value, 100.0f, 5000.0f);
      break;
    case SetpointKey::PUMP_FLOW_RATE:
      state_.pump_flow_rate_ml_s = clampf(value, 1.0f, 60.0f);
      break;
    case SetpointKey::COUNT:
      return;
  }
  if (affects_profile) {
    maybe_switch_to_custom();
  }
  mark_dirty_immediate();
}

float ControlEngine::get_setpoint(SetpointKey key) const {
  switch (key) {
    case SetpointKey::DAY_START_HOUR:
      return state_.day_start_hour;
    case SetpointKey::PHOTOPERIOD_HOURS:
      return state_.photoperiod_h;
    case SetpointKey::DAY_TARGET_TEMP:
      return state_.temp_day_c;
    case SetpointKey::NIGHT_TARGET_TEMP:
      return state_.temp_night_c;
    case SetpointKey::TARGET_VPD:
      return state_.target_vpd_kpa;
    case SetpointKey::CIRCULATION_DAY_SPEED:
      return state_.circ_day_pct;
    case SetpointKey::CIRCULATION_NIGHT_SPEED:
      return state_.circ_night_pct;
    case SetpointKey::EXHAUST_BASE_SPEED:
      return state_.exhaust_base_pct;
    case SetpointKey::START_MOISTURE:
      return state_.moisture_start_pct;
    case SetpointKey::TARGET_MOISTURE:
      return state_.moisture_target_pct;
    case SetpointKey::PULSE_DURATION:
      return state_.pulse_duration_s;
    case SetpointKey::SOAK_COOLDOWN:
      return state_.soak_cooldown_min;
    case SetpointKey::MAX_DAILY_CAP:
      return state_.max_daily_ml;
    case SetpointKey::PUMP_FLOW_RATE:
      return state_.pump_flow_rate_ml_s;
    case SetpointKey::COUNT:
      return 0.0f;
  }
  return 0.0f;
}

void ControlEngine::set_auto_mode(SwitchKey key, bool enabled) {
  bool prev = has_auto_flag(key);
  set_auto_flag(key, enabled);
  if (key == SwitchKey::AUTO_HEATING && !enabled) {
    current_heat_duty_pct_ = 0.0f;
    heat_integral_ = 0.0f;
  }
  if (key == SwitchKey::AUTO_CIRCULATION && !enabled) {
    has_humid_overrun_ = false;
  }
  if (key == SwitchKey::AUTO_HUMIDIFIER && !enabled) {
    current_humid_duty_pct_ = 0.0f;
    humid_integral_ = 0.0f;
    humid_dvpd_filt_ = 0.0f;
    has_prev_humid_vpd_ = false;
    humid_tpi_on_s_ = 0u;
  }
  if (key == SwitchKey::AUTO_HUMIDIFIER && !prev && enabled) {
    // Toggling Auto Humidifier OFF -> ON clears dry-run lockout (after user refills tanks)
    state_.flags &= static_cast<uint8_t>(~kFlagHumidifierLockout);
    consecutive_empty_checks_ = 0u;
    has_empty_check_ = false;
    humid_dvpd_filt_ = 0.0f;
    has_prev_humid_vpd_ = false;
  }
  if (prev != enabled) {
    mark_dirty_immediate();
  }
}

bool ControlEngine::get_auto_mode(SwitchKey key) const { return has_auto_flag(key); }

ActuatorCommands ControlEngine::handle_button(ButtonKey key) {
  switch (key) {
    case ButtonKey::MANUAL_PULSE:
      return trigger_timed_pulse(static_cast<int>(state_.pulse_duration_s), false);
    case ButtonKey::EMERGENCY_STOP:
      return emergency_stop();
    case ButtonKey::CLEAR_LOCKOUT:
      clear_lockouts();
      return ActuatorCommands{};
    case ButtonKey::PRIME_TUBING:
      return trigger_timed_pulse(static_cast<int>(config_.watering.prime_duration_s), true);
    case ButtonKey::RESET_DAILY_VOLUME:
      reset_daily_volume();
      return ActuatorCommands{};
    case ButtonKey::COUNT:
      return ActuatorCommands{};
  }
  return ActuatorCommands{};
}

SensorPool::Resolution ControlEngine::resolve_soil_moisture() const {
  return soil_moisture_pool_.resolve(mono_sec_, config_.watering.ble_stale_timeout_s,
                                     config_.watering.min_valid_moisture_pct, 100.0f);
}

SensorPool::Resolution ControlEngine::resolve_soil_temp() const {
  return soil_temp_pool_.resolve(mono_sec_, config_.heating.soil_temp_stale_s, -55.0f, 100.0f);
}

SensorPool::Resolution ControlEngine::resolve_illuminance() const {
  return illuminance_pool_.resolve(mono_sec_, config_.watering.ble_stale_timeout_s, 0.0f, 1000000.0f);
}

SensorPool::Resolution ControlEngine::resolve_air_temp() const {
  return air_temp_pool_.resolve(mono_sec_, config_.heating.air_temp_stale_s, -55.0f, 100.0f);
}

SensorPool::Resolution ControlEngine::resolve_air_humidity() const {
  return air_rh_pool_.resolve(mono_sec_, config_.heating.air_temp_stale_s, 0.0f, 100.0f);
}

SensorPool::Resolution ControlEngine::resolve_external_temp() const {
  return external_temp_pool_.resolve(mono_sec_, config_.heating.external_temp_stale_s, -65.0f, 100.0f);
}

SensorPool::Resolution ControlEngine::resolve_humidifier_power() const {
  return humidifier_power_pool_.resolve(mono_sec_, config_.heating.air_temp_stale_s, 0.0f, 50000.0f);
}

void ControlEngine::on_soil_moisture(size_t probe_index, float pct) {
  if (std::isnan(pct)) return;
  soil_moisture_pool_.update(probe_index, pct, mono_sec_);

  SensorPool::Resolution sm = resolve_soil_moisture();
  float target_m = state_.moisture_target_pct;
  float min_target = state_.moisture_start_pct + config_.watering.min_deadband_pct;
  if (target_m < min_target) target_m = min_target;

  if ((state_.flags & kFlagInWateringCycle) != 0u && sm.has_valid && sm.effective_value >= target_m) {
    state_.flags &= static_cast<uint8_t>(~kFlagInWateringCycle);
    state_.unresponsive_pulses = 0;
    mark_dirty_immediate();
  }
}

void ControlEngine::on_soil_temp(size_t probe_index, float temp_c) {
  soil_temp_pool_.update(probe_index, temp_c, mono_sec_);
}

void ControlEngine::on_illuminance(size_t probe_index, float lux) {
  illuminance_pool_.update(probe_index, lux, mono_sec_);
}

void ControlEngine::on_air_temp(size_t probe_index, float temp_c) {
  air_temp_pool_.update(probe_index, temp_c, mono_sec_);
}

void ControlEngine::on_air_humidity(size_t probe_index, float rh_pct) {
  air_rh_pool_.update(probe_index, rh_pct, mono_sec_);
}

void ControlEngine::on_external_temp(size_t probe_index, float temp_c) {
  external_temp_pool_.update(probe_index, temp_c, mono_sec_);
}

uint8_t ControlEngine::power_bucket_index() const {
  return static_cast<uint8_t>((lamp_state_ ? 2u : 0u) | (heat_conducting_ ? 1u : 0u));
}

bool ControlEngine::is_co_load_settled() const {
  if (pump_state_) return false;
  if (has_co_load_change_ && (mono_sec_ - last_co_load_change_sec_) < config_.humidifier.co_load_settle_s) {
    return false;
  }
  return true;
}

bool ControlEngine::resolve_power_baseline(float &out_baseline_w) const {
  uint8_t b = power_bucket_index();
  if (has_power_baseline_[b]) {
    out_baseline_w = power_baseline_w_[b];
    return true;
  }
  if (b == 0u) {
    out_baseline_w = 0.0f;
    return true;
  }
  float idle = has_power_baseline_[0] ? power_baseline_w_[0] : 0.0f;
  if (b == 3u && has_power_baseline_[2] && has_power_baseline_[1]) {
    out_baseline_w = std::max(0.0f, power_baseline_w_[2] + power_baseline_w_[1] - idle);
    return true;
  }
  if (b == 2u && has_power_baseline_[3] && has_power_baseline_[1]) {
    out_baseline_w = std::max(0.0f, power_baseline_w_[3] - power_baseline_w_[1] + idle);
    return true;
  }
  if (b == 1u && has_power_baseline_[3] && has_power_baseline_[2]) {
    out_baseline_w = std::max(0.0f, power_baseline_w_[3] - power_baseline_w_[2] + idle);
    return true;
  }
  return false;
}

void ControlEngine::sync_lamp_state(bool on) {
  if (on != lamp_state_) {
    lamp_state_ = on;
    last_co_load_change_sec_ = mono_sec_;
    has_co_load_change_ = true;
  }
}

void ControlEngine::sync_heat_conducting(bool conducting) {
  if (conducting != heat_conducting_) {
    heat_conducting_ = conducting;
    last_co_load_change_sec_ = mono_sec_;
    has_co_load_change_ = true;
  }
}

ActuatorCommands ControlEngine::on_humidifier_power(size_t probe_index, float watts) {
  if (std::isnan(watts)) return ActuatorCommands{};
  humidifier_power_pool_.update(probe_index, watts, mono_sec_);
  SensorPool::Resolution res = resolve_humidifier_power();
  if (!res.has_valid) return ActuatorCommands{};
  return evaluate_humidifier_power(res.effective_value);
}

ActuatorCommands ControlEngine::evaluate_humidifier_power(float watts) {
  ActuatorCommands cmds{};
  if (std::isnan(watts)) return cmds;

  float eval_watts = watts;
  if (config_.humidifier.power_baseline_subtraction) {
    if (!humidifier_state_) {
      humidifier_net_power_w_ = 0.0f;
      has_humidifier_net_power_ = true;
      bool humid_off_settled =
          !has_humid_overrun_ &&
          (!has_humid_toggle_ || (mono_sec_ - last_humid_toggle_sec_) >= config_.humidifier.co_load_settle_s);
      if (humid_off_settled && is_co_load_settled()) {
        uint8_t b = power_bucket_index();
        float clamped = std::max(0.0f, watts);
        if (!has_power_baseline_[b]) {
          power_baseline_w_[b] = clamped;
          has_power_baseline_[b] = true;
        } else {
          power_baseline_w_[b] = 0.7f * power_baseline_w_[b] + 0.3f * clamped;
        }
      }
      return cmds;
    }

    if (!is_co_load_settled()) {
      return cmds;
    }
    float baseline_w = 0.0f;
    if (!resolve_power_baseline(baseline_w)) {
      return cmds;
    }
    eval_watts = std::max(0.0f, watts - baseline_w);
    humidifier_net_power_w_ = eval_watts;
    has_humidifier_net_power_ = true;
  } else {
    if (!humidifier_state_) {
      humidifier_net_power_w_ = 0.0f;
      has_humidifier_net_power_ = true;
      return cmds;
    }
    eval_watts = std::max(0.0f, watts);
    humidifier_net_power_w_ = eval_watts;
    has_humidifier_net_power_ = true;
  }

  // Wait for humidifier power draw to settle after relay/SSR turns ON
  if ((mono_sec_ - humid_on_since_sec_) < config_.humidifier.settle_time_s) {
    return cmds;
  }

  TankStatus prev_tank = static_cast<TankStatus>(state_.tank_status);
  TankStatus next_tank = TankStatus::OK_2_OF_2;

  if (eval_watts >= config_.humidifier.power_ok_min_w) {
    next_tank = TankStatus::OK_2_OF_2;
    consecutive_empty_checks_ = 0u;
    has_empty_check_ = false;
  } else if (eval_watts >= config_.humidifier.power_empty_max_w) {
    next_tank = TankStatus::EMPTY_1_OF_2;
    consecutive_empty_checks_ = 0u;
    has_empty_check_ = false;
  } else {
    next_tank = TankStatus::EMPTY_2_OF_2;
    // Require consecutive settled readings (distinct callbacks) before dry-run lockout.
    if (!has_empty_check_ || mono_sec_ > last_empty_check_sec_ || consecutive_empty_checks_ == 0u) {
      if (consecutive_empty_checks_ < 255u) {
        consecutive_empty_checks_ += 1u;
      }
      last_empty_check_sec_ = mono_sec_;
      has_empty_check_ = true;
    }
    if (consecutive_empty_checks_ >= config_.humidifier.empty_checks_for_lockout) {
      if ((state_.flags & kFlagHumidifierLockout) == 0u) {
        state_.flags |= kFlagHumidifierLockout;
        mark_dirty_immediate();
      }
      current_humid_duty_pct_ = 0.0f;
      humid_integral_ = 0.0f;
      humid_dvpd_filt_ = 0.0f;
      has_prev_humid_vpd_ = false;
      humid_tpi_on_s_ = 0u;
      cmds.has_humidifier_cmd = true;
      cmds.humidifier_on = false;
    }
  }

  state_.tank_status = static_cast<uint8_t>(next_tank);
  if (next_tank != prev_tank) {
    mark_dirty_immediate();
  }
  return cmds;
}

void ControlEngine::on_pump_state_changed(bool on) {
  if (on == pump_state_) return;
  pump_state_ = on;
  last_co_load_change_sec_ = mono_sec_;
  has_co_load_change_ = true;
  if (on) {
    pulse_started_sec_ = mono_sec_;
    if (pump_off_at_sec_ <= mono_sec_ || (pump_off_at_sec_ - mono_sec_) > config_.watering.max_pulse_duration_s) {
      uint32_t dur = static_cast<uint32_t>(std::max(1.0f, state_.pulse_duration_s));
      if (dur > config_.watering.max_pulse_duration_s) dur = config_.watering.max_pulse_duration_s;
      is_priming_run_ = false;
      pump_off_at_sec_ = mono_sec_ + dur;
    }
  } else {
    uint32_t ran_s = (mono_sec_ >= pulse_started_sec_) ? (mono_sec_ - pulse_started_sec_) : 0u;
    if (ran_s > (config_.watering.max_pulse_duration_s + 5u)) {
      ran_s = 0u;
    }
    pump_off_at_sec_ = 0u;
    if (!is_priming_run_ && ran_s > 0u) {
      float ml = static_cast<float>(ran_s) * state_.pump_flow_rate_ml_s;
      state_.daily_pumped_ml += ml;
      state_.total_pumped_ml += ml;
      last_pulse_end_sec_ = mono_sec_;
      has_soak_timer_ = true;
      mark_dirty_periodic();
    }
    is_priming_run_ = false;
  }
}

ActuatorCommands ControlEngine::on_humidifier_state_changed(bool on) {
  ActuatorCommands cmds{};
  if (on == humidifier_state_) return cmds;
  humidifier_state_ = on;
  last_humid_toggle_sec_ = mono_sec_;
  has_humid_toggle_ = true;
  if (on) {
    humid_on_since_sec_ = mono_sec_;
    consecutive_empty_checks_ = 0u;
    has_empty_check_ = false;
    has_humid_overrun_ = false;
  } else {
    humidifier_net_power_w_ = 0.0f;
  }
  if (on) {
    if (has_auto_flag(SwitchKey::AUTO_CIRCULATION) && config_.fans.humidifier_assist_pct > 0) {
      int assist_pct = std::min(100, config_.fans.humidifier_assist_pct);
      int want_circ = std::max(base_circulation_pct(), assist_pct);
      bool want_on = (want_circ > 0);
      if (want_on != circ_fan_on_ || (want_on && want_circ != circ_fan_pct_)) {
        cmds.has_circ_fan_cmd = true;
        cmds.circ_fan_pct = want_circ;
      }
    }
  } else if (has_auto_flag(SwitchKey::AUTO_CIRCULATION) && config_.fans.humidifier_assist_pct > 0) {
    if (config_.fans.humidifier_overrun_s > 0u) {
      humid_overrun_until_sec_ = mono_sec_ + config_.fans.humidifier_overrun_s;
      has_humid_overrun_ = true;
    } else {
      has_humid_overrun_ = false;
      int want_circ = base_circulation_pct();
      bool want_on = (want_circ > 0);
      if (want_on != circ_fan_on_ || (want_on && want_circ != circ_fan_pct_)) {
        cmds.has_circ_fan_cmd = true;
        cmds.circ_fan_pct = want_circ;
      }
    }
  } else {
    has_humid_overrun_ = false;
  }
  return cmds;
}

ActuatorCommands ControlEngine::trigger_timed_pulse(int duration_s, bool priming) {
  ActuatorCommands cmds{};
  if (pump_state_) return cmds;
  int max_dur = static_cast<int>(config_.watering.max_pulse_duration_s);
  int dur = std::max(1, std::min(duration_s, max_dur));
  is_priming_run_ = priming;
  pump_off_at_sec_ = mono_sec_ + static_cast<uint32_t>(dur);
  cmds.set_pump_on = true;
  return cmds;
}

ActuatorCommands ControlEngine::emergency_stop() {
  ActuatorCommands cmds{};
  pump_off_at_sec_ = 0u;
  is_priming_run_ = false;
  cmds.set_pump_off = true;
  return cmds;
}

void ControlEngine::clear_lockouts() {
  state_.flags &= static_cast<uint8_t>(~(kFlagWateringLockout | kFlagHumidifierLockout | kFlagInWateringCycle));
  state_.unresponsive_pulses = 0;
  consecutive_empty_checks_ = 0u;
  has_empty_check_ = false;
  humid_dvpd_filt_ = 0.0f;
  has_prev_humid_vpd_ = false;
  mark_dirty_immediate();
}

void ControlEngine::reset_daily_volume() {
  state_.daily_pumped_ml = 0.0f;
  quota_window_start_sec_ = mono_sec_;
  mark_dirty_immediate();
}

void ControlEngine::on_midnight() {
  state_.daily_pumped_ml = 0.0f;
  quota_window_start_sec_ = mono_sec_;
  mark_dirty_periodic();
}

ActuatorCommands ControlEngine::tick_1s() {
  ActuatorCommands cmds{};
  mono_sec_ += 1u;
  if (pump_state_ && mono_sec_ >= pump_off_at_sec_) {
    cmds.set_pump_off = true;
  }
  evaluate_humidifier_tpi(cmds);
  if (!humidifier_state_ && has_humid_overrun_ && mono_sec_ >= humid_overrun_until_sec_) {
    has_humid_overrun_ = false;
    if (has_auto_flag(SwitchKey::AUTO_CIRCULATION)) {
      int want_circ = base_circulation_pct();
      bool want_on = (want_circ > 0);
      if (want_on != circ_fan_on_ || (want_on && want_circ != circ_fan_pct_)) {
        cmds.has_circ_fan_cmd = true;
        cmds.circ_fan_pct = want_circ;
      }
    }
  }
  if ((mono_sec_ - quota_window_start_sec_) >= 86400u) {
    state_.daily_pumped_ml = 0.0f;
    quota_window_start_sec_ = mono_sec_;
    mark_dirty_periodic();
  }
  return cmds;
}

bool ControlEngine::is_external_temp_fresh() const { return resolve_external_temp().has_valid; }

bool ControlEngine::is_soil_temp_fresh() const { return resolve_soil_temp().has_valid; }

bool ControlEngine::is_air_temp_fresh() const { return resolve_air_temp().has_valid; }

bool ControlEngine::is_air_hum_fresh() const { return resolve_air_humidity().has_valid; }

bool ControlEngine::is_ble_moisture_stale_fault() const {
  bool auto_active = has_auto_flag(SwitchKey::AUTO_WATERING) ||
                     (has_auto_flag(SwitchKey::AUTO_HEATING) && resolve_soil_temp().has_any_seen);
  if (!auto_active || mono_sec_ <= config_.watering.ble_fault_timeout_s) {
    return false;
  }
  SensorPool::Resolution sm = resolve_soil_moisture();
  return !sm.has_any_seen || (sm.min_seen_age_s > config_.watering.ble_fault_timeout_s);
}

float ControlEngine::effective_target_temp(bool day_win) const {
  return day_win ? state_.temp_day_c : state_.temp_night_c;
}

int ControlEngine::base_circulation_pct() const {
  if (!has_auto_flag(SwitchKey::AUTO_CIRCULATION)) {
    return 0;
  }
  int pct = static_cast<int>(is_day_window_ ? state_.circ_day_pct : state_.circ_night_pct);
  return std::max(0, std::min(100, pct));
}

bool ControlEngine::is_humidifier_assist_active(bool humid_eff_on) const {
  if (config_.fans.humidifier_assist_pct <= 0) {
    return false;
  }
  if (humid_eff_on) {
    return true;
  }
  return has_humid_overrun_ && (mono_sec_ < humid_overrun_until_sec_);
}

bool ControlEngine::resolve_day_window(const TimeSample &time_now) {
  int min_of_day = 0;
  if (time_now.valid) {
    min_of_day = time_now.hour * 60 + time_now.minute;
    int day_key = time_now.year * 10000 + time_now.month * 100 + time_now.day;
    if (last_sntp_day_key_ != -1 && day_key != last_sntp_day_key_) {
      on_midnight();
    }
    last_sntp_day_key_ = day_key;
    if ((mono_sec_ - last_clock_save_sec_) >= 900u || last_clock_save_sec_ == 0u) {
      state_.saved_min_of_day = min_of_day;
      clock_anchor_sec_ = mono_sec_;
      last_clock_save_sec_ = mono_sec_;
      mark_dirty_periodic();
    }
  } else {
    uint32_t elapsed_m = (mono_sec_ - clock_anchor_sec_) / 60u;
    min_of_day = (state_.saved_min_of_day + static_cast<int>(elapsed_m)) % 1440;
  }

  int start_m = static_cast<int>(state_.day_start_hour * 60.0f);
  int dur_m = static_cast<int>(state_.photoperiod_h * 60.0f);
  bool day_win = false;
  if (dur_m >= 1440) day_win = true;
  else if (dur_m <= 0) day_win = false;
  else day_win = (((min_of_day - start_m + 1440) % 1440) < dur_m);

  if (!has_auto_flag(SwitchKey::AUTO_PHOTOPERIOD)) {
    SensorPool::Resolution ill = resolve_illuminance();
    if (ill.has_valid) {
      day_win = (ill.effective_value >= 500.0f);
    }
  }
  return day_win;
}

void ControlEngine::update_heating(bool day_win, ActuatorCommands &cmds) {
  float target_temp = effective_target_temp(day_win);
  bool temp_fresh = false;
  float curr_temp = NAN;

  SensorPool::Resolution st = resolve_soil_temp();
  SensorPool::Resolution at = resolve_air_temp();
  if (st.has_valid) {
    curr_temp = st.effective_value;
    temp_fresh = true;
  } else if (at.has_valid) {
    curr_temp = at.effective_value;
    temp_fresh = true;
  }

  // Overheat hysteresis (configurable trip / resume)
  if (temp_fresh && !std::isnan(curr_temp)) {
    bool prev_oh = overheat_active_;
    if (curr_temp >= config_.heating.overheat_trip_c) {
      overheat_active_ = true;
    } else if (overheat_active_ && curr_temp <= config_.heating.overheat_resume_c) {
      overheat_active_ = false;
    }
    if (overheat_active_ != prev_oh) {
      if (overheat_active_) state_.flags |= kFlagOverheatActive;
      else state_.flags &= static_cast<uint8_t>(~kFlagOverheatActive);
      mark_dirty_immediate();
    }
  }

  SensorPool::Resolution ext = resolve_external_temp();
  bool ext_active = ext.has_valid;
  // Bumpless transfer: reset integral only slightly or preserve it cleanly on ext transitions.
  // Keeping integral clamped avoids sudden power drops when external weather goes stale.
  last_ext_temp_active_ = ext_active;

  if (!has_auto_flag(SwitchKey::AUTO_HEATING)) {
    return;
  }

  float duty = 0.0f;
  if (temp_fresh && !std::isnan(curr_temp) && !overheat_active_) {
    float err = target_temp - curr_temp;
    float p_term = config_.heating.coef_int * err;
    float ext_ff = 0.0f;
    if (ext_active) {
      ext_ff = config_.heating.coef_ext * (target_temp - ext.effective_value);
    }

    float dt_min = static_cast<float>(config_.control_interval_s) / 60.0f;
    float pre_duty = p_term + heat_integral_ + ext_ff;

    // Conditional integration anti-windup:
    // - Do not integrate positive error when already saturated at 100%
    // - Do not integrate negative error when already saturated at 0%
    bool sat_high = (pre_duty >= 1.0f && err > 0.0f);
    bool sat_low = (pre_duty <= 0.0f && err < 0.0f);
    if (!sat_high && !sat_low) {
      heat_integral_ += config_.heating.ki_per_min * err * dt_min;
      heat_integral_ = clampf(heat_integral_, -config_.heating.integral_max, config_.heating.integral_max);
    }

    duty = clampf(p_term + heat_integral_ + ext_ff, 0.0f, 1.0f);
  } else if (overheat_active_) {
    heat_integral_ = 0.0f;
    duty = 0.0f;
  }

  current_heat_duty_pct_ = duty * 100.0f;
  cmds.has_heat_cmd = true;
  cmds.heat_duty = duty;
}

void ControlEngine::evaluate_humidifier_tpi(ActuatorCommands &cmds) {
  if (!config_.humidifier.pid_mode || !has_auto_flag(SwitchKey::AUTO_HUMIDIFIER)) {
    return;
  }
  if ((state_.flags & kFlagHumidifierLockout) != 0u) {
    if (humidifier_state_) {
      cmds.has_humidifier_cmd = true;
      cmds.humidifier_on = false;
    }
    return;
  }
  uint32_t period_s = std::max<uint32_t>(10u, config_.humidifier.tpi_period_s);
  uint32_t min_on_s = std::min(period_s, config_.humidifier.min_pulse_s);
  uint32_t min_off_s = std::min(period_s, config_.humidifier.min_off_s);

  uint32_t pos = (mono_sec_ >= humid_tpi_anchor_sec_) ? ((mono_sec_ - humid_tpi_anchor_sec_) % period_s) : 0u;
  bool want_on = (pos < humid_tpi_on_s_);
  if (want_on == humidifier_state_) {
    return;
  }
  uint32_t guard_s = humidifier_state_ ? min_on_s : min_off_s;
  bool guard_ok = !has_humid_toggle_ || ((mono_sec_ - last_humid_toggle_sec_) >= guard_s);
  if (guard_ok) {
    cmds.has_humidifier_cmd = true;
    cmds.humidifier_on = want_on;
  }
}

void ControlEngine::update_humidifier(float vpd_kpa, bool vpd_valid, ActuatorCommands &cmds) {
  if (!has_auto_flag(SwitchKey::AUTO_HUMIDIFIER)) {
    return;
  }
  if ((state_.flags & kFlagHumidifierLockout) != 0u) {
    current_humid_duty_pct_ = 0.0f;
    humid_integral_ = 0.0f;
    humid_dvpd_filt_ = 0.0f;
    has_prev_humid_vpd_ = false;
    humid_tpi_on_s_ = 0u;
    if (humidifier_state_) {
      cmds.has_humidifier_cmd = true;
      cmds.humidifier_on = false;
    }
    return;
  }

  if (config_.humidifier.pid_mode) {
    if (!vpd_valid || std::isnan(vpd_kpa)) {
      current_humid_duty_pct_ = 0.0f;
      humid_tpi_on_s_ = 0u;
      has_prev_humid_vpd_ = false;
      evaluate_humidifier_tpi(cmds);
      return;
    }

    float dt_s = static_cast<float>(config_.control_interval_s);
    float d_term = 0.0f;
    if (has_prev_humid_vpd_ && mono_sec_ > last_humid_pid_sec_) {
      dt_s = static_cast<float>(mono_sec_ - last_humid_pid_sec_);
      float raw_dv = clampf((vpd_kpa - prev_humid_vpd_) / dt_s, -0.10f, 0.10f);
      float tau_s = static_cast<float>(std::max<uint32_t>(1u, config_.humidifier.derivative_tau_s));
      float alpha = dt_s / (tau_s + dt_s);
      humid_dvpd_filt_ += alpha * (raw_dv - humid_dvpd_filt_);
      d_term = config_.humidifier.kd_sec * humid_dvpd_filt_;
    } else {
      humid_dvpd_filt_ = 0.0f;
    }
    prev_humid_vpd_ = vpd_kpa;
    last_humid_pid_sec_ = mono_sec_;
    has_prev_humid_vpd_ = true;

    float err = vpd_kpa - state_.target_vpd_kpa;
    float p_term = config_.humidifier.kp * err;
    float pre_duty = p_term + humid_integral_ + d_term;

    bool sat_high = (pre_duty >= 1.0f && err > 0.0f);
    bool sat_low = (pre_duty <= 0.0f && err < 0.0f && humid_integral_ <= 0.0f);
    if (!sat_high && !sat_low) {
      float dt_min = dt_s / 60.0f;
      float imax = clampf(config_.humidifier.integral_max, 0.0f, 1.0f);
      humid_integral_ = clampf(humid_integral_ + config_.humidifier.ki_per_min * err * dt_min, 0.0f, imax);
    }

    float duty = clampf(p_term + humid_integral_ + d_term, 0.0f, 1.0f);
    current_humid_duty_pct_ = duty * 100.0f;

    uint32_t period_s = std::max<uint32_t>(10u, config_.humidifier.tpi_period_s);
    uint32_t min_on_s = std::min(period_s, config_.humidifier.min_pulse_s);
    uint32_t min_off_s = std::min(period_s, config_.humidifier.min_off_s);
    uint32_t want_on_s = static_cast<uint32_t>(std::lround(duty * static_cast<float>(period_s)));
    uint32_t next_on_s = want_on_s;
    if (next_on_s < min_on_s) {
      next_on_s = 0u;
    } else if ((period_s - next_on_s) < min_off_s) {
      next_on_s = period_s;
    }

    if (humid_tpi_on_s_ == 0u && next_on_s > 0u && !humidifier_state_) {
      bool off_ready = !has_humid_toggle_ || ((mono_sec_ - last_humid_toggle_sec_) >= min_off_s);
      if (off_ready) {
        humid_tpi_anchor_sec_ = mono_sec_;
      }
    }
    humid_tpi_on_s_ = next_on_s;
    evaluate_humidifier_tpi(cmds);
    return;
  }

  if (!vpd_valid || std::isnan(vpd_kpa)) {
    return;
  }

  uint32_t active_holdoff_s =
      (humidifier_state_ && config_.humidifier.min_on_time_s > 0u)
          ? config_.humidifier.min_on_time_s
          : config_.humidifier.min_holdoff_s;
  bool holdoff_ok = !has_humid_toggle_ ||
                    ((mono_sec_ - last_humid_toggle_sec_) >= active_holdoff_s);
  if (!holdoff_ok) {
    return;
  }

  float target_vpd = state_.target_vpd_kpa;
  if (!humidifier_state_ && vpd_kpa > (target_vpd + config_.humidifier.vpd_on_offset_kpa)) {
    cmds.has_humidifier_cmd = true;
    cmds.humidifier_on = true;
  } else if (humidifier_state_ && vpd_kpa <= (target_vpd - config_.humidifier.vpd_off_offset_kpa)) {
    cmds.has_humidifier_cmd = true;
    cmds.humidifier_on = false;
  }
}

void ControlEngine::update_fans(bool day_win, bool temp_fresh, float curr_temp, float target_temp,
                                float vpd_kpa, bool vpd_valid, ActuatorCommands &cmds) {
  // Account for pending humidifier transition from this same tick.
  bool humid_eff_on = cmds.has_humidifier_cmd ? cmds.humidifier_on : humidifier_state_;

  if (has_auto_flag(SwitchKey::AUTO_CIRCULATION)) {
    bool transitioning_to_overrun =
        (config_.fans.humidifier_assist_pct > 0 && config_.fans.humidifier_overrun_s > 0u &&
         humidifier_state_ && !humid_eff_on);
    bool assist_on = is_humidifier_assist_active(humid_eff_on) || transitioning_to_overrun;

    int want_circ = static_cast<int>(day_win ? state_.circ_day_pct : state_.circ_night_pct);
    if (assist_on) {
      want_circ = std::max(want_circ, std::min(100, config_.fans.humidifier_assist_pct));
    }
    want_circ = std::max(0, std::min(100, want_circ));
    bool want_circ_on = (want_circ > 0);
    if (want_circ_on != circ_fan_on_ || (want_circ_on && want_circ != circ_fan_pct_)) {
      cmds.has_circ_fan_cmd = true;
      cmds.circ_fan_pct = want_circ;
    }
  }

  if (!has_auto_flag(SwitchKey::AUTO_EXHAUST)) {
    return;
  }

  int want_exh = static_cast<int>(state_.exhaust_base_pct);
  if (temp_fresh && !std::isnan(curr_temp)) {
    float over_t = curr_temp - (target_temp + config_.fans.thermal_trigger_offset_c);
    if (over_t > 0.0f) {
      int thermal_pct = config_.fans.min_ramp_pct +
                        static_cast<int>((over_t / config_.fans.thermal_ramp_span_c) *
                                         static_cast<float>(100 - config_.fans.min_ramp_pct));
      thermal_pct = std::min(100, thermal_pct);
      if (thermal_pct > want_exh) want_exh = thermal_pct;
    }
  }

  bool humid_demand_active =
      humid_eff_on || (config_.humidifier.pid_mode && has_auto_flag(SwitchKey::AUTO_HUMIDIFIER) && humid_tpi_on_s_ > 0u);
  if (!humid_demand_active && vpd_valid && !std::isnan(vpd_kpa)) {
    float under_vpd = (state_.target_vpd_kpa - config_.fans.dehum_trigger_offset_kpa) - vpd_kpa;
    if (under_vpd > 0.0f) {
      int dehum_pct = config_.fans.min_ramp_pct +
                      static_cast<int>((under_vpd / config_.fans.dehum_ramp_span_kpa) *
                                       static_cast<float>(100 - config_.fans.min_ramp_pct));
      dehum_pct = std::min(100, dehum_pct);
      if (dehum_pct > want_exh) want_exh = dehum_pct;
    }
  }

  want_exh = std::max(0, std::min(100, want_exh));
  bool want_exh_on = (want_exh > 0);
  if (want_exh_on != exhaust_fan_on_ || (want_exh_on && want_exh != exhaust_fan_pct_)) {
    cmds.has_exhaust_fan_cmd = true;
    cmds.exhaust_fan_pct = want_exh;
  }
}

void ControlEngine::update_watering(bool day_win, ActuatorCommands &cmds) {
  if (!has_auto_flag(SwitchKey::AUTO_WATERING) || pump_state_ ||
      (state_.flags & kFlagWateringLockout) != 0u ||
      mono_sec_ < config_.watering.boot_stabilize_s) {
    return;
  }
  SensorPool::Resolution sm = resolve_soil_moisture();
  if (!sm.has_any_fresh || !sm.has_valid || std::isnan(sm.effective_value)) {
    return;
  }
  float eff_moisture = sm.effective_value;

  float start_m = state_.moisture_start_pct;
  float target_m = state_.moisture_target_pct;
  if (target_m < start_m + config_.watering.min_deadband_pct) {
    target_m = start_m + config_.watering.min_deadband_pct;
  }

  if ((state_.flags & kFlagInWateringCycle) != 0u && eff_moisture >= target_m) {
    state_.flags &= static_cast<uint8_t>(~kFlagInWateringCycle);
    state_.unresponsive_pulses = 0;
    mark_dirty_immediate();
    return;
  }

  uint32_t cooldown_s = static_cast<uint32_t>(state_.soak_cooldown_min * 60.0f);
  if (has_soak_timer_ && (mono_sec_ - last_pulse_end_sec_) < cooldown_s) {
    return;
  }
  if (state_.daily_pumped_ml >= state_.max_daily_ml) {
    return;
  }
  if (has_auto_flag(SwitchKey::DAYTIME_ONLY_WATERING) &&
      eff_moisture >= config_.watering.emergency_moisture_pct && !day_win) {
    return;
  }

  int dur = static_cast<int>(state_.pulse_duration_s);
  if ((state_.flags & kFlagInWateringCycle) == 0u) {
    if (eff_moisture >= start_m) return;
    state_.flags |= kFlagInWateringCycle;
    state_.cycle_baseline_moisture = eff_moisture;
    state_.unresponsive_pulses = 1;
    mark_dirty_immediate();
    ActuatorCommands pulse = trigger_timed_pulse(dur, false);
    if (pulse.set_pump_on) cmds.set_pump_on = true;
    return;
  }

  if (eff_moisture >= (state_.cycle_baseline_moisture + config_.watering.min_rise_pct)) {
    state_.cycle_baseline_moisture = eff_moisture;
    state_.unresponsive_pulses = 1;
    mark_dirty_immediate();
  } else {
    if (state_.unresponsive_pulses >= static_cast<int>(config_.watering.max_unresponsive_pulses)) {
      state_.flags |= kFlagWateringLockout;
      state_.flags &= static_cast<uint8_t>(~kFlagInWateringCycle);
      mark_dirty_immediate();
      return;
    }
    state_.unresponsive_pulses += 1;
    mark_dirty_immediate();
  }

  ActuatorCommands pulse = trigger_timed_pulse(dur, false);
  if (pulse.set_pump_on) cmds.set_pump_on = true;
}

ActuatorCommands ControlEngine::tick_control(const TimeSample &time_now) {
  ActuatorCommands cmds{};

  // A. Photoperiod & Day/Night window
  bool day_win = resolve_day_window(time_now);
  is_day_window_ = day_win;
  if (has_auto_flag(SwitchKey::AUTO_PHOTOPERIOD)) {
    if (day_win != lamp_state_) {
      cmds.has_lamp_cmd = true;
      cmds.lamp_on = day_win;
    }
  }

  // B. Heating Mat Zero-Cross AC SSR (TPI + slow clamped Integral + external feedforward)
  update_heating(day_win, cmds);

  // C. Humidifier VPD Loop
  SensorPool::Resolution at = resolve_air_temp();
  SensorPool::Resolution rh = resolve_air_humidity();
  SensorPool::Resolution st = resolve_soil_temp();
  bool vpd_valid = at.has_valid && rh.has_valid;
  float curr_vpd = vpd_valid ? compute_vpd_kpa(at.effective_value, rh.effective_value) : NAN;
  update_humidifier(curr_vpd, vpd_valid, cmds);

  // D. Circulation & Coordinated Exhaust Fans
  bool temp_fresh = st.has_valid || at.has_valid;
  float curr_temp = st.has_valid ? st.effective_value : (at.has_valid ? at.effective_value : NAN);
  update_fans(day_win, temp_fresh, curr_temp, effective_target_temp(day_win), curr_vpd, vpd_valid, cmds);

  // E. Autonomous Watering Pulse-and-Soak
  update_watering(day_win, cmds);

  return cmds;
}

TelemetrySnapshot ControlEngine::telemetry() const {
  TelemetrySnapshot t{};
  SensorPool::Resolution sm = resolve_soil_moisture();
  SensorPool::Resolution st = resolve_soil_temp();
  SensorPool::Resolution ill = resolve_illuminance();
  SensorPool::Resolution at = resolve_air_temp();
  SensorPool::Resolution rh = resolve_air_humidity();
  SensorPool::Resolution ext = resolve_external_temp();

  bool vpd_valid = at.has_valid && rh.has_valid;
  t.air_vpd_valid = vpd_valid;
  t.air_vpd_kpa = vpd_valid ? compute_vpd_kpa(at.effective_value, rh.effective_value) : NAN;
  t.heat_duty_pct = current_heat_duty_pct_;
  t.humidifier_duty_pct = humidifier_duty_pct();
  t.target_temperature_c = effective_target_temp(is_day_window_);
  t.daily_pumped_ml = state_.daily_pumped_ml;
  t.total_pumped_ml = state_.total_pumped_ml;

  if (has_soak_timer_) {
    uint32_t cooldown_s = static_cast<uint32_t>(state_.soak_cooldown_min * 60.0f);
    uint32_t elapsed_s = mono_sec_ - last_pulse_end_sec_;
    t.soak_remaining_min = (elapsed_s >= cooldown_s) ? 0.0f : static_cast<float>(cooldown_s - elapsed_s) / 60.0f;
  }

  t.soil_moisture_valid = sm.has_any_fresh;
  t.soil_moisture_pct = sm.has_any_fresh ? sm.effective_value : NAN;
  t.active_soil_probes = sm.valid_count;
  t.configured_soil_probes = sm.configured_count;

  t.soil_temperature_valid = st.has_valid;
  t.soil_temperature_c = st.has_valid ? st.effective_value : NAN;
  t.illuminance_valid = ill.has_valid;
  t.illuminance_lux = ill.has_valid ? ill.effective_value : NAN;
  t.air_temperature_valid = at.has_valid;
  t.air_temperature_c = at.has_valid ? at.effective_value : NAN;
  t.air_humidity_valid = rh.has_valid;
  t.air_humidity_pct = rh.has_valid ? rh.effective_value : NAN;
  t.external_temperature_valid = ext.has_valid;
  t.external_temperature_c = ext.has_valid ? ext.effective_value : NAN;

  t.soil_signal_age_valid = sm.has_any_seen;
  t.soil_signal_age_min = sm.has_any_seen ? static_cast<float>(sm.freshest_age_s) / 60.0f : NAN;
  t.external_temp_age_valid = ext.has_any_seen;
  t.external_temp_age_min = ext.has_any_seen ? static_cast<float>(ext.freshest_age_s) / 60.0f : NAN;
  t.humidifier_net_power_valid = has_humidifier_net_power_;
  t.humidifier_net_power_w = has_humidifier_net_power_ ? humidifier_net_power_w_ : NAN;

  t.watering_lockout = (state_.flags & kFlagWateringLockout) != 0u;
  t.humidifier_lockout = (state_.flags & kFlagHumidifierLockout) != 0u;
  t.fault_lockout = t.watering_lockout || is_ble_moisture_stale_fault();
  t.tank_status = static_cast<TankStatus>(state_.tank_status);
  t.humidifier_empty = (t.tank_status != TankStatus::OK_2_OF_2);
  t.is_day = is_day_window_;
  t.overheat_active = overheat_active_;
  t.external_temp_active = ext.has_valid;
  t.profile_index = state_.profile_index;
  t.profile_name = current_profile_name();
  return t;
}

std::string ControlEngine::format_humidifier_tanks() const {
  switch (static_cast<TankStatus>(state_.tank_status)) {
    case TankStatus::EMPTY_1_OF_2:
      return "1/2 Empty";
    case TankStatus::EMPTY_2_OF_2:
      return "2/2 Empty";
    case TankStatus::OK_2_OF_2:
    default:
      return "2/2 OK";
  }
}

std::string ControlEngine::format_watering_status() const {
  char buf[96];
  if (pump_state_) {
    uint32_t rem = (pump_off_at_sec_ > mono_sec_) ? (pump_off_at_sec_ - mono_sec_) : 0u;
    std::snprintf(buf, sizeof(buf), "Pulsing Pump (%us left)", static_cast<unsigned>(rem));
    return std::string(buf);
  }
  if ((state_.flags & kFlagWateringLockout) != 0u) {
    return "LOCKOUT — No Moisture Rise (Check Tank/Tube)";
  }
  if (!has_auto_flag(SwitchKey::AUTO_WATERING)) {
    return "Disabled (Manual Only)";
  }
  if (mono_sec_ < config_.watering.boot_stabilize_s) {
    std::snprintf(buf, sizeof(buf), "Boot Stabilizing (%us)",
                  static_cast<unsigned>(config_.watering.boot_stabilize_s - mono_sec_));
    return std::string(buf);
  }
  SensorPool::Resolution sm = resolve_soil_moisture();
  if (!sm.has_any_seen) {
    return "Waiting for Soil Moisture Packet...";
  }
  if (!sm.has_any_fresh) {
    std::snprintf(buf, sizeof(buf), "Paused — Stale Soil Sensor (%um)",
                  static_cast<unsigned>(sm.freshest_age_s / 60u));
    return std::string(buf);
  }
  if (!sm.has_valid) {
    std::snprintf(buf, sizeof(buf), "Paused — Probe in Air (%.0f%% < %.0f%%)", sm.effective_value,
                  config_.watering.min_valid_moisture_pct);
    return std::string(buf);
  }
  float eff_moisture = sm.effective_value;
  bool multi = (sm.configured_count > 1u);
  if (state_.daily_pumped_ml >= state_.max_daily_ml) {
    std::snprintf(buf, sizeof(buf), "Paused — Daily Cap Reached (%.0f mL)", state_.daily_pumped_ml);
    return std::string(buf);
  }

  uint32_t cooldown_s = static_cast<uint32_t>(state_.soak_cooldown_min * 60.0f);
  if (has_soak_timer_ && (mono_sec_ - last_pulse_end_sec_) < cooldown_s) {
    uint32_t rem_m = (cooldown_s - (mono_sec_ - last_pulse_end_sec_) + 59u) / 60u;
    if ((state_.flags & kFlagInWateringCycle) != 0u) {
      if (multi) {
        std::snprintf(buf, sizeof(buf), "Soaking (%um left · %.1f%% [%zu/%zu] -> %.0f%%)",
                      static_cast<unsigned>(rem_m), eff_moisture, sm.valid_count, sm.configured_count,
                      state_.moisture_target_pct);
      } else {
        std::snprintf(buf, sizeof(buf), "Soaking (%um left · %.0f%% -> %.0f%%)", static_cast<unsigned>(rem_m),
                      eff_moisture, state_.moisture_target_pct);
      }
    } else {
      if (multi) {
        std::snprintf(buf, sizeof(buf), "Cooldown (%um left · Soil %.1f%% [%zu/%zu])",
                      static_cast<unsigned>(rem_m), eff_moisture, sm.valid_count, sm.configured_count);
      } else {
        std::snprintf(buf, sizeof(buf), "Cooldown (%um left · Soil %.0f%%)", static_cast<unsigned>(rem_m),
                      eff_moisture);
      }
    }
    return std::string(buf);
  }

  float start_m = state_.moisture_start_pct;
  float target_m = state_.moisture_target_pct;
  if (target_m < start_m + config_.watering.min_deadband_pct) {
    target_m = start_m + config_.watering.min_deadband_pct;
  }
  bool in_cycle = (state_.flags & kFlagInWateringCycle) != 0u;
  bool needs_water = in_cycle ? (eff_moisture < target_m) : (eff_moisture < start_m);
  if (needs_water && has_auto_flag(SwitchKey::DAYTIME_ONLY_WATERING) &&
      eff_moisture >= config_.watering.emergency_moisture_pct && !is_day_window_) {
    std::snprintf(buf, sizeof(buf), "Waiting for Daylight (Soil %.0f%%)", eff_moisture);
    return std::string(buf);
  }
  if (needs_water) {
    std::snprintf(buf, sizeof(buf), "Armed — Dosing Imminent (%.0f%%)", eff_moisture);
    return std::string(buf);
  }
  if (multi) {
    std::snprintf(buf, sizeof(buf), "Idle — Soil OK (%.1f%% [%zu/%zu] >= %.0f%%)", eff_moisture, sm.valid_count,
                  sm.configured_count, start_m);
  } else {
    std::snprintf(buf, sizeof(buf), "Idle — Soil OK (%.0f%% >= %.0f%%)", eff_moisture, start_m);
  }
  return std::string(buf);
}

}  // namespace growbox
