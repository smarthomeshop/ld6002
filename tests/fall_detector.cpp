#include <cassert>
#include <limits>

#include "detector.h"

using esphome::ld6002b_fall::FallDetector;
using esphome::ld6002b_fall::FallState;

static void sample(FallDetector &detector, uint32_t time, float height, uint8_t slot = 0, float x = 0.1f) {
  detector.observe(time, slot, x, 0.0f, 2.35f - height);
}

static void hold(FallDetector &detector, uint32_t start, uint32_t duration, float height, uint8_t slot = 0) {
  for (uint32_t offset = 0; offset <= duration; offset += 200)
    sample(detector, start + offset, height, slot);
}

int main() {
  {
    FallDetector detector(2.35f, 0.42f, 5000, 10000);
    hold(detector, 0, 1200, 1.2f);
    sample(detector, 1400, 0.98f);
    sample(detector, 1600, 0.70f);
    hold(detector, 1800, 5000, 0.35f);
    assert(detector.state() == FallState::CHECKING);
    sample(detector, 7000, 0.35f);
    assert(detector.state() == FallState::POSSIBLE_FALL);
    hold(detector, 7200, 400, 1.2f);
    assert(detector.state() == FallState::TRACKING);
  }

  {
    FallDetector detector(2.35f, 0.42f, 5000, 10000);
    hold(detector, 0, 1200, 1.0f);
    hold(detector, 1400, 5200, 0.35f);
    assert(detector.state() == FallState::LOW);
    hold(detector, 6800, 4800, 0.35f);
    assert(detector.state() == FallState::PROLONGED_LOW);
    detector.tick(12300);
    assert(detector.state() == FallState::WAITING);
    hold(detector, 12600, 600, 0.35f);
    assert(detector.state() == FallState::PROLONGED_LOW);
    detector.tick(14900);
    hold(detector, 15000, 600, 0.35f);
    assert(detector.state() == FallState::LOW);
  }

  {
    FallDetector detector(2.35f, 0.42f, 5000, 10000);
    hold(detector, 0, 1000, 1.2f);
    hold(detector, 1200, 1000, 0.65f);  // Sit or bend above the low threshold.
    assert(detector.state() == FallState::TRACKING);
    for (uint32_t t = 2400; t <= 4000; t += 200)
      sample(detector, t, 0.64f - (t - 2400) * 0.0002f);
    hold(detector, 4200, 10000, 0.32f);
    assert(detector.state() == FallState::PROLONGED_LOW);
    hold(detector, 14400, 400, 0.32f, 2);
    assert(detector.state() == FallState::LOW);
    sample(detector, 15000, 0.32f, 2, 1.0f);
    assert(detector.state() == FallState::WAITING);
  }

  {
    FallDetector detector(2.35f, 0.42f, 5000, 10000);
    hold(detector, std::numeric_limits<uint32_t>::max() - 1000, 10400, 0.35f, 1);
    assert(detector.state() == FallState::PROLONGED_LOW);
    detector.reset();
    assert(detector.state() == FallState::WAITING);
  }
}
