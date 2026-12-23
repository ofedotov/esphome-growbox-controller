#pragma once

namespace esphome {
namespace output {
class BinaryOutput {
 public:
  bool state{false};
  void turn_on() { state = true; }
  void turn_off() { state = false; }
};
}  // namespace output
}  // namespace esphome
