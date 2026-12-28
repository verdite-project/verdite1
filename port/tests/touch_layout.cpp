// A phone's menu and setup (port/ui/res/touch.rml, setup.rml), laid out headless at phone sizes and
// tapped all over: everything to press is on the screen or a scroll away, and large enough for a
// finger.
#include <verdite/option_menu.h>
#include <verdite/ui.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace verdite;

namespace {

class Host final : public ui::ScreenHost {
  public:
    std::vector<std::string> lines;
    double seconds() const override {
        return 0;
    }
    void set_cursor(ui::Cursor) override {}
    void set_clipboard(std::string_view) override {}
    std::string clipboard() const override {
        return {};
    }
    void log(std::string_view line) override {
        lines.emplace_back(line);
    }
};

// What a press at each point of a grid gives: an action and its value to the box it was pressed in.
struct Box {
    int left = 1 << 20, top = 1 << 20, right = 0, bottom = 0;
    int width() const {
        return right - left;
    }
    int height() const {
        return bottom - top;
    }
};
using Pressed = std::map<std::pair<std::string, std::string>, Box>;
constexpr int grid_dp = 4;

struct Size {
    int width_dp, height_dp;
};
constexpr Size sizes[] = {{640, 360}, {800, 360}, {923, 415}, {1280, 800}};

struct Phone {
    Host host;
    std::vector<std::pair<std::string, std::vector<std::byte>>> files;
    std::vector<ui::Asset> assets;
    std::vector<ui::FontFace> fonts{{"fonts/Cabin-Regular.ttf", "Cabin"},
                                    {"fonts/Cabin-Bold.ttf", "Cabin", true}};
    std::unique_ptr<ui::Screen> screen;
    ui::Document *page = nullptr;
    Size size;

    Phone(const char *document, Size size_dp) : size(size_dp) {
        for (const auto &entry : std::filesystem::directory_iterator(KF_TEST_UI_DIR))
            read(entry.path(), entry.path().filename().string());
        for (const ui::FontFace &face : fonts)
            read(std::filesystem::path(KF_TEST_FONT_DIR) /
                     std::filesystem::path(face.asset_path).filename(),
                 std::string(face.asset_path));
        for (const auto &[name, bytes] : files)
            assets.push_back({name, bytes});
        screen = ui::Screen::open({&host, assets, fonts, nullptr});
        REQUIRE(screen != nullptr);
        screen->resize(size.width_dp, size.height_dp, 1);
        page = screen->load(document);
        REQUIRE(page != nullptr);
        page->show();
    }

    void read(const std::filesystem::path &path, std::string name) {
        std::ifstream in(path, std::ios::binary);
        const std::vector<char> chars((std::istreambuf_iterator<char>(in)),
                                      std::istreambuf_iterator<char>());
        std::vector<std::byte> bytes(chars.size());
        std::memcpy(bytes.data(), chars.data(), chars.size());
        files.emplace_back(std::move(name), std::move(bytes));
    }

