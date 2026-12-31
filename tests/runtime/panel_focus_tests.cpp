#include <arisa/components/hstack.hpp>
#include <arisa/components/scroll_view.hpp>
#include <arisa/components/vstack.hpp>
#include <arisa/components/zstack.hpp>
#include <arisa/composition/component.hpp>
#include <arisa/composition/context.hpp>
#include <arisa/composition/element.hpp>
#include <arisa/composition/focus_state.hpp>
#include <arisa/composition/overlay_input.hpp>
#include <arisa/composition/overlay_layer.hpp>
#include <arisa/composition/rect.hpp>
#include <arisa/composition/state_handle.hpp>
#include <arisa/composition/state_key.hpp>
#include <arisa/provider/headless/headless_factory.hpp>
#include <arisa/provider/input/buttons.hpp>
#include <arisa/runtime/overlays.hpp>
#include <arisa/theme/colour.hpp>
#include <arisa/theme/space.hpp>

#include <focus_fixture.hpp>

#include <gtest/gtest.h>

#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace arisa::runtime {

using composition::Element;
using provider::Button;

class PanelFocusTest : public FocusFixture {
 protected:
  using Flag = composition::StateHandle<bool>;

  struct Scene {
    std::function<Element(composition::Context&)> build;
  };

  class Stage final : public composition::Component {
   public:
    explicit Stage(Scene* scene) noexcept : scene_(scene) {}

    auto operator==(const Stage&) const -> bool = default;

    auto body(composition::Context& context) const -> Element override {
      return scene_->build(context);
    }

   private:
    Scene* scene_;
  };

  struct Placed {
    std::string name;
    composition::Rect frame{};
  };

  struct Recorded {
    std::vector<Placed> page;
    std::vector<Placed> controls;
    composition::Rect panel{};
    std::vector<std::vector<std::string>> steps;
  };

  using Choice = decltype(std::declval<composition::Context&>().state(
      std::declval<const composition::FocusState<std::string>&>()));

  static constexpr composition::FocusState<std::string> chosen_key{"chosen"};
  static constexpr composition::StateKey<bool> first_key{"first", false};
  static constexpr composition::StateKey<bool> second_key{"second", false};
  static constexpr composition::StateKey<bool> swapped_key{"swapped", false};

  static auto placed(Element content, float x, float y) -> Element {
    return components::ZStack(std::move(content))
        .padding(theme::Insets{.top = y, .leading = x});
  }

  static auto corner(std::vector<Element> children) -> Element {
    return components::ZStack(
        components::ZStackOptions{.alignment =
                                      composition::Alignment::top_leading},
        std::move(children));
  }

  static auto page() -> std::vector<Element> {
    std::vector<Element> rows;
    for (int index = 0; index < 8; ++index) {
      rows.push_back(placed(button(std::format("g{}", index), 300.0F), 20.0F,
                            20.0F + (70.0F * static_cast<float>(index))));
    }
    return rows;
  }

  static auto panel(const std::string& prefix, float x, float y) -> Element {
    return placed(components::VStack(button(prefix + "0"), button(prefix + "1"))
                      .frame({.width = 400.0F, .height = 200.0F})
                      .background(theme::ColourRole::surface),
                  x, y);
  }

  static void walk(provider::headless::HeadlessProviderFactory& providers,
                   Application& application, Button button,
                   const std::vector<std::string>& landings) {
    for (const std::string& landing : landings) {
      press(providers, application, button);
      EXPECT_EQ(focused_key(application), landing);
    }
  }

  static void set(Application& application, const std::optional<Flag>& flag,
                  bool value) {
    flag->set(value);
    frames(application, 3);
  }

  static auto recorded(const std::vector<std::string>& parts) -> Placed {
    return Placed{.name = parts.at(2),
                  .frame = {.x = std::stof(parts.at(3)),
                            .y = std::stof(parts.at(4)),
                            .width = std::stof(parts.at(5)),
                            .height = std::stof(parts.at(6))}};
  }

  static auto choices(const std::vector<Placed>& items,
                      composition::Rect origin, const Choice& chosen)
      -> std::vector<Element> {
    std::vector<Element> found;
    for (const Placed& item : items) {
      found.push_back(
          placed(button(item.name, item.frame.width, item.frame.height)
                     .focused(chosen, item.name),
                 item.frame.x - origin.x, item.frame.y - origin.y));
    }
    return found;
  }

  static auto direction(const std::string& name) -> Button {
    static const std::map<std::string, Button> buttons{
        {"up", Button::dpad_up},
        {"down", Button::dpad_down},
        {"left", Button::dpad_left},
        {"right", Button::dpad_right}};
    return buttons.at(name);
  }
};

