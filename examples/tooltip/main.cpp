#include "vecgui/app.h"

using namespace vecgui;

class TooltipDemoNode : public Node {
public:
    void on_ready() override {
        auto root_vbox = std::make_shared<VBoxContainer>();
        root_vbox->set_position({48.0f, 40.0f});
        root_vbox->set_separation(16);
        add_child(root_vbox);

        auto title = std::make_shared<Label>();
        title->set_text("Tooltip Example (Hover over controls below)");
        root_vbox->add_child(title);

        auto row = std::make_shared<HBoxContainer>();
        row->set_separation(16);
        root_vbox->add_child(row);

        // 1. Standard button tooltip.
        auto save_btn = std::make_shared<Button>();
        save_btn->set_text("Save");
        save_btn->set_tooltip_text("Save the current document (Ctrl+S)");
        row->add_child(save_btn);

        // 2. Disabled button with explanatory tooltip.
        auto disabled_btn = std::make_shared<Button>();
        disabled_btn->set_text("Export");
        disabled_btn->set_disabled(true);
        disabled_btn->set_tooltip_text("Disabled: Open a project before exporting");
        row->add_child(disabled_btn);

        // 3. Long auto-wrapping tooltip.
        auto info_btn = std::make_shared<Button>();
        info_btn->set_text("Long Tooltip");
        info_btn->set_tooltip_text(
            "This is a longer tooltip message that automatically wraps when it exceeds the maximum tooltip width "
            "so desktop UI hints stay compact and readable.");
        row->add_child(info_btn);

        // 4. Toggle tooltip delay.
        auto delay_btn = std::make_shared<Button>();
        delay_btn->set_text("Delay: 0.5s (Click to toggle)");
        delay_btn->set_tooltip_text("Click to switch tooltip delay between 0.5s and 0.1s");
        delay_btn->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
        std::weak_ptr<Button> weak_delay_btn = delay_btn;
        delay_btn->on_triggered.connect([this, weak_delay_btn] {
            auto *tree = get_tree();
            if (!tree) {
                return;
            }
            const bool is_fast = tree->get_tooltip_delay() < 0.2f;
            tree->set_tooltip_delay(is_fast ? 0.5f : 0.1f);
            if (auto btn = weak_delay_btn.lock()) {
                btn->set_text(is_fast ? "Delay: 0.5s (Click to toggle)" : "Delay: 0.1s (Click to toggle)");
            }
        });
        root_vbox->add_child(delay_btn);

        // 5. Slider with tooltip.
        auto slider = std::make_shared<Slider>();
        slider->set_custom_minimum_size({280.0f, 24.0f});
        slider->set_tooltip_text("Drag to adjust value");
        root_vbox->add_child(slider);

        // 6. Panel with tooltip.
        auto panel = std::make_shared<Panel>();
        panel->set_custom_minimum_size({320.0f, 70.0f});
        panel->set_tooltip_text("Panel tooltip");
        auto panel_label = std::make_shared<Label>();
        panel_label->set_text("Hover this panel for tooltip");
        panel_label->set_mouse_filter(MouseFilter::Ignore);
        panel_label->set_anchor_flag(AnchorFlag::Center);
        panel->add_child(panel_label);
        root_vbox->add_child(panel);

        // 7. Bottom-right anchored button to demonstrate viewport clamping.
        auto corner_btn = std::make_shared<Button>();
        corner_btn->set_text("Corner");
        corner_btn->set_anchor_flag(AnchorFlag::BottomRight);
        corner_btn->set_tooltip_text("Tooltip automatically flips/clamps near window edges");
        add_child(corner_btn);
    }
};

int main() {
    App app({720, 480});
    app.set_window_title("vecgui - Tooltip Example");
    app.get_tree_root()->add_child(std::make_shared<TooltipDemoNode>());
    app.main_loop();
    return EXIT_SUCCESS;
}
