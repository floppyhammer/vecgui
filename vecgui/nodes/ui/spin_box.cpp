#include "spin_box.h"

#include <iomanip>
#include <iostream>

#include "../../common/context.h"
#include "../../common/geometry.h"
#include "../../resources/default_resource.h"
#include "../../resources/vector_image.h"
#include "../../servers/vector_server.h"

namespace vecgui {

SpinBox::SpinBox() {
    type = NodeType::SpinBox;
    focus_mode = FocusMode::All;

    theme_normal = std::optional(StyleBox());
    theme_normal->bg_color = ColorU(10, 10, 10);

    theme_focused = std::optional(theme_normal.value());
    theme_focused->border_color = ColorU(200, 200, 200);
    theme_focused->border_width = 2;

    // Don't add the label as a child since it's not a normal node but part of the SpinBox.
    label = std::make_shared<Label>();
    label->set_mouse_filter(MouseFilter::Ignore);
    label->set_horizontal_alignment(Alignment::Center);
    label->set_vertical_alignment(Alignment::Center);
    set_value(0);

    container_v = std::make_shared<VBoxContainer>();

    container_h = std::make_shared<HBoxContainer>();
    container_h->add_child(label);
    container_h->add_child(container_v);
    container_h->set_separation(0);
    container_h->set_size(size);

    add_embedded_child(container_h);
}

void SpinBox::calc_minimum_size() {
    calculated_minimum_size = container_h->get_effective_minimum_size();
}

void SpinBox::input(InputEvent &event) {
    bool consume_flag = false;

    if (event.type == InputEventType::MouseMotion) {
        const auto &args = event.args.mouse_motion;

        if (pressed_inside) {
            Vec2F local_pos;
            if (try_to_local(args.position, local_pos)) {
                if (drag_to_adjust_value) {
                    set_value(value + (local_pos.x - last_drag_local_x_) * step);
                }
                last_drag_local_x_ = local_pos.x;
                drag_to_adjust_value = true;
            }
        }

        if (has_point(args.position)) {
            consume_flag = true;
        }
    }

    if (event.type == InputEventType::MouseButton) {
        const auto &args = event.args.mouse_button;

        if (!args.pressed) {
            pressed_inside = false;
            drag_to_adjust_value = false;
        }

        if (event.consumed) {
            pressed_inside = false;
        } else if (has_point(args.position)) {
            if (args.pressed) {
                pressed_inside = true;
                last_drag_local_x_ = to_local(args.position).x;
            }

            consume_flag = true;
        }
    }

    if (event.type == InputEventType::Key && has_focus() && !event.consumed) {
        const auto &key_args = event.args.key;
        if (key_args.pressed || key_args.repeated) {
            if (key_args.key == KeyCode::Left || key_args.key == KeyCode::Down) {
                set_value(value - step);
                consume_flag = true;
            } else if (key_args.key == KeyCode::Right || key_args.key == KeyCode::Up) {
                set_value(value + step);
                consume_flag = true;
            }
        }
    }

    NodeUi::input(event);

    if (consume_flag) {
        event.consumed = true;
    }
}

void SpinBox::cancel_input_state() {
    NodeUi::cancel_input_state();
    pressed = false;
    pressed_inside = false;
    drag_to_adjust_value = false;
}

void SpinBox::update(double dt) {
    NodeUi::update(dt);
}

void SpinBox::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;

    if (context->default_resource) {
        auto default_theme = context->default_resource->get_default_theme();
        const ColorU target_text_color = !is_globally_input_enabled()
                                             ? default_theme->button.colors["text_disabled"]
                                             : default_theme->label.colors["text"];
        auto text_style = label->get_text_style();
        if (!std::holds_alternative<ColorU>(text_style.fill) || std::get<ColorU>(text_style.fill) != target_text_color) {
            text_style.set_fill_color(target_text_color);
            label->set_text_style(text_style);
        }
    }

    // Draw bg.
    std::optional<StyleBox> active_style_box;
    active_style_box = has_focus() ? theme_focused : theme_normal;

    if (active_style_box.has_value()) {
        vector_server->draw_style_box(active_style_box.value(), get_global_transform(), size, get_global_opacity());
    }

    NodeUi::draw();
}

void SpinBox::set_position(Vec2F p_position) {
    position = p_position;
}

void SpinBox::set_size(Vec2F p_size) {
    if (size == p_size) {
        return;
    }

    auto final_size = p_size.max(container_h->get_effective_minimum_size());
    final_size = final_size.max(custom_minimum_size);

    container_h->set_size(final_size);
    size = final_size;
}

void SpinBox::on_focus_gained() {
    when_focused();
}

void SpinBox::when_focused() {
    on_focused.emit();
}

void SpinBox::when_value_changed() {
    on_value_changed.emit(value);
}

void SpinBox::set_value(float new_value) {
    if (clamped) {
        value = std::clamp(new_value, min_value, max_value);
    } else {
        value = new_value;
    }

    if (is_integer) {
        int32_t value_int = std::round(value);
        label->set_text(std::to_string(abs(value_int)));
    } else {
        std::ostringstream string_stream;
        string_stream << std::setprecision(rounding_digits) << value;
        label->set_text(string_stream.str());
    }

    when_value_changed();
}

float SpinBox::get_value() const {
    return value;
}

} // namespace vecgui
