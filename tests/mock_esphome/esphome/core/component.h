#pragma once
#include <cstdint>
#include <string>

namespace esphome {

inline uint32_t g_mock_millis = 0u;
inline uint32_t millis() { return g_mock_millis; }

inline uint32_t fnv1_hash(const char *s) {
  uint32_t h = 2166136261u;
  while (*s != '\0') {
    h ^= static_cast<uint8_t>(*s++);
    h *= 16777619u;
  }
  return h;
}

namespace setup_priority {
constexpr float LATE = -100.0f;
}

class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
  virtual float get_setup_priority() const { return 0.0f; }
};

}  // namespace esphome
