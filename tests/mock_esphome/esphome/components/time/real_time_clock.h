#pragma once

namespace esphome {

struct ESPTime {
  bool valid{false};
  int year{2026};
  int month{12};
  int day_of_month{22};
  int hour{12};
  int minute{0};
  bool is_valid() const { return valid; }
};

namespace time {
class RealTimeClock {
 public:
  ESPTime fake_now{};
  ESPTime now() const { return fake_now; }
};
}  // namespace time
}  // namespace esphome
