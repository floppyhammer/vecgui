#include "menu_bar.h"

#include <algorithm>

#include "../../common/context.h"
#include "../../resources/default_resource.h"
#include "../../servers/vector_server.h"
#include "button/button.h"
#include "container/box_container.h"
#include "popup_menu.h"

namespace vecgui {

MenuBar::MenuBar() {
    type = NodeType::MenuBar;

    hbox_container_ = std::make_shared<HBoxContainer>();
    hbox_container_->set_separation(2.0f);
    hbox_container_->set_mouse_filter(MouseFilter::Pass);
    add_embedded_child(hbox_container_);
}

MenuBar::~MenuBar() {
    for (auto &entry : entries_) {
        disconnect_entry(entry);
    }
    entries_.clear();
}

void MenuBar::disconnect_entry(MenuEntry &entry) {
    if (entry.button) {
        entry.button->on_pressed.disconnect(entry.pressed_conn_id);
        entry.button->on_triggered.disconnect(entry.triggered_conn_id);
    }
    if (entry.menu) {
        entry.menu->on_popup_hide.disconnect(entry.popup_hide_conn_id);
        entry.menu->on_item_selected.disconnect(entry.item_selected_conn_id);
    }
    entry.pressed_conn_id = 0;
    entry.triggered_conn_id = 0;
    entry.popup_hide_conn_id = 0;
    entry.item_selected_conn_id = 0;
}

std::optional<uint32_t> MenuBar::find_menu_index(const Button *button) const {
    for (uint32_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].button.get() == button) {
            return i;
        }
    }
    return std::nullopt;
}

std::weak_ptr<PopupMenu> MenuBar::add_menu(const std::string &title) {
    auto btn = std::make_shared<Button>();
    btn->set_text(title);
    btn->set_mouse_filter(MouseFilter::Pass);
    hbox_container_->add_child(btn);

    auto menu = std::make_shared<PopupMenu>();
    // Add a Node to disable transform propagation since a PopupMenu always uses global coordinates.
    auto popup_root = std::make_shared<Node>();
    add_embedded_child(popup_root);
    popup_root->add_child(menu);

    MenuEntry entry;
    entry.button = btn;
    entry.popup_root = popup_root;
    entry.menu = menu;

    std::weak_ptr<Button> weak_btn = btn;

    entry.pressed_conn_id = btn->on_pressed.connect([this, weak_btn] {
        auto target_btn = weak_btn.lock();
        if (!target_btn) {
            return;
        }
        if (auto idx = find_menu_index(target_btn.get())) {
            open_menu(*idx);
        }
    });

    entry.triggered_conn_id = btn->on_triggered.connect([this, weak_btn] {
        auto target_btn = weak_btn.lock();
        if (!target_btn) {
            return;
        }
        if (auto idx = find_menu_index(target_btn.get())) {
            if (active_menu_index_ != idx) {
                open_menu(*idx);
            }
        }
    });

    entry.popup_hide_conn_id = menu->on_popup_hide.connect([this, weak_btn] {
        auto target_btn = weak_btn.lock();
        if (!target_btn) {
            return;
        }
        if (auto idx = find_menu_index(target_btn.get())) {
            if (active_menu_index_ == idx) {
                active_menu_index_.reset();
            }
        }
    });

    entry.item_selected_conn_id = menu->on_item_selected.connect([this, weak_btn](uint32_t item_index) {
        auto target_btn = weak_btn.lock();
        if (!target_btn) {
            return;
        }
        if (auto idx = find_menu_index(target_btn.get())) {
            on_item_selected.emit(*idx, item_index);
        }
    });

    entries_.push_back(std::move(entry));
    queue_relayout();
    return menu;
}

void MenuBar::remove_menu(uint32_t index) {
    if (index >= entries_.size()) {
        return;
    }

    if (active_menu_index_.has_value()) {
        if (*active_menu_index_ == index) {
            close_active_menu();
        } else if (*active_menu_index_ > index) {
            active_menu_index_ = *active_menu_index_ - 1;
        }
    }

    auto &entry = entries_[index];
    disconnect_entry(entry);
    if (entry.button) {
        hbox_container_->remove_child(entry.button);
    }
    if (entry.popup_root) {
        remove_embedded_child(entry.popup_root.get());
    }

    entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(index));
    queue_relayout();
}

void MenuBar::clear_menus() {
    close_active_menu();
    for (auto &entry : entries_) {
        disconnect_entry(entry);
        if (entry.popup_root) {
            remove_embedded_child(entry.popup_root.get());
        }
    }
    hbox_container_->remove_all_children();
    entries_.clear();
    queue_relayout();
}

size_t MenuBar::get_menu_count() const {
    return entries_.size();
}

std::weak_ptr<PopupMenu> MenuBar::get_menu(uint32_t index) const {
    if (index >= entries_.size()) {
        return {};
    }
    return entries_[index].menu;
}

void MenuBar::set_menu_title(uint32_t index, const std::string &title) {
    if (index >= entries_.size() || !entries_[index].button) {
        return;
    }
    entries_[index].button->set_text(title);
    queue_relayout();
}

std::string MenuBar::get_menu_title(uint32_t index) const {
    if (index >= entries_.size() || !entries_[index].button) {
        return "";
    }
    return entries_[index].button->get_text();
}

void MenuBar::set_menu_disabled(uint32_t index, bool disabled) {
    if (index >= entries_.size()) {
        return;
    }
    entries_[index].disabled = disabled;
    if (entries_[index].button) {
        entries_[index].button->set_disabled(disabled);
    }
    if (disabled && active_menu_index_ == index) {
        close_active_menu();
    }
}

