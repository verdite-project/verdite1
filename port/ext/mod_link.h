#pragma once
// Installing a mod from its page on verdite.org (docs/MODDING.md, "From verdite.org"). The launcher
// leaves the mod asked for in the user folder; the game takes it, gets the mod (mod_fetch.h) and shows
// one page over everything (port/ui/res/mod_link.rml): the progress, then what it is with Install and
// Cancel, then that it is on, or why not. Wired like the update notice (overlay.cpp).
#include <verdite/ui.h>

#include <SDL3/SDL_events.h>

namespace kf::ext {

void mod_link_start();   // says this game runs, so that the launcher leaves links to it
void mod_link_poll();    // on every host poll: takes a request, once a second
void mod_link_stop();    // stops a download
[[nodiscard]] bool mod_link_open();   // its page covers the game
bool mod_link_event(const SDL_Event &event);   // the page's keys and pad; true when it took the event
void mod_link_action(const verdite::ui::Action &action);   // a press on the page
void mod_link_frame();   // the page, before the interface is drawn

} // namespace kf::ext
