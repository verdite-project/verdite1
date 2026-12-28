// The F1 menu for a finger (touch_menu.h)
#include "touch_menu.h"

#include "build_info.h"
#include "internal.hpp"
#include "safe_area.h"
#include "touch_home.h"

#include <kf/platform/user_folder.h>

#include <verdite/option_menu.h>
#include <verdite/rml_text.h>
#include <verdite/ui.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <string_view>

namespace kf::ext {
namespace {
using verdite::MenuInput;
using verdite::MenuResult;

constexpr const char *volume_id = "audio.volume";
constexpr const char *slot_id = "saves.quick_slot";
constexpr const char *save_id = "saves.quick_save";
constexpr const char *load_id = "saves.quick_load";

// The first screen's actions, in order.
enum class HomeAction : std::uint8_t { Resume, Save, Load, Volume };
constexpr int home_actions = 4;
constexpr std::size_t noted_sections = 3; // a page's tile names its first few sections

struct PageLook {
    std::string_view title;
    const char *icon; // port/ui/res/icon_<icon>.alpha
    const char *note; // null: its sections' titles
};
constexpr std::array<PageLook, 10> page_looks{{
    {"Gameplay", "sword", "World, enemies, quick slots"},
    {"Display", "screen", "Frame rate, shape, HUD"},
    {"Graphics", "sun", "Textures, distance, lighting"},
    {touch_controls_page_title, "finger", "Button size, look speed"},
    {"Controls", "pad", "Camera, sticks"},
    {"Bindings", "keys", "Gamepad buttons"},
    {"General", "sliders", "Save slots, language"},
    {"Online", "people", "Play together"},
    {"Mods", "box", "Add and set up mods"},
    {"Report", "flag", "Something went wrong?"},
}};
constexpr PageLook other_page{"", "sliders", nullptr};

const PageLook &look_of(std::string_view title) {
    const auto found = std::ranges::find(page_looks, title, &PageLook::title);
    return found != page_looks.end() ? *found : other_page;
}

std::string joined_sections(const std::vector<std::string> &titles) {
    std::string out;
    for (std::size_t i = 0; i < titles.size() && i < noted_sections; ++i)
        out += (i ? ", " : "") + titles[i];
    return out;
}

std::string icon_rml(std::string_view icon) {
    return "<img src=\"icon_" + std::string(icon) + ".alpha\"/>";
}

std::string tile_rml(int item, const std::string &classes, std::string_view icon,
                     std::string_view label, std::string_view note) {
    const std::string here = std::to_string(item);
    std::string out = "<tile id=\"home-" + here + "\" data-action=\"home\" data-value=\"" + here +
                      "\" class=\"" + classes + "\">" + icon_rml(icon) + "<words><label>" +
                      verdite::rml_escaped(label) + "</label>";
    if (!note.empty())
        out += "<about>" + verdite::rml_escaped(note) + "</about>";
    return out + "</words></tile>";
}

std::optional<int> number_in(std::string_view text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc() || end != text.data() + text.size())
        return std::nullopt;
    return value;
}

bool enabled(const verdite::OptionRowView *row) {
    return row && row->state.enabled;
}
} // namespace

void TouchMenu::open_home() {
    home_ = true;
    load_armed_ = false;
    focus_shown_.clear();
}

void TouchMenu::open_page(int tab) {
    model_.open_at(tab);
    home_ = false;
    load_armed_ = false;
    to_top_ = true;
    focus_shown_.clear();
}

TouchMenu::View TouchMenu::view() const {
    if (home_)
        return View::Home;
    return model_.list_open() ? View::Choices : View::Page;
}

bool TouchMenu::shows_touch_controls() const {
    return !home_ && tabs_.title(model_.tab()) == touch_controls_page_title;
}

// ---- input ----

MenuResult TouchMenu::back() {
    if (view() == View::Home)
        return MenuResult::Close;
    if (model_.press(MenuInput::Back) == MenuResult::Close) // (an open list closes first)
        open_home();
    return MenuResult::Stay;
}