TEST_F(PanelFocusTest, EveryRecordedPressAroundAPanelLandsWhereUIKitLands) {
  std::ifstream source{ARISA_UIKIT_FOCUS};
  ASSERT_TRUE(source.is_open());
  std::map<std::string, Recorded> layouts;
  for (std::string line; std::getline(source, line);) {
    std::istringstream fields{line};
    std::vector<std::string> parts;
    for (std::string part; std::getline(fields, part, '\t');) {
      parts.push_back(part);
    }
    if (!parts.at(1).starts_with("panel_")) {
      continue;
    }
    Recorded& layout = layouts[parts.at(1)];
    if (parts.at(0) == "panel") {
      layout.panel = recorded(parts).frame;
    } else if (parts.at(0) == "step") {
      layout.steps.push_back(parts);
    } else {
      (parts.at(2).starts_with('p') ? layout.controls : layout.page)
          .push_back(recorded(parts));
    }
  }
  ASSERT_EQ(layouts.size(), 8U);
  std::size_t compared = 0;
  for (const auto& [name, layout] : layouts) {
    std::optional<Choice> choice;
    Scene scene{[&](composition::Context& context) {
      choice.emplace(context.state(chosen_key));
      std::vector<Element> children = choices(layout.page, {}, *choice);
      children.push_back(
          placed(corner(choices(layout.controls, layout.panel, *choice))
                     .frame({.width = layout.panel.width,
                             .height = layout.panel.height,
                             .alignment = composition::Alignment::top_leading})
                     .background(theme::ColourRole::surface),
                 layout.panel.x, layout.panel.y));
      return corner(std::move(children));
    }};
    provider::headless::HeadlessProviderFactory providers;
    Application application = start(providers, Stage{&scene});
    for (const std::vector<std::string>& step : layout.steps) {
      choice->set(step.at(2));
      frames(application, 2);
      ASSERT_EQ(focused_key(application), step.at(2));
      press(providers, application, direction(step.at(3)));
      EXPECT_EQ(focused_key(application),
                step.at(4) == "-" ? step.at(2) : step.at(4))
          << name << ' ' << step.at(2) << ' ' << step.at(3);
      ++compared;
    }
  }
  EXPECT_EQ(compared, 1332U);
}

TEST_F(PanelFocusTest, AnAppearingPanelLeavesFocusAloneAndClosingReturnsIt) {
  provider::headless::HeadlessProviderFactory providers;
  std::optional<Flag> shown;
  Scene scene{[&shown](composition::Context& context) {
    shown = context.state(first_key);
    std::vector<Element> rows = page();
    if (shown->get()) {
      rows.push_back(panel("p", 0.0F, 290.0F));
    }
    return corner(std::move(rows));
  }};
  Application application = start(providers, Stage{&scene});
  walk(providers, application, Button::dpad_down, {"g1", "g2", "g3"});
  set(application, shown, true);
  EXPECT_EQ(focused_key(application), "g3");
  walk(providers, application, Button::dpad_down, {"p0", "p1", "g7"});
  walk(providers, application, Button::dpad_up, {"p1", "p0"});
  set(application, shown, false);
  EXPECT_EQ(focused_key(application), "g7");
}

TEST_F(PanelFocusTest, ClosingAPanelYouLeftDoesNotMoveFocus) {
  provider::headless::HeadlessProviderFactory providers;
  std::optional<Flag> shown;
  Scene scene{[&shown](composition::Context& context) {
    shown = context.state(first_key);
    std::vector<Element> rows = page();
    if (shown->get()) {
      rows.push_back(panel("p", 0.0F, 290.0F));
    }
    return corner(std::move(rows));
  }};
  Application application = start(providers, Stage{&scene});
  set(application, shown, true);
  walk(providers, application, Button::dpad_down,
       {"g1", "g2", "g3", "p0", "p1", "g7"});
  set(application, shown, false);
  EXPECT_EQ(focused_key(application), "g7");
}

TEST_F(PanelFocusTest, StackedPanelsUnwindOneAtATime) {
  provider::headless::HeadlessProviderFactory providers;
  std::optional<Flag> lower;
  std::optional<Flag> upper;
  Scene scene{[&](composition::Context& context) {
    lower = context.state(first_key);
    upper = context.state(second_key);
    std::vector<Element> rows = page();
    if (lower->get()) {
      rows.push_back(panel("p", 0.0F, 80.0F));
    }
    if (upper->get()) {
      rows.push_back(panel("q", 0.0F, 290.0F));
    }
    return corner(std::move(rows));
  }};
  Application application = start(providers, Stage{&scene});
  set(application, lower, true);
  set(application, upper, true);
  walk(providers, application, Button::dpad_down, {"p0", "p1", "q0"});
  set(application, upper, false);
  EXPECT_EQ(focused_key(application), "p1");
  set(application, lower, false);
  EXPECT_EQ(focused_key(application), "g0");
}

