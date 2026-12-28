// The focus on the touch menu's first screen (touch_home.h)
#include "touch_home.h"

#include <algorithm>

namespace kf::ext {
namespace {
constexpr int page_columns = 2;

int page_lines(TouchHome home) {
    return (home.pages + page_columns - 1) / page_columns;
}

int step_from_action(TouchHome home, int action, verdite::MenuInput input) {
    using verdite::MenuInput;
    if (input == MenuInput::Up)
        return std::max(action - 1, 0);
    if (input == MenuInput::Down)
        return std::min(action + 1, home.actions - 1);
    if (input == MenuInput::Right && home.pages > 0)
        return home.actions +
               action * page_lines(home) / home.actions * page_columns; // the page beside it
    return action;
}

int step_from_page(TouchHome home, int page, verdite::MenuInput input) {
    using verdite::MenuInput;
    const bool first_column = page % page_columns == 0;
    int next = page;
    if (input == MenuInput::Up)
        next = page - page_columns;
    else if (input == MenuInput::Down)
        next = page + page_columns;
    else if (input == MenuInput::Right && first_column)
        next = page + 1;
    else if (input == MenuInput::Left && !first_column)
        next = page - 1;
    else if (input == MenuInput::Left && home.actions > 0)
        return page / page_columns * home.actions / page_lines(home);
    return home.actions + (next >= 0 && next < home.pages ? next : page);
}
} // namespace

int touch_home_step(TouchHome home, int focus, verdite::MenuInput input) {
    const int count = home.actions + home.pages;
    if (count <= 0)
        return 0;
    focus = std::clamp(focus, 0, count - 1);
    return focus < home.actions ? step_from_action(home, focus, input)
                                : step_from_page(home, focus - home.actions, input);
}

} // namespace kf::ext
