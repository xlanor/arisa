#pragma once

#include <arisa/composition/move_command_direction.hpp>
#include <arisa/composition/rect.hpp>

#include <cstddef>
#include <optional>
#include <span>

namespace arisa::interaction {

class SpatialSearch {
 public:
  static constexpr float edge_tolerance = 0.05F;

  struct Extremes {
    bool left{true};
    bool right{true};
    bool top{true};
    bool bottom{true};
  };

  struct Candidate {
    composition::Rect frame{};
    bool section{false};
    bool previous{false};
  };

  static auto extremes(const composition::Rect& of,
                       std::span<const composition::Rect> among) noexcept
      -> Extremes;

  static auto nearest(const composition::Rect& from,
                      composition::MoveCommandDirection direction,
                      std::span<const composition::Rect> candidates)
      -> std::optional<std::size_t>;

  static auto nearest(const composition::Rect& from,
                      composition::MoveCommandDirection direction,
                      std::span<const Candidate> candidates)
      -> std::optional<std::size_t>;

  static auto closest(const composition::Rect& from,
                      composition::MoveCommandDirection direction,
                      std::span<const composition::Rect> candidates)
      -> std::optional<std::size_t>;

  static auto qualifies(const composition::Rect& from,
                        composition::MoveCommandDirection direction,
                        const composition::Rect& candidate) noexcept -> bool;

 private:
  struct Reach {
    float near{0.0F};
    float far{0.0F};
    float start{0.0F};
    float end{0.0F};
  };

  struct Score {
    float gap{0.0F};
    float distance{0.0F};
    float start{0.0F};
    bool section{false};
    bool previous{false};

    auto beats(const Score& other) const noexcept -> bool;
  };

  static auto facing(const composition::Rect& rect,
                     composition::MoveCommandDirection direction) noexcept
      -> Reach;

  static auto score(const composition::Rect& from,
                    composition::MoveCommandDirection direction,
                    const Candidate& candidate) noexcept -> Score;
};

}
