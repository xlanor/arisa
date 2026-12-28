#include <arisa/interaction/spatial_search.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace arisa::interaction {

auto SpatialSearch::Score::beats(const Score& other) const noexcept -> bool {
  if (std::abs(gap - other.gap) > edge_tolerance) {
    return gap < other.gap;
  }
  return drift + edge_tolerance < other.drift;
}

auto SpatialSearch::facing(const composition::Rect& rect,
                           composition::MoveCommandDirection direction) noexcept
    -> Reach {
  const float right = rect.x + rect.width;
  const float bottom = rect.y + rect.height;
  switch (direction) {
    case composition::MoveCommandDirection::right:
      return Reach{
          .near = rect.x, .far = right, .start = rect.y, .end = bottom};
    case composition::MoveCommandDirection::left:
      return Reach{
          .near = -right, .far = -rect.x, .start = rect.y, .end = bottom};
    case composition::MoveCommandDirection::down:
      return Reach{
          .near = rect.y, .far = bottom, .start = rect.x, .end = right};
    case composition::MoveCommandDirection::up:
      return Reach{
          .near = -bottom, .far = -rect.y, .start = rect.x, .end = right};
  }
  return Reach{};
}

auto SpatialSearch::qualifies(const composition::Rect& from,
                              composition::MoveCommandDirection direction,
                              const composition::Rect& candidate) noexcept
    -> bool {
  const Reach origin = facing(from, direction);
  const Reach target = facing(candidate, direction);
  const float shared =
      std::min(origin.end, target.end) - std::max(origin.start, target.start);
  return shared > edge_tolerance && target.far > origin.far + edge_tolerance;
}

auto SpatialSearch::score(const composition::Rect& from,
                          composition::MoveCommandDirection direction,
                          const composition::Rect& candidate) noexcept
    -> Score {
  const Reach origin = facing(from, direction);
  const Reach target = facing(candidate, direction);
  const float shared_middle = (std::max(origin.start, target.start) +
                               std::min(origin.end, target.end)) *
                              0.5F;
  const float middle = (origin.start + origin.end) * 0.5F;
  return Score{.gap = std::max(target.near - origin.far, 0.0F),
               .drift = std::abs(shared_middle - middle)};
}

auto SpatialSearch::nearest(const composition::Rect& from,
                            composition::MoveCommandDirection direction,
                            std::span<const composition::Rect> candidates)
    -> std::optional<std::size_t> {
  std::optional<std::size_t> best;
  Score best_score{};
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    if (!qualifies(from, direction, candidates[index])) {
      continue;
    }
    const Score current = score(from, direction, candidates[index]);
    if (!best.has_value() || current.beats(best_score)) {
      best = index;
      best_score = current;
    }
  }
  return best;
}

auto SpatialSearch::closest(const composition::Rect& from,
                            composition::MoveCommandDirection direction,
                            std::span<const composition::Rect> candidates)
    -> std::optional<std::size_t> {
  const Reach origin = facing(from, direction);
  std::optional<std::size_t> best;
  Score best_score{};
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    const Reach target = facing(candidates[index], direction);
    if (target.far <= origin.far + edge_tolerance) {
      continue;
    }
    const Score current{.gap = std::max(target.near - origin.far, 0.0F),
                        .drift = std::max({target.start - origin.end,
                                           origin.start - target.end, 0.0F})};
    if (!best.has_value() || current.beats(best_score)) {
      best = index;
      best_score = current;
    }
  }
  return best;
}

auto SpatialSearch::extremes(const composition::Rect& of,
                             std::span<const composition::Rect> among) noexcept
    -> Extremes {
  Extremes found;
  for (const composition::Rect& each : among) {
    found.left = found.left && each.x >= of.x - edge_tolerance;
    found.top = found.top && each.y >= of.y - edge_tolerance;
    found.right =
        found.right && each.x + each.width <= of.x + of.width + edge_tolerance;
    found.bottom = found.bottom &&
                   each.y + each.height <= of.y + of.height + edge_tolerance;
  }
  return found;
}

}
