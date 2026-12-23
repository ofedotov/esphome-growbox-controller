#pragma once

namespace esphome {
namespace output {
class FloatOutput {
 public:
  float level{0.0f};
  void set_level(float v) { level = v; }
};
}  // namespace output
}  // namespace esphome
