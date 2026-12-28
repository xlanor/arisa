#pragma once

#include <array>
#include <chrono>

namespace arisa::provider {

struct NavigationTuning {
  std::array<std::chrono::milliseconds, 4> repeat_delays{
      std::chrono::milliseconds{500}, std::chrono::milliseconds{200},
      std::chrono::milliseconds{150}, std::chrono::milliseconds{100}};
  std::chrono::milliseconds stick_repeat_delay{300};
  std::chrono::milliseconds stick_repeat_slowest{100};
  std::chrono::milliseconds stick_repeat_fastest{50};
  std::chrono::milliseconds stick_quickens_after{750};
  std::chrono::milliseconds stick_quickest_after{2000};
  std::chrono::milliseconds long_press{500};
  float stick_engage{0.6F};
  float scroll_speed{1600.0F};

  friend constexpr auto operator==(const NavigationTuning&,
                                   const NavigationTuning&) -> bool = default;
};

}
