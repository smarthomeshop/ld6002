#include "fall_component.h"

namespace esphome::ld6002b_fall {

void FallComponent::setup() {
  count_->add_on_raw_state_callback([this](float count) {
    if (count != 1.0f) {
      detector_.reset();
      publish_();
    }
  });
  for (uint8_t slot = 0; slot < targets_.size(); ++slot) {
    const auto &target = targets_[slot];
    if (target.z == nullptr)
      continue;
    target.z->add_on_raw_state_callback([this, slot](float z) {
      // The native driver sets count before XYZ and publishes Z after X and Y.
      // NaN also clears unused slots, so only finite Z values start a sample.
      if (!top_() || count_->get_raw_state() != 1.0f || !std::isfinite(z))
        return;
      const auto &axes = targets_[slot];
      detector_.observe(millis(), slot, axes.x->get_raw_state(), axes.y->get_raw_state(), z);
      publish_();
    });
  }
  publish_();
}

void FallComponent::loop() {
  if (top_()) {
    detector_.tick(millis());
  } else {
    detector_.reset();
  }
  publish_();
}

const char *FallComponent::state_name() const {
  switch (detector_.state()) {
    case FallState::TRACKING: return "tracking";
    case FallState::LOW: return "low";
    case FallState::CHECKING: return "checking";
    case FallState::PROLONGED_LOW: return "ground";
    case FallState::POSSIBLE_FALL: return "suspected";
    default: return "unknown";
  }
}

void FallComponent::publish_() {
  const auto state = detector_.state();
  if (published_ == state)
    return;
  published_ = state;
  possible_->publish_state(state == FallState::POSSIBLE_FALL);
  low_->publish_state(state == FallState::PROLONGED_LOW);
  if (status_ != nullptr)
    status_->publish_state(state_name());
}

}  // namespace esphome::ld6002b_fall
