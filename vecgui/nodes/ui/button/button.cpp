#include "button.h"

#include <optional>

#include "../../../common/geometry.h"
#include "../../../resources/default_resource.h"
#include "../../../resources/vector_image.h"

namespace vecgui {

Button::Button() {
    type = NodeType::Button;
    focus_mode = FocusMode::All;

    // Don't add the label as a child since it's not a normal node but part of the button.
    label = std::make_shared<Label>();
    label->set_text("Button");
    label->set_horizontal_alignment(Alignment::Center);
    label->set_vertical_alignment(Alignment::Center);
    label->set_container_sizing_h(ContainerSizingFlag::Fill);
    label->set_mouse_filter(MouseFilter::Ignore);

    icon_rect = std::make_shared<TextureRect>();
    icon_rect->set_stretch_mode(TextureRect::StretchMode::KeepCentered);
    icon_rect->set_mouse_filter(MouseFilter::Ignore);

    hbox_container = std::make_shared<HBoxContainer>();
    hbox_container->add_child(icon_rect);
    hbox_container->add_child(label);
    hbox_container->set_separation(2);
    hbox_container->set_alignment(BoxContainerAlignment::Center);
    hbox_container->set_mouse_filter(MouseFilter::Ignore);

    margin_container = std::make_shared<MarginContainer>();
    margin_container->set_margin_all(4);
    margin_container->add_child(hbox_container);
    margin_container->set_anchor_flag(AnchorFlag::FullRect);
    margin_container->set_mouse_filter(MouseFilter::Ignore);

    add_embedded_child(margin_container);

    cursor_entered_conn_id_ = on_cursor_entered.connect([this] {
        if (disabled_ || !is_globally_input_enabled()) {
            return;
        }
        hovered = true;
        on_hovered.emit();
        if (auto context = get_context()) {
            // context->input_server->set_cursor(get_window_index(), CursorShape::Hand);
        }
    });

    cursor_exited_conn_id_ = on_cursor_exited.connect([this] {
        hovered = false;
        if (auto context = get_context()) {
            // context->input_server->set_cursor(get_window_index(), CursorShape::Arrow);
        }
    });
}

Button::~Button() {
    on_cursor_entered.disconnect(cursor_entered_conn_id_);
    cursor_entered_conn_id_ = 0;
    on_cursor_exited.disconnect(cursor_exited_conn_id_);
    cursor_exited_conn_id_ = 0;
}

void Button::calc_minimum_size() {
    auto container_size = margin_container->get_effective_minimum_size();

    calculated_minimum_size = container_size;
}

void Button::input(InputEvent &event) {
    constexpr float kDragCancelSlop = 5.0f;
    bool key_consumed = false;

    const auto is_drag_canceled = [this, kDragCancelSlop](Vec2F current_pos) {
        if (!pressed_position.has_value()) {
            return true;
        }
        if (!has_point(pressed_position.value())) {
            return true;
        }
        const float button_drift = ((get_global_transform() * pressed_local_position_) - pressed_position.value()).length();
        if (button_drift > kDragCancelSlop) {
            return true;
        }
        if (mouse_filter == MouseFilter::Pass && (current_pos - pressed_position.value()).length() > kDragCancelSlop) {
            return true;
        }
        return false;
    };

    if (!disabled_) {
        if (event.type == InputEventType::MouseMotion) {
            const auto &args = event.args.mouse_motion;

            if (event.consumed || event.pointer_clipped || !has_point(args.position) ||
                (pressed_by_mouse_ && is_drag_canceled(args.position))) {
                pressed_by_mouse_ = false;
                pressed_position.reset();
                if (!pressed_by_key_ && !toggle_mode) {
                    pressed = false;
                }
            }
        }

        if (event.type == InputEventType::MouseButton && event.args.mouse_button.button == 0) {
            const auto &args = event.args.mouse_button;
            const bool inside = !event.pointer_clipped && has_point(args.position);

            if (!event.consumed && inside) {
                if (args.pressed) {
                    pressed_position = args.position;
                    pressed_local_position_ = to_local(args.position);
                    pressed_by_mouse_ = true;
                    pressed = true;
                    notify_pressed();
                } else {
                    if (pressed_by_mouse_ && !is_drag_canceled(args.position)) {
                        if (toggle_mode) {
                            if (group) {
                                group->notify_toggled(this);
                            } else {
                                toggled = !toggled;
                                notify_toggled(toggled);
                            }
                        } else {
                            notify_triggered();
                        }
                    }

                    pressed_by_mouse_ = false;
                    pressed_position.reset();
                    if (!pressed_by_key_ && !toggle_mode) {
                        pressed = false;
                    }
                    notify_released();
                }
            } else if (args.pressed) {
                pressed_by_mouse_ = false;
                pressed_position.reset();
            }

            if (!args.pressed) {
                pressed_by_mouse_ = false;
                pressed_position.reset();
                if (!pressed_by_key_) {
                    pressed = false;
                }
            }
        }

        if (event.type == InputEventType::Key && has_focus() && !event.consumed) {
            const auto &key_args = event.args.key;
            if (key_args.key == KeyCode::Enter || key_args.key == KeyCode::Space) {
                if (key_args.pressed && !key_args.repeated) {
                    pressed_by_key_ = true;
                    pressed = true;
                    notify_pressed();
                    key_consumed = true;
                } else if (!key_args.pressed && !key_args.repeated) {
                    if (pressed_by_key_) {
                        pressed_by_key_ = false;
                        if (toggle_mode) {
                            if (group) {
                                group->notify_toggled(this);
                            } else {
                                toggled = !toggled;
                                notify_toggled(toggled);
                            }
                        } else {
                            notify_triggered();
                        }
                        if (!pressed_by_mouse_ && !toggle_mode) {
                            pressed = false;
                        }
                        notify_released();
                    }
                    key_consumed = true;
                } else if (key_args.repeated) {
                    key_consumed = true;
                }
            }
        }
    }

    NodeUi::input(event);

    if (key_consumed) {
        event.consumed = true;
    }
}

void Button::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto default_theme = context->default_resource->get_default_theme();
    auto theme_normal = theme_override_normal.value_or(default_theme->button.normal);
    auto theme_hovered = theme_override_hovered.value_or(default_theme->button.hovered);
    auto theme_pressed = theme_override_pressed.value_or(default_theme->button.pressed);
    auto theme_focused = theme_override_focused.value_or(default_theme->button.focused);
    auto theme_disabled = theme_override_disabled.value_or(default_theme->button.disabled);

