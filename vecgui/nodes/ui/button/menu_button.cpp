#include "menu_button.h"

#include "../popup_menu.h"

namespace vecgui {

MenuButton::MenuButton() {
    type = NodeType::MenuButton;

    label->set_text("Menu Button");

    menu = std::make_shared<PopupMenu>();
    // Add a Node to disable transform propagation since a PopupMenu will always be in the global coordinates.
    auto node = std::make_shared<Node>();
    add_embedded_child(node);
    node->add_child(menu);

    triggered_conn_id_ = on_triggered.connect([this] {
        on_about_to_popup.emit();
        if (menu->get_item_count() == 0) {
            return;
        }
        auto global_pos = get_global_transform().get_position();
        menu->set_popup_position(global_pos, size.y);
        menu->set_custom_minimum_size({size.x, 0});
        menu->popup();
    });
}

MenuButton::~MenuButton() {
    on_triggered.disconnect(triggered_conn_id_);
    triggered_conn_id_ = 0;
}

std::weak_ptr<PopupMenu> MenuButton::get_popup_menu() const {
    return menu;
}

void MenuButton::cancel_input_state() {
    Button::cancel_input_state();
    if (menu && menu->get_visibility()) {
        menu->set_visibility(false);
    }
}

} // namespace vecgui
