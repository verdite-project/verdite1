#ifndef KF_UI_MENU_TABS_H
#define KF_UI_MENU_TABS_H
// The F1 menu's tabs, whichever way it is drawn (menu.cpp for keys, a pad and a mouse,
// touch_menu.cpp for a finger): the option table's pages in its order, then KF1's own pages
// (menu_page.h). A KF1 page with an option page's title takes that page's tab and carries its rows
// beneath its own (Online). Game thread.
#include "menu_page.h"

#include <verdite/menu_model.h>
#include <verdite/option_menu.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace kf::ext {

class MenuTabs final : public verdite::MenuRows {
  public:
    // document_path: the document its pages' fields live in.
    explicit MenuTabs(std::string document_path);
    ~MenuTabs() override;

    // Reads the option table again; its pages come and go with other settings.
    void refresh();

    // The KF1 page a tab shows, or null for an option page's.
    [[nodiscard]] MenuPage *page(int tab) const;
    [[nodiscard]] std::string title(int tab) const;
    // A tab by its title, or -1.
    [[nodiscard]] int tab_of(std::string_view wanted) const;
    // An option page's section titles; none for a KF1 page's own tab.
    [[nodiscard]] std::vector<std::string> section_titles(int tab) const;

    // The RML of verdite/option_menu.h, a KF1 page's own rows first.
    [[nodiscard]] std::string tabs_rml(const verdite::MenuModel &model) const;
    [[nodiscard]] std::string rows_rml(const verdite::MenuModel &model) const;
    [[nodiscard]] std::string touch_rows_rml(const verdite::MenuModel &model) const;
    [[nodiscard]] std::string choices_rml(const verdite::MenuModel &model) const;
    // The focused option row's help; empty on a KF1 page's own rows.
    [[nodiscard]] std::string help_rml(const verdite::MenuModel &model) const;
    [[nodiscard]] std::string focused_label(const verdite::MenuModel &model) const;

    // An option by its id, for a control outside its page (option_menu.h).
    [[nodiscard]] const verdite::OptionRowView *option(std::string_view id) const;
    void place_option(std::string_view id, double share, verdite::SlideStep step);

    int tab_count() const override;
    int row_count(int tab) const override;
    verdite::MenuRowShape shape(int tab, int row) const override;
    void choose(int tab, int row, int choice) override;
    void step(int tab, int row, int delta) override;
    void place(int tab, int row, double share, verdite::SlideStep step) override;
    void activate(int tab, int row) override;
    void listen(int tab, int row, int slot) override;
    void clear(int tab, int row, int slot) override;
    bool choice_enabled(int tab, int row, int choice) const override;

  private:
    struct MenuTab {
        int option_tab = -1;      // the option page it shows, or -1
        MenuPage *page = nullptr; // KF1's page above it, or null
    };

    [[nodiscard]] const MenuTab *at(int tab) const;
    // The KF1 page's rows, which come before the option page's.
    static int own_rows(const MenuTab &tab) {
        return tab.page ? tab.page->row_count() : 0;
    }
    [[nodiscard]] MenuPage *page_titled(std::string_view wanted) const;
    [[nodiscard]] bool placed(const MenuPage *candidate) const;
    void arrange();

    std::string document_path_;
    std::unique_ptr<verdite::BindingSlots> bindings_;
    verdite::OptionMenu options_;
    std::vector<std::unique_ptr<MenuPage>> pages_;
    std::vector<MenuTab> tabs_;
};

} // namespace kf::ext

#endif // KF_UI_MENU_TABS_H
