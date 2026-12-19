// What a problem report says that SDL, the renderer and the game know (report_facts.h).
#include "report_facts.h"

#include "build_info.h"
#include "internal.hpp"
#include "place_names.h"

#include <kf/game/player.h>
#include <kf/platform/automap.h>
#include <kf/platform/host.h>
#include <kf/platform/input.h>
#include <kf/platform/language.h>
#include <kf/platform/language_runtime.h>
#include <kf/platform/user_folder.h>
#include <kf/renderer/frontend.h>

#include <verdite/pc_facts.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

namespace kf::ext {
namespace {

constexpr double ns_per_s = 1e9;

std::string format(const char *pattern, auto... values) {
    std::array<char, 512> text{};
    const int length = std::snprintf(text.data(), text.size(), pattern, values...);
    if (length < 0)
        return {};
    return {text.data(), std::min(static_cast<std::size_t>(length), text.size() - 1)};
}

const char *or_unknown(const char *text) {
    return text != nullptr && text[0] != 0 ? text : "?";
}

std::string build_facts() {
    std::string out = std::string(product_name) + ": " + KF_VERSION + " (" + KF_BUILD_COMMIT + ")\nBuild: ";
    out += KF_RELEASE ? "a release" : "a developer's build";
    out += std::string(", ") + KF_BUILD_TYPE;
#if defined(__clang__)
    out += format("; clang %s\n", __clang_version__);
#elif defined(__GNUC__)
    out += format("; gcc %s\n", __VERSION__);
#else
    out += "\n";
#endif
    const int sdl = SDL_GetVersion();
    out += format("SDL: %d.%d.%d (%s)\n", SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl),
                  SDL_VERSIONNUM_MICRO(sdl), or_unknown(SDL_GetRevision()));
    return out;
}

std::string display_facts() {
    std::string out;
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    for (int index = 0; displays != nullptr && index < count; ++index) {
        const SDL_DisplayID display = displays[index];
        out += format("Display %d: %s", index + 1, or_unknown(SDL_GetDisplayName(display)));
        if (const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(display))
            out += format(", %d x %d at %.2f Hz, pixel density %.2f", mode->w, mode->h,
                          static_cast<double>(mode->refresh_rate), static_cast<double>(mode->pixel_density));
        out += format(", scale %.2f%s\n", static_cast<double>(SDL_GetDisplayContentScale(display)),
                      display == SDL_GetPrimaryDisplay() ? " (primary)" : "");
    }
    SDL_free(displays);
    return out.empty() ? "Displays: none found\n" : out;
}

std::string window_facts() {
    std::string out;
    if (SDL_Window *shown = window()) {
        int width = 0, height = 0, width_px = 0, height_px = 0;
        SDL_GetWindowSize(shown, &width, &height);
        SDL_GetWindowSizeInPixels(shown, &width_px, &height_px);
        const SDL_WindowFlags flags = SDL_GetWindowFlags(shown);
        const char *mode = "windowed";
        if ((flags & SDL_WINDOW_FULLSCREEN) != 0)
            mode = SDL_GetWindowFullscreenMode(shown) != nullptr ? "exclusive fullscreen" : "fullscreen";
        out += format("Window: %d x %d (%d x %d pixels), on %s, %s%s\n", width, height, width_px, height_px,
                      or_unknown(SDL_GetDisplayName(SDL_GetDisplayForWindow(shown))), mode,
                      (flags & SDL_WINDOW_MAXIMIZED) != 0 ? ", maximized" : "");
    }
    out += format("Video driver: %s\n", or_unknown(SDL_GetCurrentVideoDriver()));
    return out;
}

std::string sound_facts() {
    std::string out = format("Sound driver: %s", or_unknown(SDL_GetCurrentAudioDriver()));
    SDL_AudioSpec spec{};
    int frames = 0;
    if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &frames))
        out += format("; default output %d Hz, %d channels, %d frames a buffer", spec.freq, spec.channels, frames);
    return out + "\n";
}

std::string controller_facts() {
    std::string out;
    int count = 0;
    SDL_JoystickID *pads = SDL_GetGamepads(&count);
    for (int index = 0; pads != nullptr && index < count; ++index)
        out += format("Controller %d: %s (%s, %04x:%04x)\n", index + 1, or_unknown(SDL_GetGamepadNameForID(pads[index])),
                      or_unknown(SDL_GetGamepadStringForType(SDL_GetGamepadTypeForID(pads[index]))),
                      static_cast<unsigned>(SDL_GetJoystickVendorForID(pads[index])),
                      static_cast<unsigned>(SDL_GetJoystickProductForID(pads[index])));
    SDL_free(pads);
    return out.empty() ? "Controllers: none\n" : out;
}

const char *tier_name(Tier tier) {
    switch (tier) {
    case Tier::Classic: return "Classic";
    case Tier::Balanced: return "Balanced";
    case Tier::Enhanced: return "Enhanced";
    }
    return "?";
}

std::string mod_facts() {
    const std::vector<verdite::ModInfo> mods = mods_list();
    std::string out = format("Mods: %d running of %zu installed%s\n", mods_loaded_count(), mods.size(),
                             mods_off_in_room() ? " (off in this room)" : "");
    for (const verdite::ModInfo &mod : mods) {
        if (!mod.enabled)
            continue;
        const char *state = mod.state == verdite::ModState::Failed ? "failed" : mod.held ? "held" : "on";
        out += "  " + mod.id + " " + mod.version + " (" + state + ")\n";
    }
    return out;
}

bool in_play() {
    return host_input_context() != InputContext::Opening && player_state.vitals.maximum_hp != 0;
}

} // namespace

std::string report_system_facts() {
    return build_facts() + verdite::pc_facts(user_dir()) + "Renderer: " + renderer_description() + "\n" +
           display_facts() + window_facts() + sound_facts() + controller_facts();
}

std::string report_system_facts_after_run() {
    return build_facts() + verdite::pc_facts(user_dir()) +
           "Renderer, displays, window, sound, controllers: the crash report has them, when there is one\n";
}

std::string report_run_facts() {
    std::string out = format("Running for: %.0f s\nFrames presented: %llu\n",
                             static_cast<double>(host_clock_ns()) / ns_per_s,
                             static_cast<unsigned long long>(host_frames_presented()));
    out += format("Language: %s\n", language_name(game_language()));
    out += "Game data: " + language_folder(game_language()) + "\n";
    out += format("Doing: %s\n", input_context_name(host_input_context()));
    out += format("Picture: the %s tier\n", tier_name(renderer_tier()));
    const OnlineStatus online = online_status();
    out += online.in_room ? "Online: in a room\n" : online.joining ? "Online: joining a room\n" : "Online: no\n";
    return out + mod_facts();
}

std::string report_where() {
    if (!in_play())
        return format("Not in play (%s: the title screen, the opening or a movie)",
                      input_context_name(host_input_context()));
    const auto &progress = player_state.progress_state;
    std::string out = format("Floor %d", static_cast<int>(progress.current_floor));
    if (const std::string place = place_name_at(automap_snapshot()); !place.empty())
        out += ", " + place;
    const auto &at = player_state.camera_position;
    const auto &vitals = player_state.vitals;
    out += format(", at %d, %d, %d. Level %d, HP %d/%d, MP %d/%d", static_cast<int>(at.vx), static_cast<int>(at.vy),
                  static_cast<int>(at.vz), static_cast<int>(progress.level), static_cast<int>(vitals.current_hp),
                  static_cast<int>(vitals.maximum_hp), static_cast<int>(vitals.current_mp),
                  static_cast<int>(vitals.maximum_mp));
    return out;
}

} // namespace kf::ext