TEST_F(PanelFocusTest, StackedPanelsClosingTogetherReturnToThePage) {
  provider::headless::HeadlessProviderFactory providers;
  std::optional<Flag> shown;
  Scene scene{[&shown](composition::Context& context) {
    shown = context.state(first_key);
    std::vector<Element> rows = page();
    if (shown->get()) {
      rows.push_back(panel("p", 0.0F, 150.0F));
      rows.push_back(panel("q", 0.0F, 360.0F));
    }
    return corner(std::move(rows));
  }};
  Application application = start(providers, Stage{&scene});
  set(application, shown, true);
  walk(providers, application, Button::dpad_down, {"g1", "p0", "p1", "q0"});
  set(application, shown, false);
  EXPECT_EQ(focused_key(application), "g1");
}

TEST_F(PanelFocusTest, AnOverlaySlidingInIsJudgedByWhereItSettles) {
  provider::headless::HeadlessProviderFactory providers;
  Application application = start(
      providers,
      corner(page()).frame({.max_width = composition::infinity,
                            .max_height = composition::infinity,
                            .alignment = composition::Alignment::top_leading}));
  walk(providers, application, Button::dpad_down, {"g1", "g2"});
  std::optional<OverlayHandle> handle = application.root().overlays().show(
      composition::OverlayLayer::sheet, panel("p", 0.0F, 220.0F),
      OverlayBehaviour{.input = composition::OverlayInput::cooperative,
                       .alignment = composition::Alignment::top_leading});
  frames(application, 3);
  const auto sliding = node_named(application, "p0");
  ASSERT_TRUE(sliding.has_value() && sliding->get().presented().has_value());
  EXPECT_GT(sliding->get().presented()->bounds.y,
            sliding->get().frame().y + 100.0F);
  EXPECT_EQ(focused_key(application), "g2");
  walk(providers, application, Button::dpad_down, {"p0", "p1"});
  handle.reset();
  frames(application, 3);
  EXPECT_EQ(focused_key(application), "g2");
}

TEST_F(PanelFocusTest, AModalClosingAfterItsOpenerWasReplacedStaysInPlace) {
  provider::headless::HeadlessProviderFactory providers;
  std::optional<Flag> swapped;
  Scene scene{[&swapped](composition::Context& context) {
    swapped = context.state(swapped_key);
    std::vector<Element> rows = page();
    if (swapped->get()) {
      rows[5] = placed(button("replacement", 300.0F), 20.0F, 370.0F);
    }
    return corner(std::move(rows));
  }};
  Application application = start(providers, Stage{&scene});
  walk(providers, application, Button::dpad_down,
       {"g1", "g2", "g3", "g4", "g5"});
  std::optional<OverlayHandle> handle = application.root().overlays().show(
      composition::OverlayLayer::dialog, button("dialog"),
      OverlayBehaviour{.input = composition::OverlayInput::modal,
                       .alignment = composition::Alignment::center});
  frames(application, 3);
  EXPECT_EQ(focused_key(application), "dialog");
  set(application, swapped, true);
  handle.reset();
  frames(application, 3);
  EXPECT_EQ(focused_key(application), "replacement");
}

TEST_F(PanelFocusTest, AMenuOverItsPageLetsFocusBackIn) {
  const auto area = [](Element content, float width) {
    return components::ZStack(std::move(content))
        .frame({.width = width,
                .height = 600.0F,
                .alignment = composition::Alignment::top_leading})
        .focus_section();
  };
  std::vector<Element> layers;
  layers.push_back(area(placed(button("card", 200.0F), 260.0F, 20.0F), 600.0F));
  layers.push_back(area(placed(button("stop", 180.0F), 10.0F, 400.0F), 220.0F));
  provider::headless::HeadlessProviderFactory providers;
  Application application = start(providers, corner(std::move(layers)));
  EXPECT_EQ(focused_key(application), "card");
  walk(providers, application, Button::dpad_left, {"stop"});
  walk(providers, application, Button::dpad_right, {"card"});
}

TEST_F(PanelFocusTest, ABarOverAListNeverHidesItsRowsFromTheList) {
  std::vector<Element> rows;
  for (int index = 0; index < 20; ++index) {
    rows.push_back(button(std::format("r{}", index), 300.0F));
  }
  std::vector<Element> layers;
  layers.push_back(components::ScrollView(components::VStack(std::move(rows)))
                       .frame({.width = 320.0F, .height = 400.0F}));
  layers.push_back(placed(components::ZStack()
                              .frame({.width = 320.0F, .height = 130.0F})
                              .background(theme::ColourRole::surface),
                          0.0F, 130.0F));
  provider::headless::HeadlessProviderFactory providers;
  Application application = start(providers, corner(std::move(layers)));
  for (int index = 1; index < 20; ++index) {
    press(providers, application, Button::dpad_down);
    EXPECT_EQ(focused_key(application), std::format("r{}", index));
  }
  for (int index = 18; index >= 0; --index) {
    press(providers, application, Button::dpad_up);
    EXPECT_EQ(focused_key(application), std::format("r{}", index));
  }
}

}
