// The F1 menu's tabs (menu_tabs.h)
#include "menu_tabs.h"

#include "internal.hpp"
#include "shell.h"

#include <verdite/rml_text.h>
#include <verdite/ui.h>
#include <verdite/ui_keycaps.h>

#include <SDL3/SDL.h>

#include <array>
#include <optional>
#include <utility>

namespace kf::ext {
namespace {
struct MouseKeycap {
    u32 code;
    verdite::ui::MouseButton button;
};
constexpr std::array<MouseKeycap, 5> mouse_keycaps{{
    {SDL_BUTTON_LEFT, verdite::ui::MouseButton::Left},
    {SDL_BUTTON_MIDDLE, verdite::ui::MouseButton::Middle},
    {SDL_BUTTON_RIGHT, verdite::ui::MouseButton::Right},
    {SDL_BUTTON_X1, verdite::ui::MouseButton::Back},
    {SDL_BUTTON_X2, verdite::ui::MouseButton::Forward},
}};

// A key or mouse button as its picture; a pad's button as its name.
std::string control_rml(Control control) {
    if (control.device == InputDevice::keyboard)
        return verdite::ui::keycap_rml(control_label(control));
    if (control.device == InputDevice::mouse)
        for (const MouseKeycap &each : mouse_keycaps)
            if (each.code == control.code)
                return verdite::ui::mouse_keycap_rml(each.button);
    return verdite::rml_escaped(control_label(control));
}

// KF1's control bindings behind the Bindings page's rows (binding_rows.cpp).
class KfBindingSlots final : public verdite::BindingSlots {
  public:
    int slot_count(std::string_view row_id) const override {
        const std::optional<BindingRow> row = binding_row(row_id);
        if (!row)
            return 0;
        const std::size_t count = controls(*row).count;
        return static_cast<int>(count < controls_per_action ? count + 1 : count);
    }
    std::string slot_rml(std::string_view row_id, int slot) const override {
        const std::optional<BindingRow> row = binding_row(row_id);
        if (!row)
            return {};
        const ActionControls held = controls(*row);
        if (slot >= 0 && static_cast<std::size_t>(slot) < held.count)
            return control_rml(held.list[static_cast<std::size_t>(slot)]);
        if (binding_capture_waiting(*row))
            return "<wait>" + std::to_string(binding_capture_seconds_left()) + " s</wait>";
        return "<add>+</add>";
    }
    std::string fixed_rml(std::string_view row_id) const override {
        const std::optional<BindingRow> row = binding_row(row_id);
        if (!row)
            return {};
        std::string out;
        for (const InputBinding &binding : fixed_bindings()) {
            const bool android_back =
                binding.control == Control{InputDevice::keyboard, SDLK_AC_BACK};
            if (binding.action != row->action || binding_group(binding.control) != row->group ||
                android_back)
                continue;
            out += "<chip>" + control_rml(binding.control) + "</chip>";
        }
        return out;
    }
    void listen(std::string_view row_id, int) override {
        if (const std::optional<BindingRow> row = binding_row(row_id))
            if (controls(*row).count < controls_per_action)
                binding_capture_start(*row);
    }
    void clear(std::string_view row_id, int slot) override {
        const std::optional<BindingRow> row = binding_row(row_id);
        if (!row)
            return;
        const ActionControls held = controls(*row);
        if (slot >= 0 && static_cast<std::size_t>(slot) < held.count)
            binding_remove(*row, held.list[static_cast<std::size_t>(slot)]);
    }
    bool listening(std::string_view row_id, int slot) const override {
        const std::optional<BindingRow> row = binding_row(row_id);
        return row && binding_capture_waiting(*row) &&
               static_cast<std::size_t>(slot) == controls(*row).count;
    }

