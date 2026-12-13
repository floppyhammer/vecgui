#include "vecgui/app.h"

using namespace vecgui;

class TextInputShowcase : public Node {
    void on_ready() override {
        auto root_vbox = std::make_shared<VBoxContainer>();
        root_vbox->set_separation(20);
        root_vbox->set_position({48, 36});
        root_vbox->set_size({820, 440});
        add_child(root_vbox);

        auto status_label = std::make_shared<Label>();
        status_label->set_text("Status: Edit any LineEdit or TextEdit");

        std::weak_ptr<Label> weak_status = status_label;
        auto set_status = [weak_status](const std::string &msg) {
            if (auto lbl = weak_status.lock()) {
                lbl->set_text("Status: " + msg);
            }
        };

        auto columns = std::make_shared<HBoxContainer>();
        columns->set_separation(40);
        columns->set_container_sizing_v(ContainerSizingFlag::Fill);
        root_vbox->add_child(columns);
        root_vbox->add_child(status_label);

        // Left column: LineEdit showcase.
        auto left_col = std::make_shared<VBoxContainer>();
        left_col->set_separation(12);
        left_col->set_container_sizing_h(ContainerSizingFlag::Fill);
        columns->add_child(left_col);

        {
            auto title = std::make_shared<Label>();
            title->set_text("LineEdit (Single-Line)");
            left_col->add_child(title);
        }

        {
            auto search_edit = std::make_shared<LineEdit>();
            search_edit->set_placeholder_text("Search or press Enter to submit...");
            search_edit->set_container_sizing_h(ContainerSizingFlag::Fill);
            left_col->add_child(search_edit);
            search_edit->on_text_submitted.connect([set_status](const std::string &text) {
                set_status("Submitted: \"" + text + "\"");
            });
        }

        {
            auto pw_row = std::make_shared<HBoxContainer>();
            pw_row->set_separation(10);
            pw_row->set_container_sizing_h(ContainerSizingFlag::Fill);
            left_col->add_child(pw_row);

            auto password_edit = std::make_shared<LineEdit>();
            password_edit->set_placeholder_text("Password (secret)");
            password_edit->set_secret(true);
            password_edit->set_container_sizing_h(ContainerSizingFlag::Fill);
            pw_row->add_child(password_edit);

            auto show_pw = std::make_shared<CheckButton>();
            show_pw->set_text("Show");
            pw_row->add_child(show_pw);

            std::weak_ptr<LineEdit> weak_pw = password_edit;
            show_pw->on_toggled.connect([weak_pw, set_status](bool checked) {
                if (auto pw = weak_pw.lock()) {
                    pw->set_secret(!checked);
                    set_status(std::string("Password visibility: ") + (checked ? "visible" : "secret"));
                }
            });
        }

        {
            auto pin_edit = std::make_shared<LineEdit>();
            pin_edit->set_placeholder_text("PIN (numbers only, max 6)");
            pin_edit->set_numbers_only(true);
            pin_edit->set_max_length(6);
            pin_edit->set_container_sizing_h(ContainerSizingFlag::Fill);
            left_col->add_child(pin_edit);
            std::weak_ptr<LineEdit> weak_pin = pin_edit;
            pin_edit->on_text_changed.connect([weak_pin, set_status] {
                if (auto pin = weak_pin.lock()) {
                    set_status("PIN changed: " + pin->get_text());
                }
            });
        }

        {
            auto scroll_edit = std::make_shared<LineEdit>();
            scroll_edit->set_text("Long single-line text that scrolls horizontally without wrapping...");
            scroll_edit->set_container_sizing_h(ContainerSizingFlag::Fill);
            left_col->add_child(scroll_edit);
        }

        // Right column: TextEdit showcase.
        auto right_col = std::make_shared<VBoxContainer>();
        right_col->set_separation(12);
        right_col->set_container_sizing_h(ContainerSizingFlag::Fill);
        right_col->set_container_sizing_v(ContainerSizingFlag::Fill);
        columns->add_child(right_col);

        {
            auto title = std::make_shared<Label>();
            title->set_text("TextEdit (Multi-Line)");
            right_col->add_child(title);
        }

        {
            auto scroll = std::make_shared<ScrollContainer>();
            scroll->set_container_sizing_h(ContainerSizingFlag::Fill);
            scroll->set_container_sizing_v(ContainerSizingFlag::Fill);
            scroll->enable_hscroll(false);
            right_col->add_child(scroll);

            auto text_edit = std::make_shared<TextEdit>();
            text_edit->set_word_wrap(true);
            text_edit->set_container_sizing_h(ContainerSizingFlag::Fill);
            text_edit->set_text(
                "Multi-line TextEdit:\n"
                "- Supports Enter for newlines and Tab for indentation\n"
                "- Supports word wrapping and Up/Down/PageUp/PageDown navigation");
            scroll->add_child(text_edit);

            std::weak_ptr<TextEdit> weak_te = text_edit;
            text_edit->on_text_changed.connect([weak_te, set_status] {
                if (auto te = weak_te.lock()) {
                    set_status("TextEdit length: " + std::to_string(te->get_text().size()) + " bytes");
                }
            });
        }
    }
};

int main() {
    App app({920, 520});
    app.set_window_title("LineEdit & TextEdit Showcase");

    app.get_tree_root()->add_child(std::make_shared<TextInputShowcase>());

    app.main_loop();

    return EXIT_SUCCESS;
}
