#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "../../common/geometry.h"
#include "../../resources/font.h"
#include "../../resources/style_box.h"
#include "../../resources/vector_image.h"
#include "container/box_container.h"
#include "label.h"
#include "popup.h"
#include "texture_rect.h"

namespace vecgui {

class PopupMenu;

class ScrollContainer;

class Button;

class MarginContainer;

// TODO: we should make it flexible to change a popup menu's parent from a NodeUi to a ProxyWindow,
// so we can have intuitive windowed popup support.
class PopupMenu : public Popup {
public:
    PopupMenu();
    ~PopupMenu() override;

    void draw() override;

    void clear_items();

    void create_item(const std::string &text = "item");

    void set_item_meta(uint32_t item_index, std::string meta);

    void set_item_height(float new_item_height);

    float get_item_height() const;

    int get_item_count() const;

    std::string get_item_text(uint32_t item_index) const;

    std::string get_item_mata(uint32_t item_index) const;

    void calc_minimum_size() override;

    void set_popup_position(Vec2F new_position, float new_button_height);

    void adjust_layout() override;

    std::optional<StyleBox> theme_override_bg;

    /// Signals.
    Signal<uint32_t> on_item_selected;

private:
    void when_item_selected(uint32_t item_index);

    Vec2F popup_position;
    float button_height = 0.0f;

    std::shared_ptr<ScrollContainer> scroll_container_;

    std::shared_ptr<VBoxContainer> vbox_container_;
    std::shared_ptr<MarginContainer> margin_container_;

    std::vector<std::shared_ptr<Button>> items_;
    std::vector<SignalConnectionId> item_conn_ids_;

    std::vector<std::string> meta_;

    float item_height_ = 48;
};

} // namespace vecgui
