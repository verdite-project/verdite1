// The option menu's rows as controls for a finger (verdite/option_menu.h)
#include <verdite/option_menu.h>

#include <verdite/rml_text.h>

#include <cstdio>

namespace verdite {

namespace {

// Choices side by side on their row, while they are few and short; more go to a list of their own.
constexpr size_t most_picks = 3;
constexpr size_t most_pick_letters = 24;

bool fits_on_row(const OptionRow &option) {
    size_t letters = 0;
    for (const OptionChoice &choice : option.choices) {
        letters += choice.label.size();
    }
    return option.choices.size() <= most_picks && letters <= most_pick_letters;
}

// The parts that press or show one choice, wherever it is drawn.
std::string pick_attributes(int index, int choice, const std::string &classes) {
    std::string out = " data-action=\"pick\" data-value=\"" + std::to_string(index) + ":" +
                      std::to_string(choice) + "\"";
    return classes.empty() ? out : out + " class=\"" + classes + "\"";
}

std::string picks_rml(int index, const OptionRowView &row) {
    const int current = option_choice_index(*row.row, row.value);
    std::string out = "<picks>";
    for (size_t i = 0; i < row.row->choices.size(); i++) {
        const int choice = static_cast<int>(i);
        out += "<pick" + pick_attributes(index, choice, choice == current ? "chosen" : "") + ">" +
               rml_escaped(row.row->choices[i].label) + "</pick>";
    }
    return out + "</picks>";
}

std::string slider_rml(int index, const OptionRowView &row) {
    char percent[32];
    std::snprintf(percent, sizeof percent, "%.1f%%",
                  option_number_share(*row.row, row.value) * 100.0);
    const std::string slide =
        row.state.enabled ? " data-slide=\"slide\" data-value=\"" + std::to_string(index) + "\""
                          : "";
    return "<slider" + slide + "><track><fill style=\"width: " + percent +
           "\"/><knob style=\"left: " + percent + "\"/></track></slider>";
}

std::string value_text_rml(const OptionRowView &row) {
    if (const std::string *text = std::get_if<std::string>(&row.value);
        text && row.row->kind == OptionKind::Status) {
        return "<value>" + rml_escaped(*text) + "</value>";
    }
    return "<value>" + rml_escaped(option_value_label(*row.row, row.value)) + "</value>";
}

} // namespace

std::string OptionMenu::touch_control_rml(const MenuModel &model, int index, MenuRowKind kind,
                                          const OptionRowView &row) const {
    switch (kind) {
    case MenuRowKind::Toggle:
        return "<switch><knob/></switch>";
    case MenuRowKind::Choice:
        return row.state.enabled && fits_on_row(*row.row) ? picks_rml(index, row)
                                                          : value_text_rml(row) + "<more/>";
    case MenuRowKind::Number:
        return value_text_rml(row) + slider_rml(index, row);
    case MenuRowKind::Status:
        return value_text_rml(row);
    case MenuRowKind::Binding:
        return slots_rml(model, index, row);
    case MenuRowKind::Action:
        return "<more/>";
    case MenuRowKind::Heading:
        break;
    }
    return {};
}

std::string OptionMenu::touch_row_rml(const MenuModel &model, int tab, int row_index, int index,
                                      const Line &line) const {
    if (line.row == nullptr) {
        return "<row class=\"heading\">" + rml_escaped(line.heading) + "</row>";
    }
    const OptionRowView &row = *line.row;
    const MenuRowKind kind = shape(tab, row_index).kind;
    const std::string here = std::to_string(index);
    std::string out =
        "<row id=\"row-" + here + "\" class=\"" + row_classes(model, tab, row_index, index) + "\"";
    if (kind != MenuRowKind::Number && row.state.enabled) {
        out += " data-action=\"row\" data-value=\"" + here + "\"";
    }
    out += "><words><label>" + rml_escaped(row.row->label) + "</label>";
    if (!row.row->help.empty()) {
        out += "<about>" + rml_escaped(row.row->help) + "</about>";
    }
    if (!row.state.note.empty()) {
        out += "<note>" + rml_escaped(row.state.note) + "</note>";
    }
    return out + "</words>" + touch_control_rml(model, index, kind, row) + "</row>";
}

std::string OptionMenu::touch_rows_rml(const MenuModel &model, int tab, int first_row) const {
    std::string out;
    if (tab < 0 || tab >= tab_count()) {
        return out;
    }
    const std::vector<Line> &lines = lines_[static_cast<size_t>(tab)];
    for (size_t i = 0; i < lines.size(); i++) {
        const int row_index = static_cast<int>(i);
        out += touch_row_rml(model, tab, row_index, first_row + row_index, lines[i]);
    }
    return out;
}

std::string OptionMenu::choices_rml(const MenuModel &model, int tab, int first_row) const {
    const OptionRowView *row = row_at(tab, model.row() - first_row);
    if (row == nullptr || row->row->kind != OptionKind::Choice) {
        return {};
    }
    std::string out;
    if (!row->row->help.empty()) {
        out += "<about>" + rml_escaped(row->row->help) + "</about>";
    }
    const int current = option_choice_index(*row->row, row->value);
    for (size_t i = 0; i < row->row->choices.size(); i++) {
        const int choice = static_cast<int>(i);
        std::string classes = choice == model.list_choice() ? "highlighted" : "";
        if (choice == current) {
            classes += classes.empty() ? "chosen" : " chosen";
        }
        out += "<choice id=\"choice-" + std::to_string(i) + "\"" +
               pick_attributes(model.row(), choice, classes) + "><radio><dot/></radio>" +
               rml_escaped(row->row->choices[i].label) + "</choice>";
    }
    return out;
}

} // namespace verdite
