// The setup's pages (setup_pages.h)
#include "setup_pages.h"

#include "window.h"

#include <cstdio>
#include <string_view>
#include <utility>
#include <vector>

namespace launcher {
namespace {

// The work a page waits on (#working: what is being done, a bar), as one of the game's commands.
constexpr std::string_view working_rml = R"(
<div id="working" class="column hidden">
	<h1 id="doing"></h1>
	<div class="bar" id="bar"></div>
	<p class="dim">This takes a few seconds.</p>
</div>
)";

class PageWork {
public:
    enum class State { idle, running, done, failed };

    void start(std::vector<std::string> args) {
        command_ = GameCommand::start(args);
        error_ = command_ ? "" : "The game could not be started to do this. Is verdite1 beside the launcher?";
    }
    [[nodiscard]] bool running() const { return command_ != nullptr; }
    // Why the last command failed; "" when it did not.
    [[nodiscard]] const std::string &error() const { return error_; }

    // A frame: its progress shown, and, once it has ended, done or failed (error() says why).
    State draw(Window &window) {
        if (!command_)
            return State::idle;
        const bool still = command_->poll();
        show(window);
        if (still)
            return State::running;
        const CommandReport report = command_->report();
        const int code = command_->exit_code().value_or(1);
        command_.reset();
        if (code == 0 && report.first("done"))
            return State::done;
        error_ = report.first("error").value_or("The game stopped before it was done (exit code " +
                                                 std::to_string(code) + "). Its output is in the launcher's.");
        return State::failed;
    }
    // What the finished command said, kept from its last frame.
    [[nodiscard]] std::string said(std::string_view key) const { return said_.first(key).value_or(""); }

private:
    void show(Window &window) {
        said_ = command_->report();
        const std::optional<verdite::Progress> &progress = said_.progress();
        window.set_text("doing", progress ? progress->doing : "Starting");
        const int percent = static_cast<int>((progress ? progress->done : 0.0f) * 100.0f);
        window.set_rml("bar", "<div style=\"width: " + std::to_string(percent) + "%\"></div>");
    }

    std::unique_ptr<GameCommand> command_;
    CommandReport said_;
    std::string error_;
};

void show_working(Window &window, bool working) {
    window.set_classes("ask", working ? "column hidden" : "column");
    window.set_classes("working", working ? "column" : "column hidden");
}

// The game files there are now; the old answer stands when the game cannot say.
void refresh(DataStatus &status) {
    if (std::optional<DataStatus> now = read_data_status()) {
        now->english_failed = std::move(status.english_failed);
        status = std::move(*now);
    }
}

std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

// ---- The disc ----------------------------------------------------------------------------------------------------

const std::string disc_page_rml = std::string(R"(
<div id="ask" class="column">
	<div id="drop" data-action="choose-disc">
		<div class="disc"><div></div></div>
		<h1 id="drop-heading">Drop your disc here</h1>
		<p id="drop-sub" class="dim">or click to find it: a .cue, .bin, .iso or .chd</p>
	</div>
	<p>Needs the Japanese King's Field (SLPS-00017), original or with the English patch.</p>
	<p class="dim">Its game files are copied out once. The disc image itself is not changed.</p>
	<p id="disc-error" class="error"></p>
	<div id="path-row" class="row hidden">
		<input id="path" type="text" data-enter="use-path"/>
		<span class="button" data-action="use-path">Use this</span>
	</div>
	<span id="type-link" class="link" data-action="type-path">Type the path instead</span>
</div>
)") + std::string(working_rml);

class DiscPage final : public SetupPage {
public:
    DiscPage(DataStatus &status, std::string first_disc) : status_(status), first_disc_(std::move(first_disc)) {}

    PageAnswer draw(Window &window) override {
        if (status_.any() && !work_.running())
            return PageAnswer::next;
        window.set_rml("page", disc_page_rml);
        if (work_.running())
            return draw_working(window);
        if (!first_disc_.empty()) {
            import(window, std::exchange(first_disc_, std::string()));
            return PageAnswer::stay;
        }
        if (window.take_chooser_failure()) {
            typing_ = true;
            error_ = "There is no file chooser on this desktop: type the disc's path instead.";
        }
        if (std::optional<std::filesystem::path> given = window.take_file()) {
            import(window, utf8(*given));
            return PageAnswer::stay;
        }
        const bool choosing = window.choosing_file();
        if (window.take_action("choose-disc") && !choosing)
            window.choose_file("King's Field disc image", "cue;bin;iso;chd;CUE;BIN;ISO;CHD");
        if (window.take_action("type-path"))
            typing_ = true;
        if (window.take_action("use-path") && !window.field("path").empty()) {
            import(window, window.field("path"));
            return PageAnswer::stay;
        }
        show_asking(window, choosing);
        return PageAnswer::stay;
    }

private:
    void import(Window &window, const std::string &disc) {
        window.set_field("path", disc); // (kept to fix, should the player type it instead)
        std::printf("[launcher] copying the game files from %s\n", disc.c_str());
        work_.start({"--import-disc", disc});
        error_ = work_.error();
        show_working(window, work_.running());
    }

