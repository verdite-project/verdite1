// Updating through the desktop launcher (update_install.h): started by a launcher that can update this copy
// (KF_LAUNCHER_UPDATES=1), the game leaves it the request (verdite/release_update.h) and quits the way closing the
// window does. Without such a launcher (the Mac, iOS, a developer's build) Update is not offered.
#include "update_install.h"

#include <kf/platform/user_folder.h>

#include <verdite/release_update.h>

#include <SDL3/SDL_events.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace kf::ext {
namespace {
constexpr const char *request_file_name = "update-request.json"; // the launcher's (launcher/session.cpp)

UpdateInstallView view;
} // namespace

bool update_install_offered() {
    const char *env = std::getenv("KF_LAUNCHER_UPDATES");
    return env && std::strcmp(env, "1") == 0;
}

void update_install_start(const std::string &tag) {
    if (!verdite::update_request_write(user_folder() / request_file_name, tag)) {
        view = {UpdateInstallView::State::failed, {}, "The launcher could not be left the request to update."};
        return;
    }
    std::printf("[update] the launcher installs %s once the game has quit\n", tag.c_str());
    view = {};
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;
    if (!SDL_PushEvent(&quit))
        std::printf("[update] cannot quit (%s): the update comes when the game is closed\n", SDL_GetError());
}

UpdateInstallView update_install_view() { return view; }

} // namespace kf::ext
