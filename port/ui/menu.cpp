// The F1 menu (menu.h): KF1's option table on libverdite's option menu.
#include "menu.h"

#include "game_window_art.h"

#include "internal.hpp"
#include "menu_hint.h"
#include "menu_input.h"
#include "menu_tabs.h"
#include "shell.h"
#include "touch_menu.h"

#include <kf/platform/user_folder.h>

#include <verdite/menu_model.h>
#include <verdite/ui.h>
#include <verdite/ui_keycaps.h>

#include <memory>
#include <optional>
#include <string>

namespace kf::ext {
namespace {
constexpr const char *desktop_document = "menu.rml";

// A phone has its own document and screens (touch_menu.h) over the same tabs and model.
const char *document_path() {
    return has_touch_screen() ? touch_menu_document : desktop_document;
}

verdite::ui::Document *document() {
    verdite::ui::Screen *screen = interface_screen();
    return screen ? screen->load(document_path()) : nullptr;
}

struct Menu {
    MenuTabs tabs{document_path()};
    verdite::MenuModel model{tabs};
    TouchMenu touch{tabs, model}; // on a phone, what the inputs go to and what is drawn
    bool open = false;
    MenuInputs inputs;
    int shown_row = -1;      // the focused row last scrolled into view
    int part_tab = -1;       // the tab whose part #part holds
    bool l3 = false, r3 = false;   // held, for menu_pad_chord
};
std::unique_ptr<Menu> menu;

Menu &the_menu() {
    if (!menu)
        menu = std::make_unique<Menu>();
    return *menu;
}

void press(verdite::MenuInput input) {
    Menu &m = the_menu();
    const verdite::MenuResult result =
        has_touch_screen() ? m.touch.press(input) : m.model.press(input);
    if (result == verdite::MenuResult::Close)
        menu_set_open(false);
    static_cast<void>(m.model.take_cue());   // (KF1 has no menu sounds of its own to play)
}

std::string prompts_rml() {
    using verdite::ui::keycap_rml;
    const auto prompt = [](const std::string &keys, const char *what) {
        return "<prompt>" + keys + " " + what + "</prompt>";
    };
    return prompt(keycap_rml("Up") + keycap_rml("Down"), "choose") +
           prompt(keycap_rml("Left") + keycap_rml("Right"), "change") + prompt(keycap_rml("Return"), "confirm") +
           prompt(keycap_rml("Delete"), "clear") + prompt(keycap_rml("Q") + keycap_rml("E"), "page") +
           prompt(keycap_rml("Escape"), "back");
}

void write_document(verdite::ui::Document &page) {
    Menu &m = the_menu();
    if (has_touch_screen()) {
        m.touch.write(page);
        return;
    }
    MenuPage *shown = m.tabs.page(m.model.tab());
    if (m.part_tab != m.model.tab()) {   // a page's part is written once, so its fields keep their typing
        m.part_tab = m.model.tab();
        page.set_rml("part", shown ? shown->part_rml() : std::string());
    }
    if (shown)
        shown->update(page);
    page.set_text("heading", m.tabs.title(m.model.tab()));
    page.set_rml("tabs", m.tabs.tabs_rml(m.model));
    page.set_rml("rows", m.tabs.rows_rml(m.model));
    const std::string help = m.tabs.help_rml(m.model);
    page.set_rml("help", help);
    page.set_classes("help", shown && help.empty() ? "hidden" : "");   // a KF1 page's own rows have none
    page.set_rml("prompts", prompts_rml());
    page.set_text("version", std::string(product_name) + " " + KF_VERSION);
    page.set_rml("update", update_notice_badge_rml());
    page.set_body_classes(game_window_art().available() ? "game-art" : "");
}
} // namespace

bool menu_open() {
    return menu && menu->open;
}

bool menu_shows_touch_controls() {
    return menu_open() && has_touch_screen() && menu->touch.shows_touch_controls();
}

void menu_set_open(bool open) {
    Menu &m = the_menu();
    if (m.open == open)
        return;
    verdite::ui::Document *page = document();
    if (open && !page)
        return;   // no interface: nothing to open
    m.open = open;
    m.inputs.reset();
    if (open) {
        menu_hint_found();
        SDL_SetWindowRelativeMouseMode(window(), false);
        m.tabs.refresh();
        m.model.open_at(m.model.tab());
        m.touch.open_home();
        write_document(*page);
        page->show();
        return;
    }
    binding_capture_cancel();
    if (page)
        page->hide();
}

void menu_open_page(std::string_view title) {
    menu_set_open(true);
    Menu &m = the_menu();
    const int tab = m.tabs.tab_of(title);
    m.model.open_at(tab >= 0 ? tab : 0);
    if (tab >= 0)
        m.touch.open_page(tab);
}

bool menu_event(const SDL_Event &event) {
    if (!menu_open())
        return false;
    const bool pad = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP ||
                     event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
    if (!pad && event.type != SDL_EVENT_KEY_DOWN && event.type != SDL_EVENT_KEY_UP)
        return false;
    if (pad && binding_capture_busy())
        return true;
    if (const std::optional<verdite::MenuInput> input = the_menu().inputs.take(event))
        press(*input);
    return true;
}

bool menu_pad_chord(const SDL_Event &event) {
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.type != SDL_EVENT_GAMEPAD_BUTTON_UP)
        return false;
    Menu &m = the_menu();
    if (event.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK)
        m.l3 = event.gbutton.down;
    else if (event.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK)
        m.r3 = event.gbutton.down;
    else
        return false;
    if (!event.gbutton.down || !m.l3 || !m.r3)
        return false;
    menu_set_open(!m.open);
    return true;
}

void menu_action(const verdite::ui::Action &action) {
    if (!menu_open() || action.document != document_path())
        return;
    Menu &m = the_menu();
    if (has_touch_screen()) {
        verdite::ui::Document *page = document();
        if (page && m.touch.action(action, *page) == verdite::MenuResult::Close)
            menu_set_open(false);
        static_cast<void>(m.model.take_cue());
        return;
    }
    bool known = false;
    if (action.kind == verdite::ui::ActionKind::Hover)
        known = verdite::menu_hover(m.model, action.name, action.value);
    else if (action.kind == verdite::ui::ActionKind::Press)
        known = verdite::menu_press(m.model, action.name, action.value);
    MenuPage *shown = m.tabs.page(m.model.tab());
    verdite::ui::Document *page = document();
    if (!known && shown && page)
        shown->action(action, *page);
    static_cast<void>(m.model.take_cue());
}

void menu_frame() {
    binding_capture_frame();
    if (!menu_open())
        return;
    verdite::ui::Document *page = document();
    if (!page)
        return;
    Menu &m = the_menu();
    if (const std::optional<verdite::MenuInput> input = m.inputs.repeat())
        press(*input);
    m.tabs.refresh();
    m.model.rows_changed();
    write_document(*page);
    if (!has_touch_screen() && m.model.row() != m.shown_row) {
        m.shown_row = m.model.row();
        page->scroll_into_view("row-" + std::to_string(m.shown_row));
    }
}
} // namespace kf::ext
