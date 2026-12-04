#include <optional>
#include "menu_button.h"

#include "../container/scroll_container.h"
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

    menu->set_visibility(false);

    triggered_conn_id_ = on_triggered.connect([this] {
        if (menu->get_item_count() == 0) {
            return;
        }
        auto global_pos = get_global_transform().get_position();
        menu->set_popup_position(global_pos, size.y);
        menu->set_custom_minimum_size({size.x, 0});
        menu->set_visibility(true);
    });

    menu_item_selected_conn_id_ =
        menu->on_item_selected.connect([this](uint32_t item_index) { when_item_selected(item_index); });
}

MenuButton::~MenuButton() {
    on_triggered.disconnect(triggered_conn_id_);
    triggered_conn_id_ = 0;
    if (menu) {
        menu->on_item_selected.disconnect(menu_item_selected_conn_id_);
    }
    menu_item_selected_conn_id_ = 0;
}

std::weak_ptr<PopupMenu> MenuButton::get_popup_menu() const {
    return menu;
}

void MenuButton::calc_minimum_size() {
    Button::calc_minimum_size();

    calculated_minimum_size.x = std::max(menu->get_effective_minimum_size().x, calculated_minimum_size.x);
}

void MenuButton::cancel_input_state() {
    Button::cancel_input_state();
    if (menu && menu->get_visibility()) {
        menu->set_visibility(false);
    }
}

void MenuButton::select_item(uint32_t item_index) {
    when_item_selected(item_index);
}

std::string MenuButton::get_selected_item_text() const {
    if (selected_item_index.has_value()) {
        return menu->get_item_text(selected_item_index.value());
    }
    return "";
}

std::string MenuButton::get_selected_item_meta() const {
    if (selected_item_index.has_value()) {
        return menu->get_item_mata(selected_item_index.value());
    }
    return "";
}

std::optional<uint32_t> MenuButton::get_selected_item_index() const {
    return selected_item_index;
}

void MenuButton::when_item_selected(uint32_t item_index) {
    set_text(menu->get_item_text(item_index));
    selected_item_index = item_index;
    on_item_selected.emit(item_index);
}

} // namespace vecgui