    Pressed pressed() {
        screen->draw();
        Pressed out;
        for (int y = 1; y < size.height_dp; y += grid_dp)
            for (int x = 1; x < size.width_dp; x += grid_dp) {
                screen->pointer_down(static_cast<float>(x), static_cast<float>(y));
                screen->pointer_up(static_cast<float>(x), static_cast<float>(y));
                while (const std::optional<ui::Action> action = screen->take_action()) {
                    if (action->kind != ui::ActionKind::Press &&
                        action->kind != ui::ActionKind::Slide)
                        continue;
                    Box &box = out[{action->name, action->value}];
                    box = {std::min(box.left, x), std::min(box.top, y),
                           std::max(box.right, x + grid_dp), std::max(box.bottom, y + grid_dp)};
                }
            }
        return out;
    }
};

void check_finger_sized(const Pressed &pressed) {
    constexpr int finger_dp = 40; // (44, less what the grid can miss)
    constexpr int header_dp = 56;
    for (const auto &[action, box] : pressed) {
        if (action.first == "row" && box.top <= header_dp)
            continue; // half scrolled away under the header
        CAPTURE(action.first);
        CAPTURE(action.second);
        CHECK(box.width() >= finger_dp);
        CHECK(box.height() >= finger_dp);
    }
}

std::string tile(int item, const char *label, const char *about) {
    const std::string here = std::to_string(item);
    return "<tile id=\"home-" + here + "\" data-action=\"home\" data-value=\"" + here +
           "\" class=\"\"><img src=\"icon_sun.alpha\"/><words><label>" + label + "</label><about>" +
           about + "</about></words></tile>";
}

constexpr int home_items =
    14; // as touch_menu.cpp: four actions, the volume the last, and ten pages

void write_home(ui::Document &page) {
    page.set_body_classes("home");
    page.set_rml("home-actions",
                 "<tile id=\"home-0\" data-action=\"home\" data-value=\"0\" "
                 "class=\"resume\"><label>Resume</label></tile>" +
                     tile(1, "Quick save", "") + tile(2, "Quick load", "Slot 1: floor 2, 1:20:33") +
                     "<tile id=\"home-3\" class=\"volume\"><img src=\"icon_volume.alpha\"/><slider "
                     "data-slide=\"volume\" "
                     "data-value=\"0\"><track><fill style=\"width: 50%\"/><knob style=\"left: "
                     "50%\"/></track></slider></tile>");
    std::string pages;
    for (int item = 4; item < home_items; ++item)
        pages += tile(item, "Touch controls", "Button size, opacity, look speed");
    page.set_rml("home-pages", pages);
}

struct Values {
    double corner = 0, style = 0, size = 1;
    bool on = true;
};

OptionRow row_of(const char *id, OptionKind kind) {
    OptionRow row;
    row.id = id;
    row.label = id;
    row.kind = kind;
    row.help = "What this setting does, in words enough to take a second line on a phone as narrow "
               "as this one is.";
    return row;
}

OptionTable option_table(Values &values) {
    std::vector<OptionRow> rows;
    OptionRow toggle = row_of("Toggle", OptionKind::Toggle);
    toggle.get = [&values] { return OptionValue(values.on); };
    toggle.set = [&values](const OptionValue &v) { values.on = std::get<bool>(v); };
    OptionRow style = row_of("Style", OptionKind::Choice);
    style.choices = {{0.0, "Off"}, {1.0, "Low"}, {2.0, "High"}};
    style.get = [&values] { return OptionValue(values.style); };
    style.set = [&values](const OptionValue &v) { values.style = std::get<double>(v); };
    OptionRow corner = row_of("Corner", OptionKind::Choice);
    for (int i = 0; i < 8; ++i)
        corner.choices.push_back({static_cast<double>(i), "A longer choice " + std::to_string(i)});
    corner.get = [&values] { return OptionValue(values.corner); };
    corner.set = [&values](const OptionValue &v) { values.corner = std::get<double>(v); };
    OptionRow size = row_of("Size", OptionKind::Number);
    size.min = 0.5;
    size.max = 1.5;
    size.step = 0.25;
    size.get = [&values] { return OptionValue(values.size); };
    size.set = [&values](const OptionValue &v) { values.size = std::get<double>(v); };
    return OptionTable({{"Page", {{"Section", {toggle, style, corner, size}}}}});
}

} // namespace

TEST_CASE("phone menu: the documents load with nothing for RmlUi to complain of") {
    for (const char *document : {"touch.rml", "setup.rml", "setup_touch.rml"}) {
        Phone phone(document, sizes[0]);
        if (std::string(document) == "touch.rml")
            write_home(*phone.page);
        phone.screen->draw();
        for (const std::string &line : phone.host.lines)
            if (line.find("game/") == std::string::npos) // (the disc's own art)
                FAIL_CHECK(line);
    }
}

TEST_CASE("phone menu: the first screen's actions and pages are all in reach") {
    for (const Size size : sizes) {
        CAPTURE(size.width_dp);
        CAPTURE(size.height_dp);
        Phone phone("touch.rml", size);
        write_home(*phone.page);
        Pressed pressed = phone.pressed();
        CHECK(pressed.contains({"close", "0"}));
        CHECK(pressed.contains({"home", "0"}));
        phone.page->scroll_into_view("home-3");
        phone.page->scroll_into_view("home-" + std::to_string(home_items - 1));
        pressed.merge(phone.pressed());
        for (int item = 0; item < home_items; ++item)
            if (item != 3) {
                CAPTURE(item);
                CHECK(pressed.contains({"home", std::to_string(item)}));
            }
        CHECK(pressed.contains({"volume", "0"}));
    }
}

