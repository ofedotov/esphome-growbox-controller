#pragma once

namespace esphome {
namespace fan {
class Fan {
 public:
  bool state{false};
  int speed{0};
  class Call {
   public:
    explicit Call(Fan *f, bool on) : f_(f), on_(on) {}
    Call &set_speed(int s) {
      speed_ = s;
      has_speed_ = true;
      return *this;
    }
    void perform() {
      f_->state = on_;
      if (has_speed_) f_->speed = speed_;
    }

   private:
    Fan *f_;
    bool on_;
    int speed_{0};
    bool has_speed_{false};
  };
  Call turn_on() { return Call(this, true); }
  Call turn_off() { return Call(this, false); }
};
}  // namespace fan
}  // namespace esphome
