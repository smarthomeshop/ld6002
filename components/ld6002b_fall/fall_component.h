#pragma once

#include "detector.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

#include <string_view>

namespace esphome::ld6002b_fall {

struct FallSettings {
  float mounting_height_m;
  float low_height_m;
  uint32_t fall_hold_ms;
  uint32_t ground_hold_ms;

  bool valid() const;
  bool calibrated() const { return mounting_height_m >= 0.50f && mounting_height_m > low_height_m + 0.18f; }
  bool operator==(const FallSettings &other) const {
    return mounting_height_m == other.mounting_height_m && low_height_m == other.low_height_m &&
           fall_hold_ms == other.fall_hold_ms && ground_hold_ms == other.ground_hold_ms;
  }
};

class FallComponent : public Component {
 public:
  FallComponent(float mounting_height_m, float low_height_m, uint32_t fall_hold_ms, uint32_t ground_hold_ms)
      : settings_{mounting_height_m, low_height_m, fall_hold_ms, ground_hold_ms},
        detector_(mounting_height_m, low_height_m, fall_hold_ms, ground_hold_ms) {}

  void set_inputs(sensor::Sensor *count, select::Select *mode) {
    count_ = count;
    mode_ = mode;
  }
  void set_target(uint8_t slot, sensor::Sensor *x, sensor::Sensor *y, sensor::Sensor *z) {
    targets_[slot] = {x, y, z};
  }
  void set_outputs(binary_sensor::BinarySensor *possible, binary_sensor::BinarySensor *low) {
    possible_ = possible;
    low_ = low;
  }
  void set_status(text_sensor::TextSensor *status) { status_ = status; }
  FallSettings settings() const { return settings_; }
  void set_settings(FallSettings settings);
  void set_enabled(bool enabled);

  void setup() override;
  void loop() override;
  const char *state_name() const;
  float height() const { return detector_.height(); }
  uint32_t low_duration(uint32_t now) const { return detector_.low_duration(now); }
  uint32_t fall_hold_ms() const { return settings_.fall_hold_ms; }
  uint32_t ground_hold_ms() const { return settings_.ground_hold_ms; }

 private:
  struct Axes {
    sensor::Sensor *x{nullptr}, *y{nullptr}, *z{nullptr};
  };

  bool usable_() const {
    return enabled_ && settings_.calibrated() && mode_->current_option() == "top";
  }
  void apply_settings_(FallSettings settings);
  void publish_();

  FallSettings settings_;
  FallDetector detector_;
  ESPPreferenceObject settings_preference_;
  bool enabled_{true}, ready_{false};
  std::array<Axes, 3> targets_{};
  sensor::Sensor *count_{nullptr};
  select::Select *mode_{nullptr};
  binary_sensor::BinarySensor *possible_{nullptr}, *low_{nullptr};
  text_sensor::TextSensor *status_{nullptr};
  std::string_view published_;
};

}  // namespace esphome::ld6002b_fall
