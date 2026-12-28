#include <arisa/components/button.hpp>
#include <arisa/components/for_each.hpp>
#include <arisa/components/hstack.hpp>
#include <arisa/components/text.hpp>
#include <arisa/components/vstack.hpp>
#include <arisa/composition/component.hpp>
#include <arisa/composition/context.hpp>
#include <arisa/composition/element.hpp>
#include <arisa/composition/node.hpp>
#include <arisa/composition/rect.hpp>
#include <arisa/composition/state_handle.hpp>
#include <arisa/composition/state_key.hpp>
#include <arisa/provider/headless/headless_factory.hpp>
#include <arisa/provider/input/buttons.hpp>
#include <arisa/structure/list.hpp>
#include <arisa/structure/section.hpp>

#include <focus_fixture.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace arisa::runtime {

using provider::Button;

class ListFocusTest : public FocusFixture {
 protected:
  struct Record {
    std::optional<composition::StateHandle<int>> selection;
    std::optional<composition::StateHandle<std::vector<int>>> rows;
  };

  class Screen final : public composition::Component {
   public:
    static constexpr composition::StateKey<int> selected{"list-focus-row", 0};
    static inline const composition::StateKey<std::vector<int>> shown{
        "list-focus-rows", std::vector<int>{0, 1, 2, 3, 4}};

    explicit Screen(Record* record) noexcept : record_(record) {}

    auto operator==(const Screen&) const -> bool = default;

    auto body(composition::Context& context) const
        -> composition::Element override {
      const auto selection = context.state(selected);
      const auto rows = context.state(shown);
      record_->selection = selection;
      record_->rows = rows;
      std::vector<composition::Element> beside;
      for (int index = 0; index < 8; ++index) {
        beside.push_back(button(std::format("side{}", index), 100.0F, 36.0F));
      }
      return components::HStack(
          components::HStackOptions{.alignment =
                                        components::VerticalAlignment::top},
          composition::Element{
              structure::List(selection,
                              structure::Section(components::ForEach(
                                  rows.get(), [](int row) { return row; },
                                  [](int row) {
                                    return components::Text(
                                               std::format("Row {}", row))
                                        .tag(row);
                                  })))}
              .frame({.width = 300.0F, .height = 500.0F}),
          components::VStack(std::move(beside)));
    }

   private:
    Record* record_;
  };

  static auto first_text(const composition::Node& node)
      -> std::optional<std::string> {
    if (const auto text = node.content_as<components::Text::Content>()) {
      return std::string{text->get().text()};
    }
    for (const composition::Node& child : node.children()) {
      if (auto found = first_text(child)) {
        return found;
      }
    }
    return std::nullopt;
  }

  static auto focused_text(Application& application) -> std::string {
    const auto focused = application.interaction().focused();
    if (!focused.has_value()) {
      return "none";
    }
    const auto node = application.root().tree().node(*focused);
    return node.has_value() ? first_text(node->get()).value_or("blank")
                            : "gone";
  }

  static auto focused_frame(Application& application) -> composition::Rect {
    return application.root()
        .tree()
        .node(*application.interaction().focused())
        ->get()
        .frame();
  }

  static auto row_of(Application& application) -> int {
    const std::string text = focused_text(application);
    return text.starts_with("Row ") ? std::stoi(text.substr(4)) : -1;
  }

  void drop(Application& application, int row) {
    std::vector<int> rows = record_.rows->get();
    std::erase(rows, row);
    record_.rows->set(std::move(rows));
    frames(application, 4);
  }

  Record record_;
  provider::headless::HeadlessProviderFactory providers_;
};

TEST_F(ListFocusTest, FocusLeavesTheSelectionAloneUntilTheRowIsChosen) {
  Application application = start(providers_, Screen{&record_});
  EXPECT_EQ(row_of(application), 0);
  press(providers_, application, Button::dpad_down);
  press(providers_, application, Button::dpad_down);
  EXPECT_EQ(row_of(application), 2);
  EXPECT_EQ(record_.selection->get(), 0);
  press(providers_, application, Button::a);
  EXPECT_EQ(record_.selection->get(), 2);
}

TEST_F(ListFocusTest, ReturningToAListLandsBesideRatherThanOnTheSelection) {
  Application application = start(providers_, Screen{&record_});
  press(providers_, application, Button::dpad_right);
  ASSERT_EQ(row_of(application), -1);
  press(providers_, application, Button::dpad_down);
  press(providers_, application, Button::dpad_down);
  const composition::Rect side = focused_frame(application);
  press(providers_, application, Button::dpad_left);
  EXPECT_GT(row_of(application), 0);
  EXPECT_EQ(record_.selection->get(), 0);
  const composition::Rect row = focused_frame(application);
  EXPECT_LT(row.y, side.y + side.height);
  EXPECT_GT(row.y + row.height, side.y);
}

TEST_F(ListFocusTest, ADeletedRowHandsFocusToTheRowThatTakesItsPlace) {
  Application application = start(providers_, Screen{&record_});
  press(providers_, application, Button::dpad_down);
  press(providers_, application, Button::dpad_down);
  EXPECT_EQ(row_of(application), 2);
  drop(application, 2);
  EXPECT_EQ(row_of(application), 3);
}

TEST_F(ListFocusTest, DeletingTheLastRowMovesFocusUpOne) {
  Application application = start(providers_, Screen{&record_});
  for (int step = 0; step < 4; ++step) {
    press(providers_, application, Button::dpad_down);
  }
  EXPECT_EQ(row_of(application), 4);
  drop(application, 4);
  EXPECT_EQ(row_of(application), 3);
}

}
