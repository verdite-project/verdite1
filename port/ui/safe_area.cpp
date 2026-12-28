// A phone's safe area as a document's spacers (safe_area.h)
#include "safe_area.h"

#include "internal.hpp"

#include <verdite/ui.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <string>

namespace kf::ext {
namespace {
// The screen's edges a camera, a rounded corner or a system bar covers, in the frame's pixels.
struct Insets {
    int left_px = 0, top_px = 0, right_px = 0, bottom_px = 0;
};

Insets safe_insets() {
    SDL_Rect safe{};
    int width = 0, height = 0;
    if (!SDL_GetWindowSafeArea(window(), &safe) || !SDL_GetWindowSize(window(), &width, &height) ||
        safe.w <= 0 || safe.h <= 0)
        return {};
    const float density = std::max(SDL_GetWindowPixelDensity(window()), 1.0f);
    const auto px = [density](int points) {
        return static_cast<int>(static_cast<float>(std::max(points, 0)) * density);
    };
    return {px(safe.x), px(safe.y), px(width - safe.x - safe.w), px(height - safe.y - safe.h)};
}
} // namespace

void write_safe_area(verdite::ui::Document &page) {
    const Insets insets = safe_insets();
    const auto spacer = [&page](const char *id, const char *side, int px) {
        page.set_rml(id, "<div style=\"" + std::string(side) + ": " + std::to_string(px) +
                             "px\"></div>");
    };
    spacer("safe-left", "width", insets.left_px);
    spacer("safe-right", "width", insets.right_px);
    spacer("safe-top", "height", insets.top_px);
    spacer("safe-bottom", "height", insets.bottom_px);
}

} // namespace kf::ext
