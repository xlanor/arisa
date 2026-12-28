#pragma once

#include <arisa/motion/unit_curve.hpp>
#include <arisa/provider/input/navigation_tuning.hpp>

#include <boost/sml.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace arisa::interaction {

template <class... Policies>
class BasicPressTracker {
 public:
  enum class Cadence : std::uint8_t {
    buttons,
    stick,
  };

  struct Events {
    bool pressed{false};
    bool released{false};
    std::uint32_t repeats{0};
    bool long_press{false};
  };

  auto update(bool held, std::chrono::nanoseconds now,
              const provider::NavigationTuning& tuning,
              Cadence cadence = Cadence::buttons) -> Events {
    timing_.events = Events{};
    timing_.tuning = tuning;
    timing_.cadence = cadence;
    if (held && !this->held()) {
      machine_.process_event(Press{.timing = &timing_, .now = now});
    } else if (!held && this->held()) {
      machine_.process_event(Release{.timing = &timing_});
    }
    if (held) {
      machine_.process_event(Elapse{.timing = &timing_, .now = now});
    }
    return timing_.events;
  }

  auto held() const noexcept -> bool {
    return !machine_.is(boost::sml::state<Idle>);
  }

  auto repeating() const noexcept -> bool {
    return machine_.is(boost::sml::state<Repeating>);
  }

 private:
  struct Idle {};
  struct Pressed {};
  struct Repeating {};

  struct Timing {
    std::chrono::nanoseconds pressed_at{0};
    std::chrono::nanoseconds next{0};
    std::size_t repeated{0};
    bool long_fired{false};
    Events events{};
    provider::NavigationTuning tuning{};
    Cadence cadence{Cadence::buttons};

    auto wait(std::chrono::nanoseconds now) const -> std::chrono::nanoseconds {
      if (cadence == Cadence::buttons) {
        return tuning
            .repeat_delays[std::min(repeated, tuning.repeat_delays.size() - 1)];
      }
      if (repeated == 0) {
        return tuning.stick_repeat_delay;
      }
      const std::chrono::duration<double> into =
          now - pressed_at - tuning.stick_quickens_after;
      const std::chrono::duration<double> ramp =
          tuning.stick_quickest_after - tuning.stick_quickens_after;
      const double eased = motion::UnitCurve::ease_in_out.value(
          std::clamp(into / ramp, 0.0, 1.0));
      return std::chrono::duration_cast<std::chrono::nanoseconds>(
          tuning.stick_repeat_slowest -
          (tuning.stick_repeat_slowest - tuning.stick_repeat_fastest) * eased);
    }
  };

  struct Press {
    Timing* timing{nullptr};
    std::chrono::nanoseconds now{0};
  };

  struct Release {
    Timing* timing{nullptr};
  };

  struct Elapse {
    Timing* timing{nullptr};
    std::chrono::nanoseconds now{0};
  };

  struct Table {
    auto operator()() const noexcept {
      using boost::sml::event;
      using boost::sml::state;
      const auto start = [](const Press& press) {
        Timing& timing = *press.timing;
        timing.pressed_at = press.now;
        timing.repeated = 0;
        timing.next = press.now + timing.wait(press.now);
        timing.long_fired = false;
        timing.events.pressed = true;
      };
      const auto finish = [](const Release& release) {
        release.timing->events.released = true;
      };
      const auto due = [](const Elapse& elapse) {
        return elapse.now >= elapse.timing->next;
      };
      const auto advance = [](const Elapse& elapse) {
        Timing& timing = *elapse.timing;
        if (!timing.long_fired &&
            elapse.now - timing.pressed_at >= timing.tuning.long_press) {
          timing.long_fired = true;
          timing.events.long_press = true;
        }
        if (timing.next <= elapse.now) {
          ++timing.events.repeats;
          ++timing.repeated;
          timing.next = elapse.now + timing.wait(elapse.now);
        }
      };
      return boost::sml::make_transition_table(
          *state<Idle> + event<Press> / start = state<Pressed>,
          state<Pressed> + event<Release> / finish = state<Idle>,
          state<Pressed> + event<Elapse>[due] / advance = state<Repeating>,
          state<Pressed> + event<Elapse> / advance,
          state<Repeating> + event<Elapse> / advance,
          state<Repeating> + event<Release> / finish = state<Idle>);
    }
  };

  Timing timing_;
  boost::sml::sm<Table, Policies...> machine_;
};

using PressTracker = BasicPressTracker<>;

}
