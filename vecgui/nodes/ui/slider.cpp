#include "slider.h"

#include <optional>

#include "../../common/context.h"
#include "../../common/geometry.h"
#include "../../resources/default_resource.h"
#include "../../servers/input_server.h"
#include "../../servers/vector_server.h"

namespace vecgui {

Slider::Slider() {
    type = NodeType::Slider;
    focus_mode = FocusMode::All;
}

Slider::~Slider() {
    on_cursor_entered.disconnect(cursor_entered_conn_id_);
    cursor_entered_conn_id_ = 0;
    on_cursor_exited.disconnect(cursor_exited_conn_id_);
    cursor_exited_conn_id_ = 0;
}

void Slider::on_ready() {
    if (auto context = get_context()) {
        auto default_theme = context->default_resource->get_default_theme();
    }
}

void Slider::ready() {
    if (ready_) {
        return;
    }

    ready_ = true;

    on_ready();

    cursor_entered_conn_id_ = on_cursor_entered.connect([this] {
        if (disabled_ || !is_globally_input_enabled()) {
            return;
        }
        hovered = true;
        if (auto context = get_context()) {
            context->input_server->set_cursor(context->render_context, get_window_index(), CursorShape::Hand);
        }

        // if (theme_hovered.has_value()) {
        //     target_style_box = theme_hovered.value();
        // }
    });

    cursor_exited_conn_id_ = on_cursor_exited.connect([this] {
        hovered = false;
        if (auto context = get_context()) {
            context->input_server->set_cursor(context->render_context, get_window_index(), CursorShape::Arrow);
        }

        // if (pressed) {
        //     target_style_box = theme_pressed;
        // } else {
        //     target_style_box = theme_normal;
        // }
    });
}

void Slider::input(InputEvent &event) {
    bool consume_flag = false;

    if (!disabled_) {
        if (event.type == InputEventType::MouseMotion) {
            const auto &args = event.args.mouse_motion;

            if (pressed) {
                Vec2F local_pos;
                if (try_to_local(args.position, local_pos)) {
                    consume_flag = true;
                    const float denom = size.x - grabber_margin_ * 2.0f;
                    if (denom > 0.0f) {
                        const float new_ratio = (local_pos.x - grabber_margin_) / denom;
                        change_ratio(new_ratio);
                    }
                }
            }
        }

        if (event.type == InputEventType::MouseButton) {
            const auto &args = event.args.mouse_button;

            if (!args.pressed) {
                pressed = false;
            }

            if (!event.consumed && has_point(args.position)) {
                if (args.pressed) {
                    pressed_position = args.position;
                    pressed = true;

                    const auto local_pos = to_local(args.position);
                    const float denom = size.x - grabber_margin_ * 2.0f;
                    if (denom > 0.0f) {
                        const float new_ratio = (local_pos.x - grabber_margin_) / denom;
                        change_ratio(new_ratio);
                    }
                }

                consume_flag = true;
            }
        }

        if (event.type == InputEventType::Key && has_focus() && !event.consumed) {
            const auto &key_args = event.args.key;
            if (key_args.pressed || key_args.repeated) {
                const float span = range_end_ - range_start_;
                const float ratio_step = (integer_mode_ && span > 0.0f) ? (1.0f / span) : 0.05f;
                if (key_args.key == KeyCode::Left || key_args.key == KeyCode::Down) {
                    change_ratio(ratio_ - ratio_step);
                    consume_flag = true;
                } else if (key_args.key == KeyCode::Right || key_args.key == KeyCode::Up) {
                    change_ratio(ratio_ + ratio_step);
                    consume_flag = true;
                }
            }
        }
    }

    NodeUi::input(event);

    if (consume_flag) {
        event.consumed = true;
    }
}

void Slider::cancel_input_state() {
    NodeUi::cancel_input_state();
    pressed = false;
    pressed_position.reset();
}

void Slider::update(double dt) {
    NodeUi::update(dt);
}

void Slider::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;

    const auto global_transform = get_global_transform();

    auto default_theme = context->default_resource->get_default_theme();