MenuResult TouchMenu::press(MenuInput input) {
    pad_ = true;
    if (input == MenuInput::Back)
        return back();
    if (home_)
        return press_home(input);
    const int tab = model_.tab();
    static_cast<void>(model_.press(input)); // (only Back closes)
    if (model_.tab() != tab)
        to_top_ = true;
    return MenuResult::Stay;
}

MenuResult TouchMenu::press_home(MenuInput input) {
    if (input == MenuInput::Confirm)
        return choose_home(home_focus_);
    load_armed_ = false;
    const bool across = input == MenuInput::Left || input == MenuInput::Right;
    if (across && home_focus_ == static_cast<int>(HomeAction::Volume)) {
        if (const verdite::OptionRowView *volume = tabs_.option(volume_id)) {
            constexpr double volume_step = 0.05;
            const double share = verdite::option_number_share(*volume->row, volume->value);
            tabs_.place_option(volume_id,
                               share + (input == MenuInput::Left ? -volume_step : volume_step),
                               verdite::SlideStep::Done);
        }
        return MenuResult::Stay;
    }
    home_focus_ = touch_home_step({home_actions, tabs_.tab_count()}, home_focus_, input);
    return MenuResult::Stay;
}

MenuResult TouchMenu::choose_home(int item) {
    if (item < 0 || item >= home_actions + tabs_.tab_count())
        return MenuResult::Stay;
    home_focus_ = item;
    if (item >= home_actions) {
        open_page(item - home_actions);
        return MenuResult::Stay;
    }
    const auto action = static_cast<HomeAction>(item);
    if (action == HomeAction::Load)
        return quick_load();
    load_armed_ = false;
    switch (action) {
    case HomeAction::Resume:
        return MenuResult::Close;
    case HomeAction::Save:
        return options().run(save_id) ? MenuResult::Close : MenuResult::Stay;
    case HomeAction::Load:
    case HomeAction::Volume:
        break;
    }
    return MenuResult::Stay;
}

// Asked twice: it drops everything since the save, and it sits under Quick save.
MenuResult TouchMenu::quick_load() {
    if (!load_armed_) {
        load_armed_ = enabled(tabs_.option(load_id));
        return MenuResult::Stay;
    }
    load_armed_ = false;
    return options().run(load_id) ? MenuResult::Close : MenuResult::Stay;
}

void TouchMenu::slide(const verdite::ui::Action &action) {
    const auto step = action.kind == verdite::ui::ActionKind::SlideEnd ? verdite::SlideStep::Done
                                                                       : verdite::SlideStep::Moving;
    if (action.name == "volume")
        tabs_.place_option(volume_id, action.share, step);
    else
        verdite::menu_slide(model_, action.name, action.value, action.share, step);
}

MenuResult TouchMenu::action(const verdite::ui::Action &action, verdite::ui::Document &page) {
    using verdite::ui::ActionKind;
    if (action.kind == ActionKind::Hover)
        return MenuResult::Stay;
    pad_ = false;
    if (action.kind == ActionKind::Slide || action.kind == ActionKind::SlideEnd) {
        slide(action);
        return MenuResult::Stay;
    }
    if (action.kind == ActionKind::Press) {
        if (action.name == "close")
            return MenuResult::Close;
        if (action.name == "back")
            return back();
        if (action.name == "home") {
            const std::optional<int> item = number_in(action.value);
            return item ? choose_home(*item) : MenuResult::Stay;
        }
        if (verdite::menu_press(model_, action.name, action.value))
            return MenuResult::Stay;
    }
    if (MenuPage *shown = home_ ? nullptr : tabs_.page(model_.tab()))
        shown->action(action, page);
    return MenuResult::Stay;
}

// ---- the document ----

std::string TouchMenu::home_class(int item, bool usable) const {
    std::string classes = usable ? "" : "disabled";
    if (item == home_focus_)
        classes += classes.empty() ? "focused" : " focused";
    return classes;
}

