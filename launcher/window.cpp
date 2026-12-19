// The launcher's window (window.h)
#include "window.h"

#include <SDL3/SDL.h>

#include <verdite/ui.h>
#include <verdite/ui_sdl.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

// cmake/ui_assets.cmake: the launcher's pages, the menu's fonts and logo, carried in the launcher.
std::span<const verdite::ui::Asset> launcher_ui_assets();

namespace launcher {
namespace {

constexpr int width_dp = 900, height_dp = 640; // the window's size at a display scale of 1
constexpr Sint32 idle_wait_ms = 100;           // a command's progress and the chooser's answer still show this soon
constexpr int shot_frame = 10;                 // VERDITE1_LAUNCHER_SHOT: the frame saved, once the page has settled
constexpr int press_frame = 3;                 // VERDITE1_LAUNCHER_PRESS: the frame it presses at

constexpr std::array<verdite::ui::FontFace, 2> font_faces = {{
    {"fonts/Cabin-Regular.ttf", "Cabin"},
    {"fonts/Cabin-Bold.ttf", "Cabin", true},
}};

// VERDITE1_LAUNCHER_SHOT=FILE.bmp (checking the pages without a screenshot of the desktop): the window's picture at
// its tenth frame.
void save_shot(SDL_Renderer *renderer, int frame) {
    const char *file = SDL_getenv("VERDITE1_LAUNCHER_SHOT");
    if (!file || !*file || frame != shot_frame)
        return;
    SDL_Surface *picture = SDL_RenderReadPixels(renderer, nullptr);
    if (!picture || !SDL_SaveBMP(picture, file))
        std::fprintf(stderr, "[launcher] VERDITE1_LAUNCHER_SHOT: %s\n", SDL_GetError());
    else
        std::fprintf(stderr, "[launcher] saved the window's picture to %s\n", file);
    SDL_DestroySurface(picture);
}

// VERDITE1_LAUNCHER_PRESS=ACTION (checking a button without a pointer): the page's button with that data-action,
// pressed once after its third frame.
std::optional<verdite::ui::Action> test_press(int frames_drawn) {
    const char *action = SDL_getenv("VERDITE1_LAUNCHER_PRESS");
    if (!action || !*action || frames_drawn != press_frame)
        return std::nullopt;
    return verdite::ui::Action{verdite::ui::ActionKind::Press, {}, action, {}};
}

// The display's scale (150% is 1.5), for a readable window on a dense screen.
float display_scale() {
    return std::clamp(SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()), 1.0f, 3.0f);
}

// Written by SDL's callback, on whatever thread SDL calls it; read on the main thread. SDL keeps the filters'
// pointers until it calls back, so they live here, which lives that long.
struct ChooserAnswer {
    std::mutex mutex;
    bool open = false;
    bool failed = false;
    std::optional<std::filesystem::path> file;
    std::string what, extensions;
    std::array<SDL_DialogFileFilter, 2> filters{};
};

// SDL's callback with the chooser's answer: the chosen files, an empty list when the player chose none, or nullptr
// when the chooser could not open. `answer` is SDL's own shared_ptr to the answer, given up here.
void chooser_done(void *answer, const char *const *files, int) {
    const std::unique_ptr<std::shared_ptr<ChooserAnswer>> kept(static_cast<std::shared_ptr<ChooserAnswer> *>(answer));
    const std::lock_guard lock((*kept)->mutex);
    (*kept)->open = false;
    if (!files) {
        std::fprintf(stderr, "[launcher] the system's file chooser: %s\n", SDL_GetError());
        (*kept)->failed = true;
    } else if (files[0]) {
        (*kept)->file = std::filesystem::path(reinterpret_cast<const char8_t *>(files[0]));
    }
}

std::filesystem::path utf8_path(const char *text) {
    return std::filesystem::path(reinterpret_cast<const char8_t *>(text));
}

} // namespace

struct Window::State {
    // (declared in the order they go: the screen before SDL's renderer and window)
    struct Sdl {
        SDL_Window *window = nullptr;
        SDL_Renderer *renderer = nullptr;
        Sdl() = default;
        ~Sdl() {
            if (renderer)
                SDL_DestroyRenderer(renderer);
            if (window)
                SDL_DestroyWindow(window);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
        Sdl(const Sdl &) = delete;
        Sdl &operator=(const Sdl &) = delete;
    } sdl;
    verdite::ui::SdlScreenHost host{"[launcher]"};
    std::unique_ptr<verdite::ui::SdlFrameRenderer> renderer;
    std::unique_ptr<verdite::ui::Screen> screen;
    std::map<std::string, verdite::ui::Document *, std::less<>> pages;
    verdite::ui::Document *page = nullptr;
    std::vector<verdite::ui::Action> actions;
    bool typing = false;
    int frames_drawn = 0;
    bool pressed_for_test = false; // VERDITE1_LAUNCHER_PRESS, once
    bool file_over = false;
    std::optional<std::filesystem::path> dropped;
    std::shared_ptr<ChooserAnswer> chooser = std::make_shared<ChooserAnswer>();

