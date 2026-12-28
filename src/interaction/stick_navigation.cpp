#include <interaction/stick_navigation.hpp>

#include <cmath>

namespace arisa::interaction {

auto StickNavigation::dominant(provider::Stick stick) noexcept
    -> composition::MoveCommandDirection {
  if (std::abs(stick.x) > std::abs(stick.y)) {
    return stick.x >= 0.0F ? composition::MoveCommandDirection::right
                           : composition::MoveCommandDirection::left;
  }
  return stick.y >= 0.0F ? composition::MoveCommandDirection::up
                         : composition::MoveCommandDirection::down;
}

auto StickNavigation::update(provider::Stick stick,
                             const provider::NavigationTuning& tuning)
    -> std::optional<composition::MoveCommandDirection> {
  const float magnitude = std::hypot(stick.x, stick.y);
  if (std::isfinite(magnitude) && magnitude > tuning.stick_engage) {
    held_ = dominant(stick);
  } else {
    held_.reset();
  }
  return held_;
}

}
