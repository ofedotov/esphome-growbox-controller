#pragma once
#include <string>

namespace esphome {
namespace select {
class Select {
 public:
  virtual ~Select() = default;
  std::string state{};
  void publish_state(const std::string &v) { state = v; }
  void call_control(const std::string &v) { control(v); }

 protected:
  virtual void control(const std::string &value) = 0;
};
}  // namespace select
}  // namespace esphome
