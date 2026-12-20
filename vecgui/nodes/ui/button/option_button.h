#pragma once

#include <optional>
#include <string>

#include "button.h"

namespace vecgui {

class PopupMenu;

class OptionButton : public Button {
public:
    OptionButton();
    ~OptionButton() override;

    std::weak_ptr<PopupMenu> get_popup_menu() const;

    void add_item(const std::string &text, const std::string &meta = "");

    void clear_items();

    int get_item_count() const;

    /// Manually select an item.
    void select_item(uint32_t item_index);

    std::optional<uint32_t> get_selected_item_index() const;

    std::string get_selected_item_text() const;

    std::string get_selected_item_meta() const;

    void calc_minimum_size() override;

    void cancel_input_state() override;

    void draw() override;

    /// Signals.
    Signal<uint32_t> on_item_selected;

protected:
    void on_ready() override;

    void apply_selected_item(uint32_t item_index, bool emit_signal);

    std::optional<uint32_t> selected_item_index;

    std::shared_ptr<PopupMenu> menu;
    std::shared_ptr<TextureRect> arrow_icon_;

    SignalConnectionId triggered_conn_id_ = 0;
    SignalConnectionId menu_item_selected_conn_id_ = 0;
};

} // namespace vecgui
