#include <arisa/interaction/spatial_search.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace arisa::interaction {

auto SpatialSearch::Score::beats(const Score& other) const noexcept -> bool {
  if (gap != other.gap) {
    return gap < other.gap;
  }
  if (section != other.section) {
    return section;
  }
  if (distance != other.distance) {
    return distance < other.distance;
  }
  if (previous != other.previous) {
    return previous;
  }
  return start < other.start;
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
                          const Candidate& candidate) noexcept -> Score {
  const Reach origin = facing(from, direction);
  const Reach target = facing(candidate.frame, direction);
  const float shared_middle = (std::max(origin.start, target.start) +
                               std::min(origin.end, target.end)) *
                              0.5F;
  const float middle = (origin.start + origin.end) * 0.5F;
  const float edge =
      candidate.section ? target.far : std::max(target.near, origin.far);
  return Score{.gap = std::round(edge - origin.far),
               .distance = std::round(
                   std::hypot(edge - origin.far, shared_middle - middle)),
               .start = target.start,
               .section = candidate.section,
               .previous = candidate.previous};
}

auto SpatialSearch::nearest(const composition::Rect& from,
                            composition::MoveCommandDirection direction,
                            std::span<const composition::Rect> candidates)
    -> std::optional<std::size_t> {
  std::vector<Candidate> plain;
  plain.reserve(candidates.size());
  for (const composition::Rect& frame : candidates) {
    plain.push_back(Candidate{.frame = frame});
  }
  return nearest(from, direction, std::span<const Candidate>{plain});
}

auto SpatialSearch::nearest(const composition::Rect& from,
                            composition::MoveCommandDirection direction,
                            std::span<const Candidate> candidates)
    -> std::optional<std::size_t> {
  std::optional<std::size_t> best;
  Score best_score{};
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    if (!qualifies(from, direction, candidates[index].frame)) {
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
  float best_gap = 0.0F;
  float best_drift = 0.0F;
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    const Reach target = facing(candidates[index], direction);
    if (target.far <= origin.far + edge_tolerance) {
      continue;
    }
    const float gap = std::max(target.near - origin.far, 0.0F);
    const float drift =
        std::max({target.start - origin.end, origin.start - target.end, 0.0F});
    const bool nearer = std::abs(gap - best_gap) > edge_tolerance
                            ? gap < best_gap
                            : drift + edge_tolerance < best_drift;
    if (!best.has_value() || nearer) {
      best = index;
      best_gap = gap;
      best_drift = drift;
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
