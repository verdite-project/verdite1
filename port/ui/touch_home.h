#ifndef KF_UI_TOUCH_HOME_H
#define KF_UI_TOUCH_HOME_H
// Where a pad's focus goes on the touch menu's first screen (touch_menu.h): a column of actions,
// and right of it the pages, two abreast. No SDL and no game, so it is tested alone.
#include <verdite/menu_model.h>

namespace kf::ext {

struct TouchHome {
    int actions = 0;
    int pages = 0;
};

// The item focused after a direction: the actions first, then the pages in reading order. The same
// one at an edge, and for any other input.
[[nodiscard]] int touch_home_step(TouchHome home, int focus, verdite::MenuInput input);

} // namespace kf::ext

#endif // KF_UI_TOUCH_HOME_H
