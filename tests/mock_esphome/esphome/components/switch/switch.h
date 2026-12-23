#pragma once

namespace esphome {
namespace switch_ {
class Switch {
 public:
  virtual ~Switch() = default;
  bool state{false};
  void publish_state(bool v) { state = v; }
  void turn_on() { write_state(true); }
  void turn_off() { write_state(false); }

 protected:
  virtual void write_state(bool state) { this->state = state; }
};
}  // namespace switch_
}  // namespace esphome