std::string TouchMenu::home_actions_rml() const {
    const auto item = [](HomeAction action) { return static_cast<int>(action); };
    std::string out = "<tile id=\"home-0\" data-action=\"home\" data-value=\"0\" class=\"resume " +
                      home_class(item(HomeAction::Resume), true) +
                      "\"><label>Resume</label></tile>";
    const verdite::OptionRowView *slot = tabs_.option(slot_id);
    const std::string held =
        slot ? verdite::option_value_label(*slot->row, slot->value) : std::string();
    out += tile_rml(item(HomeAction::Save),
                    home_class(item(HomeAction::Save), enabled(tabs_.option(save_id))), "save",
                    "Quick save", held.substr(0, held.find(':')));
    out += tile_rml(item(HomeAction::Load),
                    home_class(item(HomeAction::Load), enabled(tabs_.option(load_id))), "load",
                    "Quick load", load_armed_ ? "Tap again to load" : held);
    const verdite::OptionRowView *volume = tabs_.option(volume_id);
    char percent[32];
    std::snprintf(percent, sizeof percent, "%.1f%%",
                  volume ? verdite::option_number_share(*volume->row, volume->value) * 100.0 : 0.0);
    out += "<tile id=\"home-3\" class=\"volume " + home_class(item(HomeAction::Volume), true) +
           "\">" + icon_rml("volume") +
           "<slider data-slide=\"volume\" data-value=\"0\"><track><fill style=\"width: " + percent +
           "\"/><knob style=\"left: " + percent + "\"/></track></slider><value>" +
           (volume ? verdite::option_value_label(*volume->row, volume->value) : std::string()) +
           "</value></tile>";
    return out;
}

std::string TouchMenu::home_pages_rml() const {
    std::string out;
    for (int tab = 0; tab < tabs_.tab_count(); ++tab) {
        const std::string title = tabs_.title(tab);
        const PageLook &look = look_of(title);
        const std::string note = look.note ? look.note : joined_sections(tabs_.section_titles(tab));
        out += tile_rml(home_actions + tab, home_class(home_actions + tab, true), look.icon, title,
                        note);
    }
    return out;
}

void TouchMenu::write_home(verdite::ui::Document &page) const {
    page.set_rml("home-actions", home_actions_rml());
    page.set_rml("home-pages", home_pages_rml());
    page.set_text("version", std::string(product_name) + " " + KF_VERSION);
    page.set_rml("update", update_notice_badge_rml());
}

void TouchMenu::write_page(verdite::ui::Document &page) {
    MenuPage *shown = tabs_.page(model_.tab());
    if (part_tab_ != model_.tab()) { // written once, so its fields keep their typing
        part_tab_ = model_.tab();
        page.set_rml("part", shown ? shown->part_rml() : std::string());
    }
    if (shown)
        shown->update(page);
    page.set_text("heading", tabs_.title(model_.tab()));
    page.set_rml("rows", tabs_.touch_rows_rml(model_));
    if (!model_.list_open())
        return;
    page.set_text("choices-heading", tabs_.focused_label(model_));
    page.set_rml("choices", tabs_.choices_rml(model_));
}

// A page opens at its top; after that only a pad's focus moves it, as a finger scrolls for itself.
void TouchMenu::scroll(verdite::ui::Document &page) {
    if (to_top_) {
        to_top_ = false;
        page.scroll_into_view("page-top");
    }
    std::string focus;
    switch (view()) {
    case View::Home:
        focus = "home-" + std::to_string(home_focus_);
        break;
    case View::Page:
        focus = "row-" + std::to_string(model_.row());
        break;
    case View::Choices:
        focus = "choice-" + std::to_string(model_.list_choice());
        break;
    }
    if (!pad_ || focus == focus_shown_)
        return;
    focus_shown_ = focus;
    page.scroll_into_view(focus);
}

void TouchMenu::write(verdite::ui::Document &page) {
    constexpr std::array<const char *, 3> view_classes = {"home", "page", "choices"};
    std::string body = view_classes[static_cast<std::size_t>(view())];
    if (shows_touch_controls())
        body += " controls";
    if (pad_)
        body += " pad";
    page.set_body_classes(body);
    write_safe_area(page);
    home_focus_ = std::min(home_focus_, home_actions + tabs_.tab_count() - 1);
    if (home_)
        write_home(page);
    else
        write_page(page);
    scroll(page);
}

} // namespace kf::ext
