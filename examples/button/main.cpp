#include "vecgui/app.h"

using namespace vecgui;

class MyNode : public Node {
    std::shared_ptr<ToggleButtonGroup> button_group;

    void on_ready() override {
        auto root_vbox = std::make_shared<VBoxContainer>();
        root_vbox->set_separation(24);
        root_vbox->set_position({60, 40});
        add_child(root_vbox);

        auto status_label = std::make_shared<Label>();
        status_label->set_text("Status: Click any button to test");

        std::weak_ptr<Label> weak_status = status_label;
        auto set_status = [weak_status](const std::string &msg) {
            Logger::info(msg);
            if (auto lbl = weak_status.lock()) {
                lbl->set_text("Status: " + msg);
            }
        };

        auto columns = std::make_shared<HBoxContainer>();
        columns->set_separation(64);
        root_vbox->add_child(columns);
        root_vbox->add_child(status_label);

        // Left column: basic, icon, disabled, flat, toggle, and check buttons.
        auto left_col = std::make_shared<VBoxContainer>();
        left_col->set_separation(10);
        columns->add_child(left_col);

        {
            auto title = std::make_shared<Label>();
            title->set_text("Basic & Toggle Buttons");
            left_col->add_child(title);
        }

        {
            auto button = std::make_shared<Button>();
            button->set_text("Normal Button");
            button->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            left_col->add_child(button);
            button->on_triggered.connect([set_status] { set_status("Normal Button triggered"); });
        }

        {
            auto button = std::make_shared<Button>();
            button->set_text("Icon Button");
            button->set_icon_normal(
                std::make_shared<VectorImage>(get_context(), get_asset_dir("icons/Button.svg")));
            button->set_icon_tint_mode(Button::IconTintMode::FollowAccent);
            button->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            left_col->add_child(button);
            button->on_triggered.connect([set_status] { set_status("Icon Button triggered"); });
        }

        {
            auto button = std::make_shared<Button>();
            button->set_text("Toggle Button");
            button->set_toggle_mode(true);
            button->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            left_col->add_child(button);
            button->on_toggled.connect([set_status](bool toggled) {
                set_status(std::string("Toggle Button -> ") + (toggled ? "ON" : "OFF"));
            });
        }

        {
            auto button = std::make_shared<Button>();
            button->set_text("Flat Button");
            button->set_flat(true);
            button->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            left_col->add_child(button);
            button->on_triggered.connect([set_status] { set_status("Flat Button triggered"); });
        }

        {
            auto button = std::make_shared<Button>();
            button->set_text("Disabled Button");
            button->set_disabled(true);
            button->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            left_col->add_child(button);
        }

        {
            auto check_button = std::make_shared<CheckButton>();
            check_button->set_text("Check Button");
            check_button->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            left_col->add_child(check_button);
            check_button->on_toggled.connect([set_status](bool toggled) {
                set_status(std::string("CheckButton -> ") + (toggled ? "checked" : "unchecked"));
            });
        }

        // Right column: RadioButton group, MenuButton, and OptionButton.
        auto right_col = std::make_shared<VBoxContainer>();
        right_col->set_separation(12);
        right_col->debug_box = StyleBox::simple_outline();
        columns->add_child(right_col);

        {
            auto title = std::make_shared<Label>();
            title->set_text("Radio Group");
            right_col->add_child(title);

            button_group = std::make_shared<ToggleButtonGroup>();
            const char *radio_names[] = {"Choice A", "Choice B", "Choice C"};
            for (int i = 0; i < 3; ++i) {
                auto radio = std::make_shared<RadioButton>();
                radio->set_text(radio_names[i]);
                radio->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
                right_col->add_child(radio);
                button_group->add_button(radio);

                std::string label_text = radio_names[i];
                radio->on_toggled.connect([set_status, label_text](bool toggled) {
                    if (toggled) {
                        set_status("RadioButton -> " + label_text);
                    }
                });
                if (i == 0) {
                    radio->set_toggled_no_signal(true);
                }
            }
        }

        {
            auto title = std::make_shared<Label>();
            title->set_text("MenuButton & OptionButton");
            right_col->add_child(title);

            auto menu_btn = std::make_shared<MenuButton>();
            menu_btn->set_text("File Actions");
            menu_btn->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            right_col->add_child(menu_btn);

            if (auto menu = menu_btn->get_popup_menu().lock()) {
                menu->create_item("New");
                menu->create_item("Open");
                menu->create_item("Save");
                std::weak_ptr<PopupMenu> weak_menu = menu;
                menu->on_item_selected.connect([set_status, weak_menu](uint32_t idx) {
                    if (auto m = weak_menu.lock()) {
                        set_status("MenuButton action -> " + m->get_item_text(idx));
                    }
                });
            }

            auto option_btn = std::make_shared<OptionButton>();
            option_btn->add_item("Low Quality", "low");
            option_btn->add_item("Medium Quality", "medium");
            option_btn->add_item("High Quality", "high");
            option_btn->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            right_col->add_child(option_btn);

            std::weak_ptr<OptionButton> weak_option = option_btn;
            option_btn->on_item_selected.connect([set_status, weak_option](uint32_t idx) {
                if (auto opt = weak_option.lock()) {
                    set_status("OptionButton -> " + opt->get_selected_item_text() +
                               " (meta=" + opt->get_selected_item_meta() + ")");
                }
            });
        }
    }
};

int main() {
    App app({960, 480});
    app.set_window_title("Button Showcase");

    app.get_tree_root()->add_child(std::make_shared<MyNode>());

    app.main_loop();

    return EXIT_SUCCESS;
}
