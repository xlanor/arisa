#include <arisa/provider/input/input_tuning.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace arisa::provider {

auto InputTuning::create(float deadzone) noexcept
    -> std::optional<InputTuning> {
  return create(deadzone, NavigationTuning{});
}

auto InputTuning::create(float deadzone, NavigationTuning navigation) noexcept
    -> std::optional<InputTuning> {
  if (!std::isfinite(deadzone) || deadzone < 0.0F || deadzone >= 1.0F) {
    return std::nullopt;
  }
  const bool timed = std::ranges::all_of(navigation.repeat_delays,
                                         [](std::chrono::milliseconds delay) {
                                           return delay.count() > 0;
                                         }) &&
                     navigation.long_press.count() > 0;
  const bool quickens =
      navigation.stick_repeat_delay.count() > 0 &&
      navigation.stick_repeat_fastest.count() > 0 &&
      navigation.stick_repeat_fastest <= navigation.stick_repeat_slowest &&
      navigation.stick_quickens_after.count() >= 0 &&
      navigation.stick_quickens_after < navigation.stick_quickest_after;
  const bool engages = std::isfinite(navigation.stick_engage) &&
                       navigation.stick_engage >= 0.0F &&
                       navigation.stick_engage < 1.0F;
  const bool scrolls =
      std::isfinite(navigation.scroll_speed) && navigation.scroll_speed >= 0.0F;
  if (!timed || !quickens || !engages || !scrolls) {
    return std::nullopt;
  }
  return InputTuning{deadzone, navigation};
}

auto InputTuning::apply(Stick raw) const noexcept -> Stick {
  if (!std::isfinite(raw.x) || !std::isfinite(raw.y)) {
    return {};
  }
  const float magnitude = std::hypot(raw.x, raw.y);
  if (magnitude <= deadzone_) {
    return {};
  }
  const float scaled =
      std::min((magnitude - deadzone_) / (1.0F - deadzone_), 1.0F);
  const float factor = scaled / magnitude;
  return Stick{.x = raw.x * factor, .y = raw.y * factor};
}

}
