#include "scroll_container.h"

#include "../../../scene_tree.h"
#include "../../../servers/render_server.h"

using Pathfinder::clamp;

namespace vecgui {

ScrollContainer::ScrollContainer() {
    type = NodeType::ScrollContainer;

    theme_scroll_bar.bg_color = ColorU(100, 100, 100, 0);
    theme_scroll_bar.corner_radius = 0;

    theme_scroll_grabber.bg_color = ColorU(163, 163, 163, 150);
    theme_scroll_grabber.corner_radius = 8;
}

void ScrollContainer::adjust_layout() {
    if (children.empty()) {
        return;
    }

    Vec2F max_child_min_size = get_max_child_min_size();

    auto min_size = max_child_min_size.max(custom_minimum_size);

    // Adjust own size.

    if (!vscroll_enabled) {
        size.y = size.max(min_size).y;
    }
    if (!hscroll_enabled) {
        size.x = size.max(min_size).x;
    }

    // Adjust child size.
    for (auto &child : children) {
        if (child->is_ui_node()) {
            auto cast_child = dynamic_cast<NodeUi *>(child.get());
            auto child_min_size = cast_child->get_effective_minimum_size();

            float target_w = hscroll_enabled ? std::max(child_min_size.x, size.x) : size.x;
            float target_h = vscroll_enabled ? std::max(child_min_size.y, size.y) : size.y;
            cast_child->set_size({target_w, target_h});
        }
    }
}

void ScrollContainer::calc_minimum_size() {
    // Get the minimum child size.
    Vec2F min_child_size{};
    for (const auto &child : children) {
        if (!child->is_ui_node()) {
            continue;
        }
        auto cast_child = dynamic_cast<NodeUi *>(child.get());
        auto child_min_size = cast_child->get_effective_minimum_size();
        min_child_size = min_child_size.max(child_min_size);
    }

    calculated_minimum_size = {};
    if (!hscroll_enabled) {
        calculated_minimum_size.x = min_child_size.x;
    }
    if (!vscroll_enabled) {
        calculated_minimum_size.y = min_child_size.y;
    }
}

void ScrollContainer::input(InputEvent &event) {
    // Handle mouse input propagation.
    bool consume_flag = false;

    switch (event.type) {
        case InputEventType::MouseScroll: {
            float delta = event.args.mouse_scroll.y_delta;

            auto context = get_context();
            if (context && has_point(context->input_server->cursor_position)) {
                if (!event.consumed) {
                    if (hscroll_enabled && !vscroll_enabled) {
                        hscroll -= delta * scroll_speed;
                    } else {
                        if (context->input_server->is_shift_pressed()) {
                            hscroll -= delta * scroll_speed;
                        } else {
                            vscroll -= delta * scroll_speed;
                        }
                    }
                }

                // Will stop input propagation.
                if (mouse_filter == MouseFilter::Stop) {
                    consume_flag = true;
                }
            }
        } break;
        case InputEventType::MouseButton: {
            if (event.args.mouse_button.button == 0) {
                const auto &args = event.args.mouse_button;
                if (args.pressed) {
                    if (!event.consumed && !event.pointer_clipped && has_point(args.position)) {
                        pressed_mouse_position = to_local(args.position);
                        prev_hscroll = hscroll;
                        prev_vscroll = vscroll;
                        max_movement = {};
                        inertial_speed = {};
                        if (mouse_filter == MouseFilter::Stop) {
                            consume_flag = true;
                        }
                    }
                } else {
                    if (pressed_mouse_position.has_value() && max_movement.length() > 1) {
                        inertial_speed = max_movement * inertia;
                        lerp_elapsed_ = 0;
                    }

                    max_movement = {};
                    pressed_mouse_position.reset();
                    prev_hscroll.reset();
                    prev_vscroll.reset();
                }
            }
        } break;
        case InputEventType::MouseMotion: {
            const auto &args = event.args.mouse_motion;

            if (pressed_mouse_position.has_value()) {
                max_movement = args.relative;

                Vec2F local_pos;
                if (try_to_local(args.position, local_pos)) {
                    hscroll = prev_hscroll.value() - (local_pos.x - pressed_mouse_position.value().x);
                    vscroll = prev_vscroll.value() - (local_pos.y - pressed_mouse_position.value().y);
                }
            }
        } break;
        default:
            break;
    }

    NodeUi::input(event);

    if (consume_flag) {
        event.consumed = true;
    }
}

void ScrollContainer::cancel_input_state() {
    NodeUi::cancel_input_state();
    prev_hscroll.reset();
    prev_vscroll.reset();
    max_movement = {};
    inertial_speed = {};
}

void ScrollContainer::update(double dt) {
    Container::update(dt);

    if (children.empty() || !children.front()->is_ui_node()) {
        return;
    }

    if (inertial_speed.length() > 0) {
        lerp_elapsed_ += dt;
        float t = std::clamp(lerp_elapsed_ / lerp_duration_, 0.0f, 1.0f);
        inertial_speed.x = Pathfinder::lerp(inertial_speed.x, 0, t);
        inertial_speed.y = Pathfinder::lerp(inertial_speed.y, 0, t);

        vscroll -= inertial_speed.y * dt;
        hscroll -= inertial_speed.x * dt;
    }

    vscroll = std::max(0.0f, vscroll);
    hscroll = std::max(0.0f, hscroll);

    Vec2F max_child_min_size = get_max_child_min_size();

    if (max_child_min_size.x > size.x) {
        hscroll = std::min(hscroll, max_child_min_size.x - size.x);
    } else {
        hscroll = 0;
    }

    if (max_child_min_size.y > size.y) {
        vscroll = std::min(vscroll, max_child_min_size.y - size.y);
    } else {
        vscroll = 0;
    }

    // Scroll container can only have one effective control child.
    auto content = (NodeUi *)children.front().get();

    content->set_position({-hscroll, -vscroll});
}

void ScrollContainer::draw_scroll_bar() {
    if (children.empty() || !children.front()->is_ui_node()) {
        return;
    }

    if (!visible_) {
        return;
    }

    // Scroll container can only have one effective control child.
    auto content = (NodeUi *)children.front().get();
    auto content_size = content->get_size();

    auto context = get_context();
    if (!context) {
        return;
    }
    auto vector_server = context->vector_server;

    const auto global_transform = get_global_transform();
    auto size = get_size();

    const float global_opacity = get_global_opacity();
    float bar_width = 4.0;

    // Vertical.
    if (content_size.y > size.y) {
        auto scroll_bar_pos = Vec2F(size.x - bar_width, 0);
        auto scroll_bar_size = Vec2F(bar_width, size.y);

        vector_server->draw_style_box(theme_scroll_bar,
                                      global_transform * Transform2::from_translation(scroll_bar_pos),
                                      scroll_bar_size,
                                      global_opacity);

        auto grabber_length = size.y / content_size.y * size.y;

        auto grabber_pos = Vec2F(size.x - bar_width, size.y / content_size.y * vscroll);
        auto grabber_size = Vec2F(bar_width, grabber_length);

        vector_server->draw_style_box(theme_scroll_grabber,
                                      global_transform * Transform2::from_translation(grabber_pos),
                                      grabber_size,
                                      global_opacity);
    }

    // Horizontal.
    if (content_size.x > size.x) {
        auto scroll_bar_pos = Vec2F(0, size.y - bar_width);
        auto scroll_bar_size = Vec2F(size.x, bar_width);

        vector_server->draw_style_box(theme_scroll_bar,
                                      global_transform * Transform2::from_translation(scroll_bar_pos),
                                      scroll_bar_size,
                                      global_opacity);

        auto grabber_length = size.x / content_size.x * size.x;

        auto grabber_pos = Vec2F(size.x / content_size.x * hscroll, size.y - bar_width);
        auto grabber_size = Vec2F(grabber_length, bar_width);

        vector_server->draw_style_box(theme_scroll_grabber,
                                      global_transform * Transform2::from_translation(grabber_pos),
                                      grabber_size,
                                      global_opacity);
    }
}

void ScrollContainer::set_hscroll(int32_t value) {
    if (children.empty()) {
        return;
    }

    hscroll = value;
}

int32_t ScrollContainer::get_hscroll() const {
    return hscroll;
}

void ScrollContainer::set_vscroll(int32_t value) {
    if (children.empty()) {
        return;
    }

    vscroll = value;
}

int32_t ScrollContainer::get_vscroll() const {
    return vscroll;
}

void ScrollContainer::enable_hscroll(bool enabled) {
    if (hscroll_enabled == enabled) {
        return;
    }
    hscroll_enabled = enabled;
    queue_relayout();
}

void ScrollContainer::enable_vscroll(bool enabled) {
    if (vscroll_enabled == enabled) {
        return;
    }
    vscroll_enabled = enabled;
    queue_relayout();
}

void ScrollContainer::pre_draw_children() {
    temp_draw_data.pushed = false;

    if (!visible_) {
        return;
    }

    if (size.x <= 0.0f || size.y <= 0.0f) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    const auto global_transform = get_global_transform();
    const float det =
        global_transform.m11() * global_transform.m22() - global_transform.m21() * global_transform.m12();
    if (std::abs(det) <= 1e-6f) {
        return;
    }

    float dpi_scale = tree_ ? tree_->get_dpi_scale() : 1.0f;

#ifdef VECGUI_USE_WINDOW
    auto window_builder = context->render_context->get_window_builder();
    if (window_builder) {
        dpi_scale = window_builder->get_dpi_scaling_factor(get_window_index());
    }
#endif

    const Vec2F physical_size = size * dpi_scale;
    const Vec2I rt_size = physical_size.ceil();
    if (rt_size.x <= 0 || rt_size.y <= 0) {
        return;
    }

    auto vector_server = context->vector_server;
    auto canvas = vector_server->get_canvas();
    if (!canvas) {
        return;
    }

    // Use a RenderTarget to achieve content clip, instead of using a clip path.
    Pathfinder::RenderTargetDesc render_target_desc = {rt_size, "ScrollContainer render target"};

    // Draw all children onto the temporary render target.
    temp_draw_data.render_target_id = canvas->get_scene()->push_render_target(render_target_desc);
    temp_draw_data.draw_size = rt_size.to_f32() / dpi_scale;
    temp_draw_data.pushed = true;

    // For the temporary render target, offset window-global child transforms back to this container's local origin.
    vector_server->push_transform_offset(global_transform.inverse());
}

void ScrollContainer::post_draw_children() {
    if (!temp_draw_data.pushed) {
        return;
    }
    temp_draw_data.pushed = false;

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;
    auto canvas = vector_server->get_canvas();
    if (!canvas) {
        return;
    }

    // Don't draw on the temporary render target anymore.
    canvas->get_scene()->pop_render_target();
    vector_server->pop_transform_offset();

    // Sample the full rounded-up RenderTarget 1:1 so fractional right/bottom edges are not double-clipped.
    vector_server->draw_render_target(temp_draw_data.render_target_id, get_global_transform(), temp_draw_data.draw_size);

    draw_scroll_bar();
}

} // namespace vecgui
