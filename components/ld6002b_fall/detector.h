#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace esphome::ld6002b_fall {

enum class FallState : uint8_t { WAITING, TRACKING, LOW, CHECKING, PROLONGED_LOW, POSSIBLE_FALL };

class FallDetector {
 public:
  FallDetector(float mounting_height_m, float low_height_m, uint32_t fall_hold_ms, uint32_t ground_hold_ms)
      : mounting_height_(mounting_height_m), low_height_(low_height_m),
        fall_hold_ms_(fall_hold_ms), ground_hold_ms_(ground_hold_ms) {}

  FallState state() const { return state_; }
  float height() const { return height_; }
  uint32_t low_duration(uint32_t now) const { return ground_ ? now - ground_->time : 0; }

  void reset() {
    clear_motion_();
    ground_.reset();
    last_.reset();
    height_ = NAN;
    state_ = FallState::WAITING;
  }

  void tick(uint32_t now) {
    if (!last_)
      return;
    const auto elapsed = now - last_->time;
    if (elapsed > GROUND_GAP_MS) {
      reset();
    } else if (elapsed >= GAP_MS) {
      state_ = FallState::WAITING;
      height_ = NAN;
    }
  }

  void observe(uint32_t now, uint8_t slot, float x, float y, float depth) {
    const Sample sample{now, x, y, mounting_height_ - depth};
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(depth) ||
        sample.height < -0.10f || sample.height > mounting_height_ + 0.10f) {
      reset();
      return;
    }

    if (last_) {
      const uint32_t gap = now - last_->time;
      if (slot != slot_ || sample.distance_to(*last_) > 0.50f || gap > GROUND_GAP_MS) {
        reset();
      } else if (gap < SAMPLE_MS) {
        return;
      } else if (gap >= GAP_MS) {
        // Resume the low timer only when fresh nearby data still shows a low person.
        if (sample.height > low_height_ || last_->height > low_height_)
          ground_.reset();
        clear_motion_();
      }
    }

    last_ = sample;
    slot_ = slot;
    samples_.push(sample);
    if (samples_.size < 3)
      return;

    Sample filtered = sample;
    const auto *latest = samples_.values.data() + samples_.size - 3;
    std::array<float, 3> heights{latest[0].height, latest[1].height, latest[2].height};
    std::sort(heights.begin(), heights.end());
    height_ = filtered.height = heights[1];

    if (filtered.height <= low_height_)
      observe_low_(filtered);
    else
      observe_above_(filtered);
  }

 private:
  static constexpr uint32_t SAMPLE_MS = 175;
  static constexpr uint32_t GAP_MS = 700;
  static constexpr uint32_t GROUND_GAP_MS = 1500;

  struct Sample {
    uint32_t time;
    float x, y, height;

    float distance_to(const Sample &other) const { return std::hypot(x - other.x, y - other.y); }
  };

  struct History {
    std::array<Sample, 12> values{};
    size_t size{0};

    void push(const Sample &sample) {
      if (size == values.size()) {
        std::move(values.begin() + 1, values.end(), values.begin());
        --size;
      }
      values[size++] = sample;
    }
  };

  void clear_motion_() {
    samples_.size = elevated_.size = 0;
    reference_.reset();
    fast_low_.reset();
  }

  void observe_above_(const Sample &sample) {
    ground_.reset();
    fast_low_.reset();
    state_ = FallState::TRACKING;
    if (sample.height < std::max(0.60f, low_height_ + 0.18f)) {
      elevated_.size = 0;
      return;
    }
    elevated_.push(sample);
    if (sample.time - elevated_.values[0].time < 800)
      return;

    std::array<float, 12> heights{};
    for (size_t i = 0; i < elevated_.size; ++i)
      heights[i] = elevated_.values[i].height;
    auto end = heights.begin() + elevated_.size;
    std::sort(heights.begin(), end);
    if (*(end - 1) - heights[0] <= 0.16f) {
      reference_ = sample;
      reference_->height = (heights[(elevated_.size - 1) / 2] + heights[elevated_.size / 2]) / 2;
    }
  }

  void observe_low_(const Sample &sample) {
    elevated_.size = 0;
    if (!ground_)
      ground_ = sample;
    if (sample.distance_to(*ground_) > 0.80f) {
      reset();
      return;
    }
    if (!fast_low_ && reference_ && sample.time - reference_->time <= 1000 &&
        reference_->height - sample.height >= 0.32f && sample.distance_to(*reference_) <= 0.80f &&
        has_descent_steps_(*reference_)) {
      fast_low_ = sample;
    }
    if (fast_low_) {
      state_ = sample.time - fast_low_->time >= fall_hold_ms_
                   ? FallState::POSSIBLE_FALL : FallState::CHECKING;
    } else {
      state_ = sample.time - ground_->time >= ground_hold_ms_
                   ? FallState::PROLONGED_LOW : FallState::LOW;
    }
  }

  bool has_descent_steps_(const Sample &reference) const {
    unsigned steps = 0;
    for (size_t i = 1; i < samples_.size; ++i) {
      const auto &previous = samples_.values[i - 1];
      const auto &next = samples_.values[i];
      // Unsigned subtraction also handles millis() wrapping.
      if (samples_.values[samples_.size - 1].time - previous.time <=
              samples_.values[samples_.size - 1].time - reference.time + 350 &&
          next.time - previous.time <= 450 && previous.height - next.height >= 0.07f)
        ++steps;
    }
    return steps >= 2;
  }

  float mounting_height_, low_height_;
  uint32_t fall_hold_ms_, ground_hold_ms_;
  FallState state_{FallState::WAITING};
  float height_{NAN};
  uint8_t slot_{0};
  History samples_, elevated_;
  std::optional<Sample> last_, reference_, ground_, fast_low_;
};

}  // namespace esphome::ld6002b_fall