    void process(const SDL_Event &event);
    void follow_typing();
};

std::unique_ptr<Window> Window::open(const char *title) {
    // the desktop entry's name (packaging/appimage/verdite1.desktop): Wayland desktops take the icon from it
    SDL_SetHint(SDL_HINT_APP_ID, "verdite1");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "[launcher] no window: %s\n", SDL_GetError());
        return nullptr;
    }
    auto state = std::make_unique<State>();
    const float scale = display_scale();
    state->sdl.window = SDL_CreateWindow(title, static_cast<int>(width_dp * scale), static_cast<int>(height_dp * scale),
                                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!state->sdl.window) {
        std::fprintf(stderr, "[launcher] no window: %s\n", SDL_GetError());
        return nullptr;
    }
    state->sdl.renderer = SDL_CreateRenderer(state->sdl.window, nullptr);
    if (!state->sdl.renderer)
        state->sdl.renderer = SDL_CreateRenderer(state->sdl.window, SDL_SOFTWARE_RENDERER);
    if (!state->sdl.renderer) {
        std::fprintf(stderr, "[launcher] nothing to draw the window with: %s\n", SDL_GetError());
        return nullptr;
    }
    std::printf("[launcher] drawing with SDL's %s renderer\n", SDL_GetRendererName(state->sdl.renderer));
    if (!SDL_SetRenderVSync(state->sdl.renderer, 1))
        std::fprintf(stderr, "[launcher] no vsync for the window: %s\n", SDL_GetError());
    state->renderer = std::make_unique<verdite::ui::SdlFrameRenderer>(state->sdl.renderer);
    verdite::ui::ScreenSetup setup;
    setup.host = &state->host;
    setup.assets = launcher_ui_assets();
    setup.fonts = font_faces;
    state->screen = verdite::ui::Screen::open(setup);
    if (!state->screen)
        return nullptr;
    return std::unique_ptr<Window>(new Window(std::move(state)));
}

Window::Window(std::unique_ptr<State> state) : state_(std::move(state)) {}

Window::~Window() = default;

void Window::State::process(const SDL_Event &event) {
    const float density = std::max(SDL_GetWindowPixelDensity(sdl.window), 1.0f); // (pointer events are in points)
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        screen->pointer_move(event.motion.x * density, event.motion.y * density);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_LEFT)
            screen->pointer_down(event.button.x * density, event.button.y * density);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_LEFT)
            screen->pointer_up(event.button.x * density, event.button.y * density);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        screen->wheel(-event.wheel.y);
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        screen->pointer_leave();
        break;
    case SDL_EVENT_KEY_DOWN:
        if (const auto key = verdite::ui::sdl_text_key(event.key); key && screen->wants_text())
            screen->key(*key, (event.key.mod & SDL_KMOD_SHIFT) ? verdite::ui::KeyMods::Shift : verdite::ui::KeyMods::None);
        break;
    case SDL_EVENT_TEXT_INPUT:
        screen->text_input(event.text.text);
        break;
    // a drag over the window: begun, moving, then dropped or gone (complete)
    case SDL_EVENT_DROP_BEGIN:
    case SDL_EVENT_DROP_POSITION:
        file_over = true;
        break;
    case SDL_EVENT_DROP_FILE:
        file_over = false;
        if (event.drop.data && !dropped)
            dropped = utf8_path(event.drop.data); // (the first of several)
        break;
    case SDL_EVENT_DROP_COMPLETE:
        file_over = false;
        break;
    default:
        break;
    }
}

void Window::State::follow_typing() {
    const bool wanted = screen->wants_text();
    if (wanted == typing)
        return;
    typing = wanted;
    if (!(wanted ? SDL_StartTextInput(sdl.window) : SDL_StopTextInput(sdl.window)))
        std::fprintf(stderr, "[launcher] text input: %s\n", SDL_GetError());
}

bool Window::begin_frame() {
    State &s = *state_;
    s.actions.clear();
    SDL_Event event;
    bool open = true;
    if (SDL_WaitEventTimeout(&event, idle_wait_ms)) {
        do {
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(s.sdl.window)))
                open = false;
            else
                s.process(event);
        } while (SDL_PollEvent(&event));
    }
    while (std::optional<verdite::ui::Action> action = s.screen->take_action())
        s.actions.push_back(std::move(*action));
    if (std::optional<verdite::ui::Action> pressed = test_press(s.frames_drawn); pressed && !s.pressed_for_test) {
        s.pressed_for_test = true;
        s.actions.push_back(std::move(*pressed));
    }
    return open;
}