    const float global_opacity = get_global_opacity();
    const bool effectively_disabled = disabled_ || !is_globally_input_enabled();
    const auto apply_color = [effectively_disabled, global_opacity](ColorU color) {
        float alpha = global_opacity;
        if (effectively_disabled) {
            alpha *= 0.4f;
        }
        return color.apply_alpha(alpha);
    };

    vector_server->draw_line(global_transform,
                             Vec2F(grabber_margin_, size.y * 0.5f),
                             Vec2F(size.x - grabber_margin_, size.y * 0.5f),
                             4,
                             apply_color(default_theme->slider.colors["unfilled"]));

    const float grabber_pos = ratio_ * (size.x - grabber_margin_ * 2) + grabber_margin_;

    vector_server->draw_line(global_transform,
                             Vec2F(grabber_margin_, size.y * 0.5f),
                             Vec2F(grabber_pos, size.y * 0.5f),
                             4,
                             apply_color(default_theme->slider.colors["filled"]));

    const Vec2F grabber_center = Vec2F(grabber_pos, size.y * 0.5f);

    if (!effectively_disabled && pressed) {
        vector_server->draw_circle(
            global_transform,
            grabber_center,
            8,
            0,
            true,
            default_theme->slider.colors["grabber_fill_pressed"].apply_alpha(global_opacity));
    } else if (!effectively_disabled && (hovered || has_focus())) {
        vector_server->draw_circle(
            global_transform,
            grabber_center,
            8,
            0,
            true,
            default_theme->slider.colors["grabber_fill_hovered"].apply_alpha(global_opacity));
    } else {
        vector_server->draw_circle(
            global_transform, grabber_center, 8, 0, true, apply_color(default_theme->slider.colors["grabber_fill"]));
    }

    if (!effectively_disabled && has_focus()) {
        auto theme_focused = StyleBox::simple_outline();
        if (default_theme->slider.styles.contains("focused")) {
            theme_focused = default_theme->slider.styles["focused"];
        }
        vector_server->draw_style_box(theme_focused, global_transform, size, global_opacity);
    }

    vector_server->draw_circle(
        global_transform, grabber_center, 8, 3, false, apply_color(default_theme->slider.colors["grabber_border"]));

    NodeUi::draw();
}

void Slider::set_position(Vec2F new_position) {
    position = new_position;
}

void Slider::notify_value_changed(float new_value) {
    on_value_changed.emit(new_value);
}

void Slider::set_range(float start, float end) {
    if (end <= start) {
        return;
    }

    if (integer_mode_) {
        range_start_ = round(start);
        range_end_ = round(end);
    } else {
        range_start_ = start;
        range_end_ = end;
    }
}

float Slider::get_value() const {
    return range_start_ + (range_end_ - range_start_) * ratio_;
}

void Slider::set_value(float new_value) {
    prev_value_ = new_value;
    new_value = std::clamp(new_value, range_start_, range_end_);
    ratio_ = (new_value - range_start_) / (range_end_ - range_start_);
    notify_value_changed(new_value);
}

void Slider::set_integer_mode(bool enabled) {
    integer_mode_ = enabled;
}

void Slider::set_disabled(bool disabled) {
    if (disabled_ == disabled) {
        return;
    }

    disabled_ = disabled;
    if (disabled_) {
        cancel_input_state();
        release_focus();
    }
}

bool Slider::can_grab_focus() const {
    return !disabled_ && NodeUi::can_grab_focus();
}

void Slider::change_ratio(float new_ratio) {
    new_ratio = std::clamp(new_ratio, 0.0f, 1.0f);
    if (ratio_ == new_ratio) {
        return;
    }

    int new_value;
    if (integer_mode_) {
        new_value = round(range_start_ + (range_end_ - range_start_) * new_ratio);
        ratio_ = (new_value - range_start_) / (range_end_ - range_start_);
    } else {
        ratio_ = new_ratio;
        new_value = get_value();
    }

    if (!integer_mode_ || prev_value_ != new_value) {
        notify_value_changed(get_value());
    }
    prev_value_ = new_value;
}

} // namespace vecgui
