#include <arisa/composition/move_command_direction.hpp>
#include <arisa/composition/rect.hpp>
#include <arisa/interaction/spatial_search.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace arisa::interaction {

using composition::MoveCommandDirection;
using composition::Rect;

class SpatialSearchTest : public ::testing::Test {
 protected:
  static auto grid() -> std::vector<Rect> {
    std::vector<Rect> cells;
    for (int row = 0; row < 3; ++row) {
      for (int column = 0; column < 3; ++column) {
        cells.push_back(Rect{.x = static_cast<float>(column) * 110.0F,
                             .y = static_cast<float>(row) * 60.0F,
                             .width = 100.0F,
                             .height = 50.0F});
      }
    }
    return cells;
  }

  static auto without(std::vector<Rect> cells, std::size_t index)
      -> std::vector<Rect> {
    cells.erase(cells.begin() + static_cast<std::ptrdiff_t>(index));
    return cells;
  }
};

TEST_F(SpatialSearchTest, GridMovesToTheAdjacentCellInEachDirection) {
  const std::vector<Rect> cells = grid();
  const Rect centre = cells[4];
  EXPECT_EQ(SpatialSearch::nearest(centre, MoveCommandDirection::right, cells),
            5U);
  EXPECT_EQ(SpatialSearch::nearest(centre, MoveCommandDirection::left, cells),
            3U);
  EXPECT_EQ(SpatialSearch::nearest(centre, MoveCommandDirection::up, cells),
            1U);
  EXPECT_EQ(SpatialSearch::nearest(centre, MoveCommandDirection::down, cells),
            7U);
}

TEST_F(SpatialSearchTest, EdgesHaveNoCandidate) {
  const std::vector<Rect> cells = grid();
  EXPECT_FALSE(
      SpatialSearch::nearest(cells[0], MoveCommandDirection::left, cells)
          .has_value());
  EXPECT_FALSE(SpatialSearch::nearest(cells[0], MoveCommandDirection::up, cells)
                   .has_value());
  EXPECT_FALSE(
      SpatialSearch::nearest(cells[8], MoveCommandDirection::right, cells)
          .has_value());
  EXPECT_FALSE(
      SpatialSearch::nearest(cells[8], MoveCommandDirection::down, cells)
          .has_value());
}

TEST_F(SpatialSearchTest, UnevenRowsPreferTheMostAlignedCell) {
  const std::vector<Rect> top{
      Rect{.x = 0.0F, .y = 0.0F, .width = 200.0F, .height = 40.0F},
      Rect{.x = 210.0F, .y = 0.0F, .width = 100.0F, .height = 40.0F},
      Rect{.x = 320.0F, .y = 0.0F, .width = 100.0F, .height = 40.0F}};
  const Rect wide{.x = 110.0F, .y = 50.0F, .width = 300.0F, .height = 40.0F};
  EXPECT_EQ(SpatialSearch::nearest(wide, MoveCommandDirection::up, top), 1U);
  const Rect narrow{.x = 0.0F, .y = 50.0F, .width = 60.0F, .height = 40.0F};
  EXPECT_EQ(SpatialSearch::nearest(narrow, MoveCommandDirection::up, top), 0U);
}

TEST_F(SpatialSearchTest, AlignedCandidatesBeatCloserDiagonalOnes) {
  const Rect from{.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 40.0F};
  const std::vector<Rect> candidates{
      Rect{.x = 120.0F, .y = 50.0F, .width = 100.0F, .height = 40.0F},
      Rect{.x = 600.0F, .y = 0.0F, .width = 100.0F, .height = 40.0F}};
  EXPECT_EQ(
      SpatialSearch::nearest(from, MoveCommandDirection::right, candidates),
      1U);
}