void Window::end_frame() {
    State &s = *state_;
    int width_px = 0, height_px = 0;
    if (!SDL_GetWindowSizeInPixels(s.sdl.window, &width_px, &height_px) || width_px <= 0 || height_px <= 0)
        return; // (minimised)
    const float dp = SDL_GetWindowDisplayScale(s.sdl.window);
    s.screen->resize(width_px, height_px, dp > 0 ? dp : 1.0f);
    s.follow_typing();
    const verdite::ui::Frame &frame = s.screen->draw();
    SDL_SetRenderDrawColor(s.sdl.renderer, 7, 8, 14, 255); // (launcher.rcss: the window's gradient at its foot)
    SDL_RenderClear(s.sdl.renderer);
    s.renderer->draw(frame);
    save_shot(s.sdl.renderer, ++s.frames_drawn);
    SDL_RenderPresent(s.sdl.renderer);
}

void Window::show_page(std::string_view document) {
    State &s = *state_;
    auto found = s.pages.find(document);
    if (found == s.pages.end()) {
        verdite::ui::Document *loaded = s.screen->load(document);
        if (!loaded)
            return;
        found = s.pages.emplace(std::string(document), loaded).first;
    }
    if (s.page == found->second)
        return;
    if (s.page)
        s.page->hide();
    s.page = found->second;
    s.page->show();
}

void Window::set_rml(std::string_view id, std::string_view rml) {
    if (state_->page)
        state_->page->set_rml(id, rml);
}

void Window::set_text(std::string_view id, std::string_view text) {
    if (state_->page)
        state_->page->set_text(id, text);
}

void Window::set_classes(std::string_view id, std::string_view classes) {
    if (state_->page)
        state_->page->set_classes(id, classes);
}

std::string Window::field(std::string_view id) const {
    return state_->page ? state_->page->field(id) : std::string();
}

void Window::set_field(std::string_view id, std::string_view value) {
    if (state_->page)
        state_->page->set_field(id, value);
}

bool Window::take_action(std::string_view action) {
    auto &actions = state_->actions;
    const auto found = std::find_if(actions.begin(), actions.end(), [action](const verdite::ui::Action &each) {
        return each.kind != verdite::ui::ActionKind::Hover && each.name == action;
    });
    if (found == actions.end())
        return false;
    actions.erase(found);
    return true;
}

void Window::choose_file(const char *what, const char *extensions) {
    std::shared_ptr<ChooserAnswer> &chooser = state_->chooser;
    {
        const std::lock_guard lock(chooser->mutex);
        if (chooser->open)
            return;
        chooser->open = true;
        chooser->what = what;
        chooser->extensions = extensions;
        chooser->filters[0] = SDL_DialogFileFilter{chooser->what.c_str(), chooser->extensions.c_str()};
        chooser->filters[1] = SDL_DialogFileFilter{"All files", "*"};
    }
    // (unlocked: where SDL answers at once, on this thread, its callback takes the lock.) SDL holds a copy of the
    // shared answer, which chooser_done gives up; if it never calls back, that copy lasts to the end.
    auto for_sdl = std::make_unique<std::shared_ptr<ChooserAnswer>>(chooser);
    SDL_ShowOpenFileDialog(&chooser_done, for_sdl.release(), state_->sdl.window, chooser->filters.data(),
                           static_cast<int>(chooser->filters.size()), nullptr, false);
}

bool Window::choosing_file() const {
    const std::lock_guard lock(state_->chooser->mutex);
    return state_->chooser->open;
}

bool Window::take_chooser_failure() {
    const std::lock_guard lock(state_->chooser->mutex);
    return std::exchange(state_->chooser->failed, false);
}

bool Window::file_over() const {
    return state_->file_over;
}

std::optional<std::filesystem::path> Window::take_file() {
    if (state_->dropped)
        return std::exchange(state_->dropped, std::nullopt);
    const std::lock_guard lock(state_->chooser->mutex);
    return std::exchange(state_->chooser->file, std::nullopt);
}

void open_folder(const std::string &folder) {
    std::string url = "file://";
#ifdef _WIN32
    url += '/';
#endif
    for (char c : folder) {
        if (c == '\\')
            url += '/';
        else if (c == ' ')
            url += "%20";
        else if (c == '%')
            url += "%25";
        else if (c == '#')
            url += "%23";
        else
            url += c;
    }
    if (!SDL_OpenURL(url.c_str()))
        std::fprintf(stderr, "[launcher] cannot open %s: %s\n", url.c_str(), SDL_GetError());
}

} // namespace launcher