    auto vector_server = context->vector_server;

    const bool show_pressed_icon = icon_pressed_ && (toggle_mode ? toggled : pressed);
    icon_rect->set_texture(show_pressed_icon ? icon_pressed_ : icon_normal_);

    const bool effectively_disabled = disabled_ || !is_globally_input_enabled();

    const ColorU target_text_color =
        effectively_disabled ? default_theme->button.text_disabled : default_theme->button.text;

    ColorU target_icon_tint = ColorU::white();
    switch (icon_tint_mode_) {
        case IconTintMode::FollowText:
            target_icon_tint = target_text_color;
            break;
        case IconTintMode::FollowAccent:
            target_icon_tint =
                effectively_disabled ? default_theme->button.text_disabled : default_theme->accent_color;
            break;
        case IconTintMode::Custom:
            target_icon_tint = icon_tint_.value_or(ColorU::white());
            break;
        case IconTintMode::None:
        default:
            target_icon_tint = ColorU::white();
            break;
    }
    icon_rect->set_tint(target_icon_tint);
    auto text_style = label->get_text_style();
    if (!std::holds_alternative<ColorU>(text_style.fill) || std::get<ColorU>(text_style.fill) != target_text_color) {
        text_style.set_fill_color(target_text_color);
        label->set_text_style(text_style);
    }

    const float global_opacity = get_global_opacity();

    // Draw style box.
    if (!flat_) {
        StyleBox active_style_box = theme_normal;

        if (hovered) {
            active_style_box = theme_hovered;
        }
        if (pressed || (use_pressed_style_box_for_toggled && toggled)) {
            active_style_box = theme_pressed;
        }
        if (effectively_disabled) {
            active_style_box = theme_disabled;
        }

        vector_server->draw_style_box(active_style_box, get_global_transform(), size, global_opacity);
    }

    // Draw the focus box on top.
    if (has_focus()) {
        vector_server->draw_style_box(theme_focused, get_global_transform(), size, global_opacity);
    }

    NodeUi::draw();
}

void Button::notify_pressed() {
    on_pressed.emit();
}

void Button::notify_released() {
    on_released.emit();
}

void Button::notify_triggered() {
    on_triggered.emit();
}

void Button::notify_toggled(bool toggled) {
    if (!toggle_mode) {
        return;
    }

    on_toggled.emit(toggled);
}

