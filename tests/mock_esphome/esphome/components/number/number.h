#pragma once

namespace esphome {
namespace number {
class Number {
 public:
  virtual ~Number() = default;
  float state{0.0f};
  void publish_state(float v) { state = v; }
  void call_control(float v) { control(v); }

 protected:
  virtual void control(float value) = 0;
};
}  // namespace number
}  // namespace esphome
