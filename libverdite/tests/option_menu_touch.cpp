// The option menu's rows for a finger (verdite/option_menu.h), and the model's moves behind them.
#include <verdite/option_menu.h>

#include <doctest/doctest.h>

#include <string>

using namespace verdite;

namespace {

struct Game {
    double quality = 0;
    double corner = 0;
    double size = 1;
    double scale = 1;
    int scale_sets = 0;
    bool size_enabled = true;
};

OptionRow choice_row(const char *id, double &value, std::vector<OptionChoice> choices) {
    OptionRow row;
    row.id = id;
    row.kind = OptionKind::Choice;
    row.label = id;
    row.choices = std::move(choices);
    row.get = [&value] { return OptionValue(value); };
    row.set = [&value](const OptionValue &v) { value = std::get<double>(v); };
    return row;
}

OptionTable make_table(Game &game) {
    OptionRow quality = choice_row("quality", game.quality, {{0.0, "Off"}, {1.0, "On"}});
    quality.help = "Better & slower.";
    OptionRow corner = choice_row(
        "corner", game.corner, {{0.0, "Bottom left"}, {1.0, "Bottom right"}, {2.0, "Top right"}});
    OptionRow size;
    size.id = "size";
    size.kind = OptionKind::Number;
    size.label = "Size";
    size.min = 0.5;
    size.max = 1.5;
    size.step = 0.25;
    size.format = "%.2fx";
    size.get = [&game] { return OptionValue(game.size); };
    size.set = [&game](const OptionValue &v) { game.size = std::get<double>(v); };
    size.state = [&game] { return OptionState{true, game.size_enabled, ""}; };
    OptionRow scale = size;
    scale.id = "scale";
    scale.settle = true;
    scale.state = nullptr;
    scale.get = [&game] { return OptionValue(game.scale); };
    scale.set = [&game](const OptionValue &v) {
        game.scale = std::get<double>(v);
        ++game.scale_sets;
    };
    return OptionTable({{"Page", {{"First", {quality, corner}}, {"", {size}}, {"Last", {scale}}}}});
}

bool has(const std::string &text, const char *part) {
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("touch rows: each kind has its control and its help") {
    Game game;
    OptionTable table = make_table(game);
    OptionMenu menu(table, 0, nullptr);
    MenuModel model(menu);
    model.open_at(0);
    const std::string rml = menu.touch_rows_rml(model, 0, 0);
    CHECK(has(rml, "<about>Better &amp; slower.</about>"));
    CHECK(has(rml, "<pick data-action=\"pick\" data-value=\"1:0\" class=\"chosen\">Off</pick>"));
    CHECK(has(rml, "<value>Bottom left</value><more/>")); // too long for its row
    CHECK(
        has(rml,
            "<slider data-slide=\"slide\" data-value=\"3\"><track><fill style=\"width: 50.0%\"/>"));
    CHECK(menu.section_titles(0) == std::vector<std::string>{"First", "Last"});
    CHECK(menu.section_titles(5).empty());

    game.size_enabled = false;
    menu.refresh();
    CHECK_FALSE(has(menu.touch_rows_rml(model, 0, 0),
                    "data-value=\"3\"")); // a dimmed slider takes no finger
}

TEST_CASE("touch rows: picking leaves an open list open") {
    Game game;
    OptionTable table = make_table(game);
    OptionMenu menu(table, 0, nullptr);
    MenuModel model(menu);
    model.open_at(0);
    CHECK(menu_press(model, "pick", "1:1"));
    CHECK(game.quality == 1);
    CHECK_FALSE(model.list_open());

    CHECK(menu_press(model, "row", "2"));
    CHECK(model.list_open());
    CHECK(menu_press(model, "pick", "2:2"));
    CHECK(game.corner == 2);
    CHECK(model.list_open());
    CHECK(has(menu.choices_rml(model, 0, 0),
              "class=\"highlighted chosen\"><radio><dot/></radio>Top right</choice>"));
    model.press_pick(2, 7); // no such choice
    model.press_pick(3, 0); // not a choice
    model.press_pick(99, 0);
    CHECK(game.corner == 2);
    CHECK_FALSE(menu_press(model, "pick", "2"));
}

TEST_CASE("touch rows: a slider places a number on its steps") {
    Game game;
    OptionTable table = make_table(game);
    OptionMenu menu(table, 0, nullptr);
    MenuModel model(menu);
    model.open_at(0);
    CHECK(menu_slide(model, "slide", "3", 0.80, SlideStep::Moving));
    CHECK(game.size == doctest::Approx(1.25));
    CHECK(model.row() == 3);
    CHECK(menu_slide(model, "slide", "3", 7, SlideStep::Done));
    CHECK(game.size == doctest::Approx(1.5));
    CHECK_FALSE(menu_slide(model, "slide", "x", 0, SlideStep::Done));
    CHECK_FALSE(menu_slide(model, "other", "3", 0, SlideStep::Done));
    menu_slide(model, "slide", "1", 1, SlideStep::Done); // a choice has no slider
    CHECK(game.quality == 0);
    game.size_enabled = false;
    menu.refresh();
    menu.place("size", 0, SlideStep::Done);
    CHECK(game.size == doctest::Approx(1.5));
}

TEST_CASE("touch rows: a settling number shows its value and is set when let go") {
    Game game;
    OptionTable table = make_table(game);
    OptionMenu menu(table, 0, nullptr);
    menu.place("scale", 1, SlideStep::Moving);
    CHECK(game.scale_sets == 0);
    menu.refresh();
    REQUIRE(menu.find("scale") != nullptr);
    CHECK(std::get<double>(menu.find("scale")->value) == doctest::Approx(1.5));
    menu.place("scale", 1, SlideStep::Done);
    CHECK(game.scale_sets == 1);
    CHECK(game.scale == doctest::Approx(1.5));
    CHECK(menu.find("nope") == nullptr);
}
