// The F1 menu's Report page: one row that makes a problem report (problem_report.cpp), and what the
// last one did.
#include "menu_page.h"

#include "internal.hpp"

#include <verdite/ui.h>

namespace kf::ext {
namespace {
constexpr const char *intro =
    "Something went wrong? Make a report: the game saves a file with its log, your PC's details, your "
    "settings, a screenshot and your saves, and opens a form on GitHub in your browser, with the folder that "
    "holds the file. Say what happened in the form and drag the file into it.";
constexpr const char *privacy =
    "The report is posted where anyone can read it. Your user name, your computer's name and e-mail "
    "addresses are taken out; your saves (your character) go in as they are. The game sends nothing itself.";

class ReportPage final : public MenuPage {
public:
    std::string title() const override { return "Report"; }

    int row_count() const override { return 1; }
    verdite::MenuRowShape shape(int) const override { return {verdite::MenuRowKind::Action}; }
    void activate(int, verdite::ui::Document &) override { problem_report_start(); }
    std::string rows_rml(const verdite::MenuModel &model) const override {
        return menu_row_rml(model, 0, "Make a report", "", "action");
    }

    std::string part_rml() const override {
        return std::string("<div class=\"page-text\">") + intro + "</div><p class=\"dim\">" + privacy +
               "</p><p id=\"report-status\"></p>";
    }
    void update(verdite::ui::Document &page) override { page.set_text("report-status", problem_report_status()); }
};
} // namespace

std::unique_ptr<MenuPage> make_report_page() {
    return std::make_unique<ReportPage>();
}

} // namespace kf::ext
