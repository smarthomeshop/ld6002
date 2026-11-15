#pragma once

#include "detector.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"

namespace esphome::ld6002b_fall {

class FallComponent : public Component {
 public:
  FallComponent(float mounting_height_m, float low_height_m, uint32_t fall_hold_ms, uint32_t ground_hold_ms)
      : detector_(mounting_height_m, low_height_m, fall_hold_ms, ground_hold_ms),
        fall_hold_ms_(fall_hold_ms), ground_hold_ms_(ground_hold_ms) {}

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

  void setup() override;
  void loop() override;
  const char *state_name() const;
  float height() const { return detector_.height(); }
  uint32_t low_duration(uint32_t now) const { return detector_.low_duration(now); }
  uint32_t fall_hold_ms() const { return fall_hold_ms_; }
  uint32_t ground_hold_ms() const { return ground_hold_ms_; }

 private:
  struct Axes {
    sensor::Sensor *x{nullptr}, *y{nullptr}, *z{nullptr};
  };

  bool top_() const { return mode_->current_option() == "top"; }
  void publish_();

  FallDetector detector_;
  uint32_t fall_hold_ms_, ground_hold_ms_;
  std::array<Axes, 3> targets_{};
  sensor::Sensor *count_{nullptr};
  select::Select *mode_{nullptr};
  binary_sensor::BinarySensor *possible_{nullptr}, *low_{nullptr};
  text_sensor::TextSensor *status_{nullptr};
  std::optional<FallState> published_;
};

}  // namespace esphome::ld6002b_fall
