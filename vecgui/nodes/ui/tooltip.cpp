#include "tooltip.h"

#include <algorithm>

#include "../../common/context.h"
#include "../../resources/default_resource.h"
#include "../../scene_tree.h"
#include "../../servers/vector_server.h"
#include "../render_target.h"

namespace vecgui {

Tooltip::Tooltip() {
    type = NodeType::Tooltip;
    visible_ = false;
    mouse_filter = MouseFilter::Ignore;
    focus_mode = FocusMode::None;

    margin_container_ = std::make_shared<MarginContainer>();
    margin_container_->name = "Tooltip margin container";
    margin_container_->set_mouse_filter(MouseFilter::Ignore);
    margin_container_->set_margin({10.0f, 6.0f, 10.0f, 6.0f});
    add_embedded_child(margin_container_);

    label_ = std::make_shared<Label>();
    label_->name = "Tooltip label";
    label_->set_mouse_filter(MouseFilter::Ignore);
    label_->set_font_size(18);
    margin_container_->add_child(label_);

    delay_timer_ = std::make_shared<Timer>();
    delay_timer_->name = "Tooltip timer";
    add_embedded_child(delay_timer_);

    timer_conn_id_ = delay_timer_->on_timeout.connect([this] {
        if (!is_target_valid() || pending_text_.empty()) {
            hide_tooltip();
            return;
        }
        show_tooltip(pending_text_, anchor_cursor_pos_);
    });
}

Tooltip::~Tooltip() {
    if (delay_timer_ && timer_conn_id_ != 0) {
        delay_timer_->on_timeout.disconnect(timer_conn_id_);
        timer_conn_id_ = 0;
    }
}

bool Tooltip::is_target_valid() const {
    auto target = target_node_.lock();
    if (!target) {
        return false;
    }
    return target->get_tree() != nullptr && target->get_tree() == tree_ && target->get_global_visibility() &&
           target->is_globally_input_enabled() && target->is_hovered();
}

void Tooltip::update(double dt) {
    NodeUi::update(dt);

    if ((visible_ || !delay_timer_->is_stopped()) && !target_node_.expired() && !is_target_valid()) {
        hide_tooltip();
    } else if ((visible_ || !delay_timer_->is_stopped()) && target_node_.expired() && !pending_text_.empty()) {
        // Only auto-hide if it was scheduled for a target that has since been destroyed.
        hide_tooltip();
    }
}

void Tooltip::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;
    auto default_theme = context->default_resource ? context->default_resource->get_default_theme() : nullptr;

    if (default_theme) {
        auto theme_bg = theme_override_bg.value_or(default_theme->tooltip.background);
        vector_server->draw_style_box(theme_bg, get_global_transform(), size, get_global_opacity());
    } else if (theme_override_bg.has_value()) {
        vector_server->draw_style_box(theme_override_bg.value(), get_global_transform(), size, get_global_opacity());
    }

    NodeUi::draw();
}

void Tooltip::calc_minimum_size() {
    auto context = get_context();
    auto default_theme = (context && context->default_resource) ? context->default_resource->get_default_theme() : nullptr;

    float effective_max_width = max_width_;
    if (default_theme) {
        margin_container_->set_margin({default_theme->tooltip.padding_h,
                                       default_theme->tooltip.padding_v,
                                       default_theme->tooltip.padding_h,
                                       default_theme->tooltip.padding_v});
        label_->set_font_size(theme_override_font_size.value_or(default_theme->tooltip.font_size));

        auto text_style = label_->get_text_style();
        text_style.fill = theme_override_text_color.value_or(default_theme->tooltip.text);
        label_->set_text_style(text_style);

        if (max_width_ <= 0.0f) {
            effective_max_width = default_theme->tooltip.max_width;
        }
    } else {
        if (theme_override_font_size.has_value()) {
            label_->set_font_size(theme_override_font_size.value());
        }
        if (theme_override_text_color.has_value()) {
            auto text_style = label_->get_text_style();
            text_style.fill = theme_override_text_color.value();
            label_->set_text_style(text_style);
        }
    }

    const auto margin = margin_container_->get_margin();
    const Vec2F margin_size{margin.left + margin.right, margin.top + margin.bottom};

    label_->set_word_wrap(false);
    label_->set_size({0.0f, 0.0f});
    label_->calc_minimum_size();

    const Vec2F unwrapped_size = label_->get_effective_minimum_size();
    wrapped_layout_ = false;

    if (effective_max_width > 0.0f && unwrapped_size.x > effective_max_width) {
        wrapped_layout_ = true;
        label_->set_word_wrap(true);
        label_->set_size({effective_max_width, 0.0f});
        label_->calc_minimum_size();
        const float wrapped_width = std::max(effective_max_width, label_->get_effective_minimum_size().x);
        calculated_minimum_size = Vec2F{wrapped_width, label_->get_effective_minimum_size().y} + margin_size;
    } else {
        calculated_minimum_size = unwrapped_size + margin_size;
    }
}

