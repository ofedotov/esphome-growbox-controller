#pragma once
#include <functional>
#include <vector>

namespace esphome {
namespace sensor {
class Sensor {
 public:
  float state{0.0f};
  bool has_state{false};
  void publish_state(float v) {
    state = v;
    has_state = true;
    for (auto &cb : cbs_) cb(v);
  }
  void add_on_state_callback(std::function<void(float)> &&cb) { cbs_.push_back(std::move(cb)); }

 private:
  std::vector<std::function<void(float)>> cbs_{};
};
}  // namespace sensor
}  // namespace esphome
