#include "fall_component.h"

namespace esphome::ld6002b_fall {

bool FallSettings::valid() const {
  return mounting_height_m >= 0.0f && mounting_height_m <= 10.0f && low_height_m >= 0.10f &&
         low_height_m <= 1.0f && fall_hold_ms > 0 && fall_hold_ms <= 3600000 &&
         ground_hold_ms > 0 && ground_hold_ms <= 3600000;
}

void FallComponent::setup() {
  settings_preference_ =
      global_preferences->make_preference<FallSettings>(fnv1_hash("smarthomeshop.ld6002b_fall.settings.v1"));
  FallSettings stored{};
  if (settings_preference_.load(&stored) && stored.valid())
    apply_settings_(stored);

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
      if (!usable_() || count_->get_raw_state() != 1.0f || !std::isfinite(z))
        return;
      const auto &axes = targets_[slot];
      detector_.observe(millis(), slot, axes.x->get_raw_state(), axes.y->get_raw_state(), z);
      publish_();
    });
  }
  ready_ = true;
  publish_();
}

void FallComponent::apply_settings_(FallSettings settings) {
  settings_ = settings;
  detector_ = FallDetector(settings.mounting_height_m, settings.low_height_m,
                           settings.fall_hold_ms, settings.ground_hold_ms);
}

void FallComponent::set_settings(FallSettings settings) {
  if (!settings.valid() || settings == settings_)
    return;
  apply_settings_(settings);
  if (ready_) {
    settings_preference_.save(&settings_);
    publish_();
  }
}

void FallComponent::set_enabled(bool enabled) {
  if (enabled == enabled_)
    return;
  enabled_ = enabled;
  detector_.reset();
  if (ready_)
    publish_();
}

void FallComponent::loop() {
  if (usable_()) {
    detector_.tick(millis());
  } else {
    detector_.reset();
  }
  publish_();
}

const char *FallComponent::state_name() const {
  if (!enabled_)
    return "disabled";
  if (!settings_.calibrated())
    return "setup";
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
  const char *state = state_name();
  if (published_ == state)
    return;
  published_ = state;
  possible_->publish_state(published_ == "suspected");
  low_->publish_state(published_ == "ground");
  if (status_ != nullptr)
    status_->publish_state(state);
}

}  // namespace esphome::ld6002b_fall