TEST_F(SpatialSearchTest, NothingBesideTheItemMeansNoMove) {
  const Rect from{.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 40.0F};
  const std::vector<Rect> candidates{
      Rect{.x = 120.0F, .y = 50.0F, .width = 100.0F, .height = 40.0F},
      Rect{.x = 100.0F, .y = 50.0F, .width = 100.0F, .height = 40.0F}};
  EXPECT_FALSE(
      SpatialSearch::nearest(from, MoveCommandDirection::right, candidates)
          .has_value());
  EXPECT_FALSE(
      SpatialSearch::nearest(from, MoveCommandDirection::down, candidates)
          .has_value());
}

TEST_F(SpatialSearchTest, NearerOverlappingRowBeatsACentredFartherOne) {
  const Rect segmented{.x = 0.0F, .y = 0.0F, .width = 300.0F, .height = 32.0F};
  const std::vector<Rect> candidates{
      Rect{.x = 0.0F, .y = 96.0F, .width = 300.0F, .height = 40.0F},
      Rect{.x = 170.0F, .y = 44.0F, .width = 130.0F, .height = 36.0F}};
  EXPECT_EQ(
      SpatialSearch::nearest(segmented, MoveCommandDirection::down, candidates),
      1U);
}

TEST_F(SpatialSearchTest, ClosestTakesTheNearestEdgeThenTheSmallestDrift) {
  const Rect from{.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 40.0F};
  const std::vector<Rect> candidates{
      Rect{.x = 300.0F, .y = 50.0F, .width = 50.0F, .height = 40.0F},
      Rect{.x = 200.0F, .y = 500.0F, .width = 50.0F, .height = 40.0F},
      Rect{.x = 200.0F, .y = 300.0F, .width = 50.0F, .height = 40.0F}};
  EXPECT_EQ(
      SpatialSearch::closest(from, MoveCommandDirection::right, candidates),
      2U);
  EXPECT_FALSE(SpatialSearch::closest(from, MoveCommandDirection::right, {})
                   .has_value());
}

TEST_F(SpatialSearchTest, GapsWithinHalfAPointTie) {
  const Rect from{.x = 0.0F, .y = 0.0F, .width = 300.0F, .height = 50.0F};
  const std::array candidates{
      Rect{.x = 0.0F, .y = 60.0F, .width = 60.0F, .height = 50.0F},
      Rect{.x = 120.0F, .y = 60.4F, .width = 60.0F, .height = 50.0F}};
  EXPECT_EQ(
      SpatialSearch::nearest(from, MoveCommandDirection::down, candidates), 1U);
}

TEST_F(SpatialSearchTest, ExactTiesReturnToThePreviousItemThenTheLeadingOne) {
  const Rect from{.x = 100.0F, .y = 0.0F, .width = 100.0F, .height = 50.0F};
  std::array candidates{
      SpatialSearch::Candidate{
          .frame = {.x = 160.0F, .y = 60.0F, .width = 80.0F, .height = 50.0F}},
      SpatialSearch::Candidate{
          .frame = {.x = 60.0F, .y = 60.0F, .width = 80.0F, .height = 50.0F}}};
  const auto landed = [&] {
    return SpatialSearch::nearest(
        from, MoveCommandDirection::down,
        std::span<const SpatialSearch::Candidate>{candidates});
  };
  EXPECT_EQ(landed(), 1U);
  candidates[0].previous = true;
  EXPECT_EQ(landed(), 0U);
}

TEST_F(SpatialSearchTest, SectionsRankByTheirFarEdge) {
  const Rect from{.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 50.0F};
  const std::array candidates{
      SpatialSearch::Candidate{
          .frame = {.x = 0.0F, .y = 60.0F, .width = 100.0F, .height = 300.0F},
          .section = true},
      SpatialSearch::Candidate{
          .frame = {.x = 0.0F, .y = 200.0F, .width = 100.0F, .height = 50.0F}}};
  EXPECT_EQ(SpatialSearch::nearest(
                from, MoveCommandDirection::down,
                std::span<const SpatialSearch::Candidate>{candidates}),
            1U);
}

