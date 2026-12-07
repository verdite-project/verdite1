// The first start's setup (docs/LAUNCHER.md): a row of pages under the Verdite1 logo, one at a time. The disc comes
// first, then English when the disc gave only Japanese (setup_pages.h). The flow knows only the order; each page
// knows what it asks and where it keeps the answer. From holyland's launcher/setup_flow.h. Main thread.
#pragma once

#include <cstddef>
#include <memory>
#include <vector>

namespace launcher {

class Window;

enum class PageAnswer {
    stay, // still asking
    next, // answered, or nothing to ask: on to the page after
};

class SetupPage {
public:
    virtual ~SetupPage() = default;
    // A frame of the page, in the window's #page under the logo.
    virtual PageAnswer draw(Window &window) = 0;
};

class SetupFlow {
public:
    explicit SetupFlow(std::vector<std::unique_ptr<SetupPage>> pages);

    // Every page answered (at once when there are none).
    [[nodiscard]] bool finished() const { return at_ >= pages_.size(); }
    // The page shown; only while not finished.
    [[nodiscard]] SetupPage &page() { return *pages_[at_]; }
    [[nodiscard]] std::size_t page_number() const { return at_; } // from 0
    [[nodiscard]] std::size_t page_count() const { return pages_.size(); }

    void answer(PageAnswer answer);

private:
    std::vector<std::unique_ptr<SetupPage>> pages_;
    std::size_t at_ = 0;
};

} // namespace launcher
