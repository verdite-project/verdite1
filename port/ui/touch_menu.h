#ifndef KF_UI_TOUCH_MENU_H
#define KF_UI_TOUCH_MENU_H
// The F1 menu on a phone or a tablet (port/ui/res/touch.rml), drawn from the same tabs and model as
// the desktop's (menu.cpp). Three screens:
//   Home      Resume, quick save and load, the volume, and a tile for each page
//   Page      a page's rows as switches, sliders and buttons, each with its help
//   Choices   a row's choices beside the game, applied as they are tapped: the model's open list
// The touch controls' page leaves the controls in sight, to change as its sliders move. A pad works
// all of it too; its focus shows while it is what the player uses. Game thread.
#include "menu_tabs.h"

#include <verdite/menu_model.h>

#include <optional>
#include <string>
#include <vector>

namespace verdite::ui {
class Document;
struct Action;
} // namespace verdite::ui

namespace kf::ext {

inline constexpr const char *touch_menu_document = "touch.rml";

class TouchMenu {
  public:
    // Borrows both, which are its menu's.
    TouchMenu(MenuTabs &tabs, verdite::MenuModel &model) : tabs_(tabs), model_(model) {}

    void open_home();
    void open_page(int tab);

    // Close: the player is done with the menu.
    [[nodiscard]] verdite::MenuResult press(verdite::MenuInput input);
    [[nodiscard]] verdite::MenuResult action(const verdite::ui::Action &action,
                                             verdite::ui::Document &page);
    // Each frame, after the rows were read again.
    void write(verdite::ui::Document &page);

    // The touch controls' page is up, so they are to be drawn behind it.
    [[nodiscard]] bool shows_touch_controls() const;

  private:
    enum class View : unsigned char { Home, Page, Choices };

    [[nodiscard]] View view() const;
    [[nodiscard]] verdite::MenuResult back();
    [[nodiscard]] verdite::MenuResult press_home(verdite::MenuInput input);
    [[nodiscard]] verdite::MenuResult choose_home(int item);
    [[nodiscard]] verdite::MenuResult quick_load();
    void slide(const verdite::ui::Action &action);

    [[nodiscard]] std::string home_class(int item, bool enabled) const;
    [[nodiscard]] std::string home_actions_rml() const;
    [[nodiscard]] std::string home_pages_rml() const;
    void write_home(verdite::ui::Document &page) const;
    void write_page(verdite::ui::Document &page);
    void scroll(verdite::ui::Document &page);

    MenuTabs &tabs_;
    verdite::MenuModel &model_;
    bool home_ = true;
    int home_focus_ = 0;
    bool load_armed_ = false; // Quick load was tapped once
    bool pad_ = false;        // a pad or keys were the last input: its focus shows
    int part_tab_ = -1;       // the tab whose part #part holds
    bool to_top_ = false;     // a page just opened starts at its top
    std::string focus_shown_; // the part last scrolled into view for the pad
};

} // namespace kf::ext

#endif // KF_UI_TOUCH_MENU_H