TEST_F(SpatialSearchTest, OverlappingFramesStillProgress) {
  const Rect from{.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 50.0F};
  const std::vector<Rect> candidates{
      Rect{.x = 80.0F, .y = 0.0F, .width = 100.0F, .height = 50.0F}};
  EXPECT_EQ(
      SpatialSearch::nearest(from, MoveCommandDirection::right, candidates),
      0U);
  EXPECT_FALSE(
      SpatialSearch::nearest(from, MoveCommandDirection::left, candidates)
          .has_value());
}

class UIKitFocusReferenceTest : public ::testing::Test {
 protected:
  struct Layout {
    std::vector<std::string> names;
    std::vector<Rect> frames;
  };

  static auto fields(const std::string& line) -> std::vector<std::string> {
    std::vector<std::string> parts;
    std::istringstream stream{line};
    for (std::string part; std::getline(stream, part, '\t');) {
      parts.push_back(part);
    }
    return parts;
  }

  static auto direction(std::string_view name) -> MoveCommandDirection {
    if (name == "up") {
      return MoveCommandDirection::up;
    }
    if (name == "down") {
      return MoveCommandDirection::down;
    }
    return name == "left" ? MoveCommandDirection::left
                          : MoveCommandDirection::right;
  }

  static auto index_of(const Layout& layout, const std::string& name)
      -> std::size_t {
    return static_cast<std::size_t>(std::ranges::find(layout.names, name) -
                                    layout.names.begin());
  }

  static auto named(const Layout& layout, std::optional<std::size_t> pick)
      -> std::string {
    return pick.has_value() ? layout.names[*pick] : "-";
  }

  static auto landing(const Layout& layout, const std::string& from,
                      MoveCommandDirection direction) -> std::string {
    return named(
        layout, SpatialSearch::nearest(layout.frames.at(index_of(layout, from)),
                                       direction, layout.frames));
  }

  static auto entering(Layout layout, const std::string& from,
                       MoveCommandDirection direction) -> std::string {
    const std::size_t at = index_of(layout, from);
    const Rect source = layout.frames.at(at);
    layout.names.erase(layout.names.begin() + static_cast<std::ptrdiff_t>(at));
    layout.frames.erase(layout.frames.begin() +
                        static_cast<std::ptrdiff_t>(at));
    return named(layout,
                 SpatialSearch::closest(source, direction, layout.frames));
  }
};

TEST_F(UIKitFocusReferenceTest, EveryRecordedMoveLandsWhereUIKitLands) {
  std::ifstream recorded{ARISA_UIKIT_FOCUS};
  ASSERT_TRUE(recorded.is_open());
  std::map<std::string, Layout> layouts;
  std::size_t moves = 0;
  std::size_t entries = 0;
  for (std::string line; std::getline(recorded, line);) {
    const std::vector<std::string> parts = fields(line);
    if (parts.at(0) == "item") {
      Layout& layout = layouts[parts.at(1)];
      layout.names.push_back(parts.at(2));
      layout.frames.push_back(Rect{.x = std::stof(parts.at(3)),
                                   .y = std::stof(parts.at(4)),
                                   .width = std::stof(parts.at(5)),
                                   .height = std::stof(parts.at(6))});
      continue;
    }
    if (parts.at(0) == "scroll" || parts.at(0) == "panel" ||
        parts.at(0) == "step") {
      continue;
    }
    if (parts.at(0) == "land") {
      ++entries;
      EXPECT_EQ(entering(layouts.at(parts.at(1)), parts.at(2),
                         direction(parts.at(3))),
                parts.at(4))
          << line;
      continue;
    }
    ++moves;
    EXPECT_EQ(
        landing(layouts.at(parts.at(1)), parts.at(2), direction(parts.at(3))),
        parts.at(4))
        << line;
  }
  EXPECT_GT(moves, 5000U);
  EXPECT_EQ(entries, 90U);
}

}