  private:
    static ActionControls controls(BindingRow row) {
        return bindings_in_play(row.group)[static_cast<std::size_t>(row.action)];
    }
};
} // namespace

MenuTabs::MenuTabs(std::string document_path)
    : document_path_(std::move(document_path)), bindings_(std::make_unique<KfBindingSlots>()),
      options_(kf::ext::options(), platform_features(), bindings_.get()) {
    pages_.push_back(make_online_page());
    pages_.push_back(make_report_page());
    arrange();
}

MenuTabs::~MenuTabs() = default;

void MenuTabs::refresh() {
    options_.refresh();
    arrange();
}

MenuPage *MenuTabs::page(int tab) const {
    const MenuTab *shown = at(tab);
    return shown ? shown->page : nullptr;
}

std::string MenuTabs::title(int tab) const {
    const MenuTab *shown = at(tab);
    if (!shown)
        return {};
    return shown->page ? shown->page->title() : options_.tab_title(shown->option_tab);
}

int MenuTabs::tab_of(std::string_view wanted) const {
    for (int each = 0; each < tab_count(); ++each)
        if (title(each) == wanted)
            return each;
    return -1;
}

std::string MenuTabs::tabs_rml(const verdite::MenuModel &model) const {
    std::string out;
    for (int each = 0; each < tab_count(); ++each) {
        out += "<tab data-action=\"tab\" data-value=\"" + std::to_string(each) + "\"";
        out += each == model.tab() ? " class=\"chosen\">" : ">";
        out += verdite::rml_escaped(title(each)) + "</tab>";
    }
    return out;
}

std::string MenuTabs::rows_rml(const verdite::MenuModel &model) const {
    const MenuTab *shown = at(model.tab());
    if (!shown)
        return {};
    std::string out = shown->page ? shown->page->rows_rml(model) : std::string();
    if (shown->option_tab >= 0)
        out += options_.rows_rml(model, shown->option_tab, own_rows(*shown));
    return out;
}

std::string MenuTabs::help_rml(const verdite::MenuModel &model) const {
    const MenuTab *shown = at(model.tab());
    if (!shown || shown->option_tab < 0)
        return {};
    return options_.help_rml(model, shown->option_tab, own_rows(*shown));
}

int MenuTabs::tab_count() const {
    return static_cast<int>(tabs_.size());
}

int MenuTabs::row_count(int tab) const {
    const MenuTab *shown = at(tab);
    if (!shown)
        return 0;
    return own_rows(*shown) + (shown->option_tab >= 0 ? options_.row_count(shown->option_tab) : 0);
}

verdite::MenuRowShape MenuTabs::shape(int tab, int row) const {
    const MenuTab *shown = at(tab);
    if (!shown)
        return {};
    if (row < own_rows(*shown))
        return shown->page->shape(row);
    return options_.shape(shown->option_tab, row - own_rows(*shown));
}

void MenuTabs::choose(int tab, int row, int choice) {
    const MenuTab *shown = at(tab);
    if (!shown)
        return;
    if (row < own_rows(*shown))
        shown->page->choose(row, choice);
    else
        options_.choose(shown->option_tab, row - own_rows(*shown), choice);
}

void MenuTabs::step(int tab, int row, int delta) {
    if (const MenuTab *shown = at(tab); shown && row >= own_rows(*shown))
        options_.step(shown->option_tab, row - own_rows(*shown), delta);
}

void MenuTabs::activate(int tab, int row) {
    const MenuTab *shown = at(tab);
    if (!shown)
        return;
    if (row >= own_rows(*shown)) {
        options_.activate(shown->option_tab, row - own_rows(*shown));
        return;
    }
    verdite::ui::Screen *screen = interface_screen();
    if (verdite::ui::Document *doc = screen ? screen->load(document_path_) : nullptr)
        shown->page->activate(row, *doc);
}

void MenuTabs::listen(int tab, int row, int slot) {
    if (const MenuTab *shown = at(tab); shown && row >= own_rows(*shown))
        options_.listen(shown->option_tab, row - own_rows(*shown), slot);
}

void MenuTabs::clear(int tab, int row, int slot) {
    if (const MenuTab *shown = at(tab); shown && row >= own_rows(*shown))
        options_.clear(shown->option_tab, row - own_rows(*shown), slot);
}

bool MenuTabs::choice_enabled(int tab, int row, int choice) const {
    const MenuTab *shown = at(tab);
    if (!shown || row < own_rows(*shown))
        return true;
    return options_.choice_enabled(shown->option_tab, row - own_rows(*shown), choice);
}

const MenuTabs::MenuTab *MenuTabs::at(int tab) const {
    return tab >= 0 && tab < tab_count() ? &tabs_[static_cast<std::size_t>(tab)] : nullptr;
}

MenuPage *MenuTabs::page_titled(std::string_view wanted) const {
    for (const std::unique_ptr<MenuPage> &each : pages_)
        if (each->title() == wanted)
            return each.get();
    return nullptr;
}

bool MenuTabs::placed(const MenuPage *candidate) const {
    for (const MenuTab &each : tabs_)
        if (each.page == candidate)
            return true;
    return false;
}

void MenuTabs::arrange() {
    tabs_.clear();
    for (int each = 0; each < options_.tab_count(); ++each)
        tabs_.push_back({each, page_titled(options_.tab_title(each))});
    for (const std::unique_ptr<MenuPage> &each : pages_)
        if (!placed(each.get()))
            tabs_.push_back({-1, each.get()});
}

std::vector<std::string> MenuTabs::section_titles(int tab) const {
    const MenuTab *shown = at(tab);
    return shown ? options_.section_titles(shown->option_tab) : std::vector<std::string>();
}

std::string MenuTabs::touch_rows_rml(const verdite::MenuModel &model) const {
    const MenuTab *shown = at(model.tab());
    if (!shown)
        return {};
    const std::string own = shown->page ? shown->page->rows_rml(model) : std::string();
    return (own.empty() ? own : "<buttons>" + own + "</buttons>") +
           options_.touch_rows_rml(model, shown->option_tab, own_rows(*shown));
}

std::string MenuTabs::choices_rml(const verdite::MenuModel &model) const {
    const MenuTab *shown = at(model.tab());
    return shown ? options_.choices_rml(model, shown->option_tab, own_rows(*shown)) : std::string();
}

std::string MenuTabs::focused_label(const verdite::MenuModel &model) const {
    const MenuTab *shown = at(model.tab());
    return shown ? options_.label(shown->option_tab, model.row() - own_rows(*shown))
                 : std::string();
}

const verdite::OptionRowView *MenuTabs::option(std::string_view id) const {
    return options_.find(id);
}

void MenuTabs::place_option(std::string_view id, double share, verdite::SlideStep step) {
    options_.place(id, share, step);
}

void MenuTabs::place(int tab, int row, double share, verdite::SlideStep step) {
    if (const MenuTab *shown = at(tab); shown && row >= own_rows(*shown))
        options_.place(shown->option_tab, row - own_rows(*shown), share, step);
}

} // namespace kf::ext