TEST_CASE("phone menu: a page's controls and its choices are finger-sized") {
    Values values;
    OptionTable table = option_table(values);
    OptionMenu menu(table, 0, nullptr);
    for (const Size size : sizes) {
        CAPTURE(size.width_dp);
        MenuModel model(menu);
        model.open_at(0);
        Phone phone("touch.rml", size);
        phone.page->set_body_classes("page");
        phone.page->set_text("heading", "Page");
        phone.page->set_rml("rows", menu.touch_rows_rml(model, 0, 0));
        Pressed pressed = phone.pressed();
        CHECK(pressed.contains({"back", "0"}));
        CHECK(pressed.contains({"close", "0"}));
        CHECK(pressed.contains({"row", "1"}));
        CHECK(pressed.contains({"pick", "2:1"}));
        phone.page->scroll_into_view("row-4");
        const Pressed last = phone.pressed();
        CHECK(last.contains({"slide", "4"}));
        check_finger_sized(last);

        model.press_row(3);
        REQUIRE(model.list_open());
        phone.page->set_body_classes("choices");
        phone.page->set_rml("choices", menu.choices_rml(model, 0, 0));
        phone.page->scroll_into_view("choice-7");
        pressed = phone.pressed();
        CHECK(pressed.contains({"back", "0"}));
        CHECK(pressed.contains({"pick", "3:7"}));
        for (const auto &[action, box] : pressed)
            CHECK(box.left >= size.width_dp * 45 / 100); // the game keeps the left
    }
}

// RmlUi draws no words that stand straight inside a flex box, and says nothing of it.
TEST_CASE("phone menu: the words on Resume and on a choice are drawn") {
    const auto drawn = [](const char *body, const char *part, const std::string &rml) {
        Phone phone("touch.rml", sizes[0]);
        phone.page->set_body_classes(body);
        phone.page->set_rml(part, rml);
        return phone.screen->draw().indices.size();
    };
    const auto resume = [](const std::string &words) {
        return "<tile class=\"resume\"><label>" + words + "</label></tile>";
    };
    CHECK(drawn("home", "home-actions", resume("Resume")) >
          drawn("home", "home-actions", resume("")));
    const auto choice = [](const std::string &words) { return "<choice>" + words + "</choice>"; };
    CHECK(drawn("choices", "choices", choice("Sharp")) > drawn("choices", "choices", choice("")));
}

TEST_CASE("phone menu: the touch controls' page keeps off the stick and the buttons it changes") {
    Values values;
    OptionTable table = option_table(values);
    OptionMenu menu(table, 0, nullptr);
    MenuModel model(menu);
    model.open_at(0);
    for (const Size size : sizes) {
        CAPTURE(size.width_dp);
        Phone phone("touch.rml", size);
        phone.page->set_body_classes("page controls");
        phone.page->set_rml("rows", menu.touch_rows_rml(model, 0, 0));
        phone.page->scroll_into_view("row-4");
        const Pressed pressed = phone.pressed();
        CHECK(pressed.contains(
            {"slide", "4"})); // (the panel as tall as its rows, not only its title)
        for (const auto &[action, box] : pressed) {
            CAPTURE(action.first);
            CHECK(box.left >= size.height_dp * 45 / 100);
            CHECK(box.right <= size.height_dp * 47 / 100 + 364);
        }
    }
}

// The turning page's words once took a phone's whole height, with Back and Next under them.
TEST_CASE("phone setup: Back and Next stay on the screen however long a page is") {
    for (const Size size : sizes) {
        CAPTURE(size.width_dp);
        Phone phone("setup_touch.rml", size);
        std::string heading;
        for (int i = 0; i < 12; ++i)
            heading += "<p>Some hundred and fifty letters of words about how fast the player "
                       "turns, how fast the "
                       "enemies turn after them, and what the two of them do to a fight.</p>";
        phone.page->set_text("title", "Turning and difficulty");
        phone.page->set_rml("heading", heading);
        phone.page->set_rml(
            "rows", "<row id=\"row-0\" data-action=\"row\" data-value=\"0\"><words><label>Controls"
                    "</label></words><value>Twin stick</value><more/></row>");
        phone.page->set_rml("ways",
                            "<row class=\"main\" data-action=\"row\" data-value=\"1\">Next</row>"
                            "<row data-action=\"row\" data-value=\"2\">Back</row>");
        const Pressed before = phone.pressed();
        REQUIRE(before.contains({"row", "1"}));
        REQUIRE(before.contains({"row", "2"}));
        CHECK(before.at({"row", "1"}).left > before.at({"row", "2"}).right);
        check_finger_sized(before);
        // the setting, dragged up to as a finger does
        for (int drag = 0; drag < 12; ++drag) {
            const auto x = static_cast<float>(size.width_dp) * 0.6f,
                       bottom = static_cast<float>(size.height_dp) * 0.7f;
            phone.screen->touch_down(1, x, bottom);
            phone.screen->touch_move(1, x, bottom * 0.3f);
            phone.screen->touch_up(1, x, bottom * 0.3f);
            phone.screen->draw();
        }
        CHECK(phone.pressed().contains({"row", "0"}));
    }
}