void Tooltip::adjust_layout() {
    size = get_effective_minimum_size();

    Vec2F view_size{};
    if (parent && parent->is_render_target()) {
        view_size = static_cast<RenderTarget *>(parent)->get_size().to_f32();
    } else if (tree_) {
        view_size = tree_->get_view_size().to_f32();
    }

    Vec2F pos = anchor_cursor_pos_ + cursor_offset_;
    constexpr float edge_margin = 4.0f;

    if (view_size.x > 0.0f && view_size.y > 0.0f) {
        if (pos.x + size.x > view_size.x - edge_margin) {
            pos.x = anchor_cursor_pos_.x - size.x - 8.0f;
        }
        if (pos.y + size.y > view_size.y - edge_margin) {
            pos.y = anchor_cursor_pos_.y - size.y - 8.0f;
        }

        if (view_size.x > size.x + edge_margin * 2.0f) {
            pos.x = std::clamp(pos.x, edge_margin, view_size.x - size.x - edge_margin);
        } else {
            pos.x = std::max(0.0f, pos.x);
        }

        if (view_size.y > size.y + edge_margin * 2.0f) {
            pos.y = std::clamp(pos.y, edge_margin, view_size.y - size.y - edge_margin);
        } else {
            pos.y = std::max(0.0f, pos.y);
        }
    }

    position = pos;

    margin_container_->set_position({0.0f, 0.0f});
    margin_container_->set_size(size);
    margin_container_->adjust_layout();

    if (wrapped_layout_) {
        const auto margin = margin_container_->get_margin();
        label_->set_size({size.x - margin.left - margin.right, size.y - margin.top - margin.bottom});
        label_->adjust_layout();
    }
}

void Tooltip::set_text(const std::string &text) {
    if (label_->get_text() == text) {
        return;
    }
    label_->set_text(text);
    queue_relayout();
}

std::string Tooltip::get_text() const {
    return label_->get_text();
}

void Tooltip::set_delay(float delay_seconds) {
    delay_ = std::max(0.0f, delay_seconds);
}

float Tooltip::get_delay() const {
    return delay_;
}

void Tooltip::set_max_width(float max_width) {
    if (max_width_ == max_width) {
        return;
    }
    max_width_ = max_width;
    queue_relayout();
}

float Tooltip::get_max_width() const {
    return max_width_;
}

void Tooltip::set_cursor_offset(Vec2F offset) {
    cursor_offset_ = offset;
    queue_relayout();
}

Vec2F Tooltip::get_cursor_offset() const {
    return cursor_offset_;
}

void Tooltip::schedule_tooltip(const std::weak_ptr<NodeUi> &target, const std::string &text, Vec2F cursor_pos) {
    if (text.empty()) {
        hide_tooltip();
        return;
    }

    auto current_target = target_node_.lock();
    auto new_target = target.lock();

    if (current_target && current_target == new_target && pending_text_ == text) {
        // Keep existing timer running or keep tooltip visible without jittering.
        if (!visible_) {
            anchor_cursor_pos_ = cursor_pos;
        }
        return;
    }

    set_visibility(false);
    target_node_ = target;
    pending_text_ = text;
    anchor_cursor_pos_ = cursor_pos;

    if (delay_ <= 0.0f) {
        show_tooltip(pending_text_, anchor_cursor_pos_);
    } else {
        delay_timer_->start_timer(delay_);
    }
}

void Tooltip::show_tooltip(const std::string &text, Vec2F anchor_cursor_pos) {
    delay_timer_->stop();
    anchor_cursor_pos_ = anchor_cursor_pos;
    set_text(text);
    queue_relayout();
    set_visibility(true);
}

void Tooltip::hide_tooltip() {
    delay_timer_->stop();
    target_node_.reset();
    pending_text_.clear();
    set_visibility(false);
}

} // namespace vecgui
