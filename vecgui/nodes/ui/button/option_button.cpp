#include "option_button.h"

#include "../../../resources/default_resource.h"
#include "../../../resources/resource.h"
#include "../../../resources/vector_image.h"
#include "../popup_menu.h"

namespace vecgui {

OptionButton::OptionButton() {
    type = NodeType::OptionButton;

    label->set_text("Option Button");
    label->set_horizontal_alignment(Alignment::Begin);

    arrow_icon_ = std::make_shared<TextureRect>();
    arrow_icon_->set_stretch_mode(TextureRect::StretchMode::KeepCentered);
    arrow_icon_->set_mouse_filter(MouseFilter::Ignore);
    hbox_container->add_child(arrow_icon_);

    menu = std::make_shared<PopupMenu>();
    // Add a Node to disable transform propagation since a PopupMenu will always be in the global coordinates.
    auto node = std::make_shared<Node>();
    add_embedded_child(node);
    node->add_child(menu);

    triggered_conn_id_ = on_triggered.connect([this] {
        if (menu->get_item_count() == 0) {
            return;
        }
        auto global_pos = get_global_transform().get_position();
        menu->set_popup_position(global_pos, size.y);
        menu->set_custom_minimum_size({size.x, 0});
        menu->popup();
    });

    menu_item_selected_conn_id_ = menu->on_item_selected.connect(
        [this](uint32_t item_index) { apply_selected_item(item_index, true); });
}

OptionButton::~OptionButton() {
    on_triggered.disconnect(triggered_conn_id_);
    triggered_conn_id_ = 0;
    if (menu) {
        menu->on_item_selected.disconnect(menu_item_selected_conn_id_);
    }
    menu_item_selected_conn_id_ = 0;
}

void OptionButton::on_ready() {
    Button::on_ready();

    auto context = get_context();
    if (!context) {
        return;
    }

    if (arrow_icon_ && !arrow_icon_->get_texture()) {
        arrow_icon_->set_texture(std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowDown.svg")));
    }
}

void OptionButton::draw() {
    if (arrow_icon_) {
        if (auto context = get_context()) {
            const auto default_theme = context->default_resource->get_default_theme();
            const bool effectively_disabled = disabled_ || !is_globally_input_enabled();
            arrow_icon_->set_tint(effectively_disabled ? default_theme->button.text_disabled
                                                       : default_theme->accent_color);
        }
    }
    Button::draw();
}

std::weak_ptr<PopupMenu> OptionButton::get_popup_menu() const {
    return menu;
}

void OptionButton::add_item(const std::string &text, const std::string &meta) {
    const uint32_t item_index = static_cast<uint32_t>(menu->get_item_count());
    menu->create_item(text);
    if (!meta.empty()) {
        menu->set_item_meta(item_index, meta);
    }

    if (!selected_item_index.has_value()) {
        apply_selected_item(item_index, false);
    }
}

void OptionButton::clear_items() {
    menu->clear_items();
    selected_item_index.reset();
    set_text("");
}

int OptionButton::get_item_count() const {
    return menu->get_item_count();
}

void OptionButton::select_item(uint32_t item_index) {
    apply_selected_item(item_index, true);
}

std::optional<uint32_t> OptionButton::get_selected_item_index() const {
    return selected_item_index;
}

std::string OptionButton::get_selected_item_text() const {
    if (selected_item_index.has_value()) {
        return menu->get_item_text(selected_item_index.value());
    }
    return "";
}

std::string OptionButton::get_selected_item_meta() const {
    if (selected_item_index.has_value()) {
        return menu->get_item_mata(selected_item_index.value());
    }
    return "";
}

void OptionButton::calc_minimum_size() {
    Button::calc_minimum_size();

    calculated_minimum_size.x = std::max(menu->get_effective_minimum_size().x, calculated_minimum_size.x);
}

void OptionButton::cancel_input_state() {
    Button::cancel_input_state();
    if (menu && menu->get_visibility()) {
        menu->set_visibility(false);
    }
}

void OptionButton::apply_selected_item(uint32_t item_index, bool emit_signal) {
    if (item_index >= static_cast<uint32_t>(menu->get_item_count())) {
        return;
    }

    set_text(menu->get_item_text(item_index));
    selected_item_index = item_index;
    if (emit_signal) {
        on_item_selected.emit(item_index);
    }
}

} // namespace vecgui