    PageAnswer draw_working(Window &window) {
        const PageWork::State state = work_.draw(window);
        if (state == PageWork::State::running)
            return PageAnswer::stay;
        show_working(window, false);
        if (state == PageWork::State::failed) {
            error_ = work_.error();
            return PageAnswer::stay;
        }
        status_.english_failed = work_.said("english-failed");
        refresh(status_);
        return status_.any() ? PageAnswer::next : PageAnswer::stay;
    }

    void show_asking(Window &window, bool choosing) {
        const bool over = window.file_over();
        window.set_classes("drop", over ? "over" : choosing ? "choosing" : "");
        window.set_text("drop-heading", over ? "Let go to use it" : choosing ? "Choosing..." : "Drop your disc here");
        window.set_text("drop-sub", choosing ? "in the window that opened" : "or click to find it: a .cue, .bin, .iso or .chd");
        window.set_text("disc-error", error_);
        window.set_classes("path-row", typing_ ? "row" : "row hidden");
        window.set_classes("type-link", typing_ ? "link hidden" : "link");
    }

    DataStatus &status_;
    std::string first_disc_;
    PageWork work_;
    std::string error_;
    bool typing_ = false;
};

// ---- English -----------------------------------------------------------------------------------------------------

const std::string english_page_rml = std::string(R"(
<div id="ask" class="column">
	<h1>Add English?</h1>
	<p class="lead">This is the original Japanese disc. Verdite1 can add John Osborne's English fan translation
	(v1.0), and keeps the Japanese too.</p>
	<p id="english-note" class="error"></p>
	<div class="buttons">
		<span id="download" class="button main" data-action="download">Download it</span>
		<span class="button" data-action="japanese">Play in Japanese</span>
	</div>
	<div id="drop" class="small" data-action="choose-patch">
		<h2 id="drop-heading">Or drop the translator's patch here</h2>
		<p id="drop-sub" class="dim">or click to find it: a .rar or .ppf</p>
	</div>
	<p id="english-error" class="error"></p>
	<p class="dim">You can also add it later in F1 &gt; General.</p>
</div>
)") + std::string(working_rml);

class EnglishPage final : public SetupPage {
public:
    explicit EnglishPage(DataStatus &status) : status_(status) {}

    PageAnswer draw(Window &window) override {
        if ((status_.english || !status_.japanese || japanese_) && !work_.running())
            return PageAnswer::next;
        window.set_rml("page", english_page_rml);
        if (work_.running())
            return draw_working(window);
        if (std::optional<std::filesystem::path> given = window.take_file()) {
            add(window, utf8(*given));
            return PageAnswer::stay;
        }
        if (window.take_action("download")) {
            add(window, "download");
            return PageAnswer::stay;
        }
        if (window.take_action("japanese")) {
            japanese_ = true;
            return PageAnswer::next;
        }
        const bool choosing = window.choosing_file();
        if (window.take_action("choose-patch") && !choosing)
            window.choose_file("The English patch", "rar;ppf;zip;7z;RAR;PPF;ZIP;7Z");
        show_asking(window, choosing);
        return PageAnswer::stay;
    }

private:
    void add(Window &window, const std::string &source) {
        work_.start({"--add-english", source});
        error_ = work_.error();
        show_working(window, work_.running());
    }

    PageAnswer draw_working(Window &window) {
        const PageWork::State state = work_.draw(window);
        if (state == PageWork::State::running)
            return PageAnswer::stay;
        show_working(window, false);
        if (state == PageWork::State::failed) {
            error_ = work_.error();
            return PageAnswer::stay;
        }
        refresh(status_);
        return status_.english ? PageAnswer::next : PageAnswer::stay;
    }

    void show_asking(Window &window, bool choosing) {
        const bool over = window.file_over();
        window.set_classes("drop", over ? "small over" : choosing ? "small choosing" : "small");
        window.set_text("drop-heading", over ? "Let go to use it" : "Or drop the translator's patch here");
        window.set_text("drop-sub", choosing ? "in the window that opened" : "or click to find it: a .rar or .ppf");
        window.set_text("english-note", status_.english_failed);
        window.set_text("english-error", error_);
        window.set_text("download", status_.english_failed.empty() ? "Download it" : "Try again");
    }

    DataStatus &status_;
    PageWork work_;
    std::string error_;
    bool japanese_ = false;
};

} // namespace

std::unique_ptr<SetupPage> make_disc_page(DataStatus &status, std::string first_disc) {
    return std::make_unique<DiscPage>(status, std::move(first_disc));
}

std::unique_ptr<SetupPage> make_english_page(DataStatus &status) {
    return std::make_unique<EnglishPage>(status);
}

} // namespace launcher
