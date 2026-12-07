// The update's pages (update_page.h)
#include "update_page.h"

#include "self_update.h"
#include "window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <optional>

namespace launcher {
namespace {

enum class Shown { working, failed };

// "12.3 MB"
std::string megabytes(std::uint64_t bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

std::string bar_rml(const UpdateRun::View &view) {
    const int percent =
        view.total_bytes > 0 ? static_cast<int>(std::min<std::uint64_t>(100, view.done_bytes * 100 / view.total_bytes)) : 0;
    return "<div style=\"width: " + std::to_string(percent) + "%\"></div>";
}

std::string stage_text(const UpdateRun::View &view) {
    if (view.total_bytes > 0)
        return view.stage + ": " + megabytes(view.done_bytes) + " of " + megabytes(view.total_bytes);
    if (view.done_bytes > 0)
        return view.stage + ": " + megabytes(view.done_bytes);
    return view.stage;
}

class UpdatePages {
public:
    UpdatePages(const Installation &installation, const std::string &tag, std::span<const std::string> args)
        : installation_(installation), tag_(tag), args_(args) {
        start();
    }

    // One frame of the page shown; what the player or the update decided, once it has.
    std::optional<UpdateEnd> draw(Window &window) {
        return shown_ == Shown::working ? draw_working(window) : draw_failed(window);
    }

private:
    void start() {
        std::fprintf(stderr, "[launcher] updating to %s\n", tag_.c_str());
        run_ = std::make_unique<UpdateRun>(installation_, tag_);
        shown_ = Shown::working;
    }

    void fail(std::string why) {
        std::fprintf(stderr, "[launcher] the update stopped: %s\n", why.c_str());
        run_.reset();
        why_ = std::move(why);
        shown_ = Shown::failed;
    }

    std::optional<UpdateEnd> draw_working(Window &window) {
        const UpdateRun::View view = run_->view();
        if (view.state == UpdateRun::State::failed) {
            fail(view.why);
            return std::nullopt;
        }
        if (view.state == UpdateRun::State::ready) {
            std::string why = run_->install(args_);
            if (why.empty()) {
                std::fprintf(stderr, "[launcher] %s is in place; starting it\n", tag_.c_str());
                return UpdateEnd::restarted;
            }
            fail("It could not be put in place: " + why + ".");
            return std::nullopt;
        }
        if (window.take_action("stop")) {
            fail("The update was stopped. Nothing was changed.");
            return std::nullopt;
        }
        window.show_page("updating.rml");
        window.set_text("heading", "Updating to Verdite1 " + tag_);
        window.set_text("stage", stage_text(view));
        window.set_rml("bar", bar_rml(view));
        return std::nullopt;
    }

    std::optional<UpdateEnd> draw_failed(Window &window) {
        if (window.take_action("try-again")) {
            start();
            return std::nullopt;
        }
        if (window.take_action("download-page") && !SDL_OpenURL(release_page_url(tag_).c_str()))
            std::fprintf(stderr, "[launcher] cannot open the release's page: %s\n", SDL_GetError());
        if (window.take_action("play"))
            return UpdateEnd::play;
        if (window.take_action("close"))
            return UpdateEnd::closed;
        window.show_page("update_failed.rml");
        window.set_text("message", why_);
        return std::nullopt;
    }

    const Installation &installation_;
    const std::string &tag_;
    std::span<const std::string> args_;
    std::unique_ptr<UpdateRun> run_;
    Shown shown_ = Shown::working;
    std::string why_;
};

} // namespace

UpdateEnd run_update(const Installation &installation, const std::string &tag,
                     std::span<const std::string> launcher_args, const std::string &version_text) {
    std::unique_ptr<Window> window = Window::open("Verdite1");
    if (!window) {
        std::fprintf(stderr, "[launcher] no window for the update; this version plays\n");
        return UpdateEnd::play;
    }
    UpdatePages pages(installation, tag, launcher_args);
    while (window->begin_frame()) {
        if (std::optional<UpdateEnd> end = pages.draw(*window))
            return *end;
        window->set_text("version", version_text);
        window->end_frame();
    }
    return UpdateEnd::closed;
}

} // namespace launcher