void Button::set_text(const std::string &text) {
    if (text.empty()) {
        label->set_text("");
        label->set_visibility(false);
        icon_rect->set_container_sizing_h(ContainerSizingFlag::Fill);
        queue_relayout();
        return;
    }

    label->set_text(text);
    label->set_visibility(true);
    icon_rect->set_container_sizing_h(icon_expand_ ? ContainerSizingFlag::Fill : ContainerSizingFlag::NoExpand);
    queue_relayout();
}

std::string Button::get_text() const {
    return label->get_text();
}

void Button::set_horizontal_alignment(Alignment alignment) {
    label->set_horizontal_alignment(alignment);
    if (alignment == Alignment::Center) {
        hbox_container->set_alignment(BoxContainerAlignment::Center);
    } else if (alignment == Alignment::End) {
        hbox_container->set_alignment(BoxContainerAlignment::End);
    } else {
        hbox_container->set_alignment(BoxContainerAlignment::Begin);
    }
    queue_relayout();
}

void Button::set_icon_normal(const std::shared_ptr<Image> &icon) {
    icon_normal_ = icon;
    if (!pressed && !toggled) {
        icon_rect->set_texture(icon_normal_);
    } else if (!icon_pressed_) {
        icon_rect->set_texture(icon_normal_);
    }
    queue_relayout();
}

void Button::set_icon_pressed(const std::shared_ptr<Image> &icon) {
    icon_pressed_ = icon;
    if (pressed || (toggle_mode && toggled)) {
        icon_rect->set_texture(icon_pressed_);
    }
    queue_relayout();
}

void Button::set_icon_expand(bool enable) {
    icon_expand_ = enable;
    if (label->get_text().empty()) {
        icon_rect->set_container_sizing_h(ContainerSizingFlag::Fill);
    } else {
        if (enable) {
            icon_rect->set_container_sizing_h(ContainerSizingFlag::Fill);
        } else {
            icon_rect->set_container_sizing_h(ContainerSizingFlag::NoExpand);
        }
    }
    queue_relayout();
}

void Button::set_toggle_mode(bool enable) {
    toggle_mode = enable;
}

void Button::set_toggled(bool p_toggled) {
    if (disabled_ || !toggle_mode) {
        return;
    }

    if (toggled == p_toggled) {
        return;
    }

    notify_toggled(p_toggled);
    toggled = p_toggled;
}

void Button::set_disabled(bool disabled) {
    if (disabled_ == disabled) {
        return;
    }

    disabled_ = disabled;
    if (disabled_) {
        cancel_input_state();
        release_focus();
    }
}

bool Button::can_grab_focus() const {
    return !disabled_ && NodeUi::can_grab_focus();
}

void Button::cancel_input_state() {
    NodeUi::cancel_input_state();
    pressed_by_mouse_ = false;
    pressed_by_key_ = false;
    pressed_position.reset();
    if (!toggle_mode) {
        pressed = false;
    }
}

void Button::on_focus_lost() {
    pressed_by_key_ = false;
    if (!pressed_by_mouse_ && !toggle_mode) {
        pressed = false;
    }
}

void Button::trigger() {
    if (disabled_ || !is_globally_input_enabled()) {
        return;
    }
    if (toggle_mode) {
        if (group) {
            group->notify_toggled(this);
        } else {
            toggled = !toggled;
            notify_toggled(toggled);
        }
    } else {
        notify_triggered();
    }
}

void Button::on_ready() {
    NodeUi::on_ready();
}

void ToggleButtonGroup::notify_toggled(const Button *toggled_button) {
    // Un-toggle other buttons.
    for (auto &w : buttons) {
        if (auto b = w.lock()) {
            b->set_toggled(b.get() == toggled_button);
        }
    }
}

void ToggleButtonGroup::add_button(const std::weak_ptr<Button> &new_button) {
    if (auto b = new_button.lock()) {
        b->group = this;
        buttons.push_back(new_button);
    }
}

void ToggleButtonGroup::remove_button(const Button *button) {
    std::erase_if(buttons, [button](const std::weak_ptr<Button> &w) {
        auto b = w.lock();
        if (!b) {
            return true;
        }
        if (b.get() == button) {
            b->group = nullptr;
            return true;
        }
        return false;
    });
}

void ToggleButtonGroup::clear_buttons() {
    for (auto &w : buttons) {
        if (auto b = w.lock()) {
            b->group = nullptr;
        }
    }
    buttons.clear();
}

} // namespace vecgui
