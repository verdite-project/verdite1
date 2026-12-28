#include "../ui/touch_home.h"

#include <doctest/doctest.h>

using kf::ext::touch_home_step;
using kf::ext::TouchHome;
using verdite::MenuInput;

TEST_CASE("the touch menu's focus walks its actions and pages") {
    constexpr TouchHome home{4, 9}; // pages 4..12: five lines, the last with one
    CHECK(touch_home_step(home, 0, MenuInput::Up) == 0);
    CHECK(touch_home_step(home, 0, MenuInput::Down) == 1);
    CHECK(touch_home_step(home, 3, MenuInput::Down) == 3);
    CHECK(touch_home_step(home, 0, MenuInput::Left) == 0);
    CHECK(touch_home_step(home, 0, MenuInput::Right) == 4);
    CHECK(touch_home_step(home, 4, MenuInput::Right) == 5);
    CHECK(touch_home_step(home, 5, MenuInput::Right) == 5);
    CHECK(touch_home_step(home, 5, MenuInput::Left) == 4);
    CHECK(touch_home_step(home, 4, MenuInput::Left) == 0);
    CHECK(touch_home_step(home, 4, MenuInput::Up) == 4);
    CHECK(touch_home_step(home, 5, MenuInput::Down) == 7);
    CHECK(touch_home_step(home, 11, MenuInput::Down) == 11); // nothing under it
    CHECK(touch_home_step(home, 12, MenuInput::Right) == 12);
}

TEST_CASE("the touch menu's focus stays among its items whatever there is") {
    for (int actions = 0; actions <= 5; ++actions)
        for (int pages = 0; pages <= 11; ++pages)
            for (int focus = -1; focus <= actions + pages; ++focus)
                for (const MenuInput input :
                     {MenuInput::Up, MenuInput::Down, MenuInput::Left, MenuInput::Right}) {
                    const int next = touch_home_step({actions, pages}, focus, input);
                    CHECK(next >= 0);
                    CHECK((next < actions + pages || (next == 0 && actions + pages == 0)));
                }
}
