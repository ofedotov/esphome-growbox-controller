#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace esphome {

class ESPPreferenceObject {
 public:
  template <typename T>
  bool save(const T *src) {
    if (store_ == nullptr) return false;
    store_->resize(sizeof(T));
    std::memcpy(store_->data(), src, sizeof(T));
    return true;
  }
  template <typename T>
  bool load(T *dst) const {
    if (store_ == nullptr || store_->size() != sizeof(T)) return false;
    std::memcpy(dst, store_->data(), sizeof(T));
    return true;
  }
  void bind(std::vector<uint8_t> *store) { store_ = store; }

 private:
  std::vector<uint8_t> *store_{nullptr};
};

class ESPPreferences {
 public:
  template <typename T>
  ESPPreferenceObject make_preference(uint32_t) {
    ESPPreferenceObject p;
    p.bind(&blob_);
    return p;
  }
  std::vector<uint8_t> blob_{};
};

inline ESPPreferences g_mock_prefs_instance{};
inline ESPPreferences *global_preferences = &g_mock_prefs_instance;

}  // namespace esphome
