#pragma once

#include <optional>
#include "button.h"

namespace vecgui {

class PopupMenu;
class ScrollContainer;

class MenuButton : public Button {
public:
    MenuButton();
    ~MenuButton() override;

    std::weak_ptr<PopupMenu> get_popup_menu() const;

    /// Manually select an item.
    void select_item(uint32_t item_index);

    std::optional<uint32_t> get_selected_item_index() const;

    std::string get_selected_item_text() const;

    std::string get_selected_item_meta() const;

    void calc_minimum_size() override;

    void cancel_input_state() override;

    /// Signals.
    Signal<uint32_t> on_item_selected;

protected:
    std::optional<uint32_t> selected_item_index;

    std::shared_ptr<PopupMenu> menu;

    SignalConnectionId triggered_conn_id_ = 0;
    SignalConnectionId menu_item_selected_conn_id_ = 0;

    void when_item_selected(uint32_t item_index);
};

} // namespace vecgui