bool MenuBar::is_menu_disabled(uint32_t index) const {
    if (index >= entries_.size()) {
        return false;
    }
    return entries_[index].disabled;
}

void MenuBar::open_menu(uint32_t index) {
    if (index >= entries_.size()) {
        return;
    }
    const auto &entry = entries_[index];
    if (entry.disabled || !entry.button || !entry.menu) {
        return;
    }
    if (active_menu_index_ == index && entry.menu->get_visibility()) {
        return;
    }

    close_active_menu();

    if (entry.menu->get_item_count() == 0) {
        return;
    }

    active_menu_index_ = index;
    const auto global_pos = entry.button->get_global_transform().get_position();
    entry.menu->set_popup_position(global_pos, entry.button->get_size().y);
    entry.menu->set_custom_minimum_size({std::max(entry.button->get_size().x, min_popup_width_), 0.0f});
    entry.menu->popup();

    on_menu_opened.emit(index);
}

void MenuBar::close_active_menu() {
    if (!active_menu_index_.has_value()) {
        return;
    }
    const uint32_t idx = *active_menu_index_;
    active_menu_index_.reset();
    if (idx < entries_.size() && entries_[idx].menu && entries_[idx].menu->get_visibility()) {
        entries_[idx].menu->set_visibility(false);
    }
}

std::optional<uint32_t> MenuBar::get_active_menu_index() const {
    if (active_menu_index_.has_value() && *active_menu_index_ < entries_.size()) {
        const auto &menu = entries_[*active_menu_index_].menu;
        if (menu && menu->get_visibility()) {
            return active_menu_index_;
        }
    }
    return std::nullopt;
}

void MenuBar::set_separation(float separation) {
    separation_ = separation;
    if (hbox_container_) {
        hbox_container_->set_separation(separation);
        queue_relayout();
    }
}

float MenuBar::get_separation() const {
    return separation_;
}

void MenuBar::set_bar_height(float height) {
    custom_bar_height_ = height;
    queue_relayout();
}

void MenuBar::set_min_popup_width(float width) {
    min_popup_width_ = width;
}

void MenuBar::input(InputEvent &event) {
    // When a menu is already open, hovering over another menu bar item switches directly to it
    // (even though the active PopupMenu overlay consumed MouseMotion).
    if (event.type == InputEventType::MouseMotion && !event.pointer_clipped && active_menu_index_.has_value()) {
        const uint32_t active_idx = *active_menu_index_;
        if (active_idx < entries_.size() && entries_[active_idx].menu &&
            entries_[active_idx].menu->get_visibility()) {
            const Vec2F pos = event.args.mouse_motion.position;
            if (!entries_[active_idx].menu->has_point(pos)) {
                for (uint32_t i = 0; i < entries_.size(); ++i) {
                    const auto &entry = entries_[i];
                    if (!entry.disabled && entry.button && entry.button->has_point(pos)) {
                        if (i != active_idx && entry.menu && entry.menu->get_item_count() > 0) {
                            open_menu(i);
                        }
                        break;
                    }
                }
            }
        }
    }

    // Allow Left/Right arrow keys to switch between adjacent menus while a menu is open.
    if (event.type == InputEventType::Key && !event.consumed && active_menu_index_.has_value()) {
        const auto &key_args = event.args.key;
        if (key_args.pressed && (key_args.key == KeyCode::Left || key_args.key == KeyCode::Right)) {
            const size_t count = entries_.size();
            if (count > 1) {
                const uint32_t start = *active_menu_index_;
                const bool go_right = (key_args.key == KeyCode::Right);
                for (size_t step = 1; step < count; ++step) {
                    const size_t next = go_right ? (start + step) % count : (start + count - step) % count;
                    if (!entries_[next].disabled && entries_[next].menu && entries_[next].menu->get_item_count() > 0) {
                        open_menu(static_cast<uint32_t>(next));
                        event.consumed = true;
                        break;
                    }
                }
            }
        }
    }

    NodeUi::input(event);
}

void MenuBar::calc_minimum_size() {
    Vec2F min_size = hbox_container_ ? hbox_container_->get_effective_minimum_size() : Vec2F{0.0f, 0.0f};
    if (custom_bar_height_.has_value()) {
        min_size.y = std::max(min_size.y, custom_bar_height_.value());
    }
    calculated_minimum_size = min_size;
}

void MenuBar::adjust_layout() {
    size = get_effective_minimum_size().max(size);

    if (hbox_container_) {
        hbox_container_->set_position({0.0f, 0.0f});
        hbox_container_->set_size(size);
    }
}

void MenuBar::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;
    auto default_theme = context->default_resource->get_default_theme();

    auto theme_bg = theme_override_bg.value_or(default_theme->menu_bar.background);
    vector_server->draw_style_box(theme_bg, get_global_transform(), size, get_global_opacity());

    const auto active_idx = get_active_menu_index();
    for (uint32_t i = 0; i < entries_.size(); ++i) {
        const auto &btn = entries_[i].button;
        if (!btn) {
            continue;
        }
        const bool is_active = (active_idx.has_value() && *active_idx == i);
        btn->theme_override_normal =
            is_active ? default_theme->menu_bar.item_pressed : default_theme->menu_bar.item_normal;
        btn->theme_override_hovered =
            is_active ? default_theme->menu_bar.item_pressed : default_theme->menu_bar.item_hovered;
        btn->theme_override_pressed = default_theme->menu_bar.item_pressed;
    }

    NodeUi::draw();
}

void MenuBar::cancel_input_state() {
    NodeUi::cancel_input_state();
    close_active_menu();
}

} // namespace vecgui
