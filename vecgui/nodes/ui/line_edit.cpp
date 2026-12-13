#include "line_edit.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "../../common/context.h"
#include "../../resources/default_resource.h"
#include "../../servers/input_server.h"
#include "../../servers/vector_server.h"

namespace vecgui {

namespace {

std::string strip_line_breaks(const std::string &src) {
    std::string dst;
    dst.reserve(src.size());
    for (const char c : src) {
        if (c != '\r' && c != '\n') {
            dst.push_back(c);
        }
    }
    return dst;
}

std::string keep_ascii_digits(const std::string &src) {
    std::string dst;
    for (const char c : src) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            dst.push_back(c);
        }
    }
    return dst;
}

} // namespace

LineEdit::LineEdit() {
    type = NodeType::LineEdit;
    focus_mode = FocusMode::All;

    label_ = std::make_shared<Label>();
    label_->set_horizontal_alignment(Alignment::Begin);
    label_->set_vertical_alignment(Alignment::Center);
    label_->set_mouse_filter(MouseFilter::Ignore);
    label_->set_word_wrap(false);

    add_embedded_child(label_);

    cursor_entered_conn_id_ = on_cursor_entered.connect([this] {
        if (auto context = get_context()) {
            context->input_server->set_cursor(context->render_context, get_window_index(), CursorShape::IBeam);
        }
    });

    cursor_exited_conn_id_ = on_cursor_exited.connect([this] {
        if (auto context = get_context()) {
            context->input_server->set_cursor(context->render_context, get_window_index(), CursorShape::Arrow);
        }
    });
}

LineEdit::~LineEdit() {
    on_cursor_entered.disconnect(cursor_entered_conn_id_);
    cursor_entered_conn_id_ = 0;
    on_cursor_exited.disconnect(cursor_exited_conn_id_);
    cursor_exited_conn_id_ = 0;
}

std::string LineEdit::filter_text(const std::string &src) const {
    std::string filtered = numbers_only_ ? keep_ascii_digits(src) : strip_line_breaks(src);
    if (max_length_ > 0) {
        std::u32string u32;
        utf8_to_utf32(filtered, u32);
        if (u32.size() > max_length_) {
            u32.resize(max_length_);
            filtered = utf32_to_utf8(u32);
        }
    }
    return filtered;
}

void LineEdit::sync_display_label() {
    if (text_u32_.empty()) {
        label_->set_text(placeholder_text_);
    } else if (secret_) {
        const std::string &ch = secret_character_.empty() ? std::string("*") : secret_character_;
        std::string masked;
        masked.reserve(text_u32_.size() * ch.size());
        for (size_t i = 0; i < text_u32_.size(); ++i) {
            masked += ch;
        }
        label_->set_text(masked);
    } else {
        label_->set_text(text_);
    }
    scroll_update_pending_ = true;
}

void LineEdit::set_text(std::string new_text) {
    text_ = filter_text(new_text);
    text_u32_.clear();
    utf8_to_utf32(text_, text_u32_);

    current_caret_index_ = 0;
    selection_start_index_ = 0;
    scroll_offset_x_ = 0.0f;
    caret_blink_timer_ = 0.0f;

    sync_display_label();
    queue_relayout();
}

void LineEdit::set_placeholder_text(std::string placeholder) {
    placeholder_text_ = strip_line_breaks(placeholder);
    if (text_u32_.empty()) {
        sync_display_label();
        queue_relayout();
    }
}

void LineEdit::set_secret(bool enabled) {
    if (secret_ == enabled) {
        return;
    }
    secret_ = enabled;
    if (!text_u32_.empty()) {
        sync_display_label();
        queue_relayout();
    }
}

void LineEdit::set_secret_character(std::string ch) {
    std::u32string u32;
    utf8_to_utf32(ch, u32);
    secret_character_ = u32.empty() ? "*" : cpp11_codepoint_to_utf8(u32[0]);
    if (secret_ && !text_u32_.empty()) {
        sync_display_label();
        queue_relayout();
    }
}

void LineEdit::set_editable(bool new_value) {
    editable_ = new_value;
}

void LineEdit::set_numbers_only(bool new_value) {
    numbers_only_ = new_value;
    if (numbers_only_ && !text_.empty()) {
        const std::string filtered = filter_text(text_);
        if (filtered != text_) {
            set_text(filtered);
        }
    }
}

void LineEdit::set_max_length(uint32_t max_length) {
    max_length_ = max_length;
    if (max_length_ > 0 && text_u32_.size() > max_length_) {
        text_u32_.resize(max_length_);
        text_ = utf32_to_utf8(text_u32_);
        current_caret_index_ = std::min(current_caret_index_, max_length_);
        selection_start_index_ = std::min(selection_start_index_, max_length_);
        sync_display_label();
        queue_relayout();
    }
}

void LineEdit::set_horizontal_alignment(Alignment alignment) {
    if (horizontal_alignment_ == alignment) {
        return;
    }
    horizontal_alignment_ = alignment;
    label_->set_horizontal_alignment(alignment);
    queue_relayout();
}

void LineEdit::set_font_size(uint32_t new_font_size) {
    label_->set_font_size(new_font_size);
    queue_relayout();
}

uint32_t LineEdit::get_font_size() const {
    return label_->get_font_size();
}

void LineEdit::set_font(const std::shared_ptr<Font> &new_font) {
    label_->set_font(new_font);
    queue_relayout();
}

void LineEdit::set_padding(float padding) {
    padding_ = std::max(0.0f, padding);
    queue_relayout();
}

void LineEdit::set_caret_index(uint32_t index) {
    const uint32_t max_index = static_cast<uint32_t>(text_u32_.size());
    current_caret_index_ = std::min(index, max_index);
    selection_start_index_ = current_caret_index_;
    caret_blink_timer_ = 0.0f;
    caret_moved_pending_ = true;
    scroll_update_pending_ = true;
}

void LineEdit::select_all() {
    selection_start_index_ = 0;
    current_caret_index_ = static_cast<uint32_t>(text_u32_.size());
    caret_blink_timer_ = 0.0f;
    caret_moved_pending_ = true;
    scroll_update_pending_ = true;
}

void LineEdit::clear_selection() {
    selection_start_index_ = current_caret_index_;
}

float LineEdit::line_start_x() const {
    if (text_u32_.empty()) {
        return 0.0f;
    }
    const auto &glyphs = label_->get_glyphs();
    const auto &glyph_positions = label_->get_glyph_positions();
    if (glyphs.empty() || glyphs.size() != glyph_positions.size()) {
        return 0.0f;
    }
    return glyph_positions[0].x - glyphs[0].x_offset;
}

float LineEdit::line_end_x() const {
    if (text_u32_.empty()) {
        return 0.0f;
    }
    const auto &glyphs = label_->get_glyphs();
    const auto &glyph_positions = label_->get_glyph_positions();
    if (glyphs.empty() || glyphs.size() != glyph_positions.size()) {
        return 0.0f;
    }
    const auto &last_g = glyphs.back();
    const auto &last_pos = glyph_positions.back();
    return last_pos.x - last_g.x_offset + last_g.x_advance;
}

float LineEdit::caret_x_for_index(uint32_t caret_index) const {
    if (text_u32_.empty() || caret_index == 0) {
        return line_start_x();
    }
    if (caret_index >= text_u32_.size()) {
        return line_end_x();
    }

    const auto &glyphs = label_->get_glyphs();
    const auto &glyph_positions = label_->get_glyph_positions();
    if (glyphs.size() != glyph_positions.size()) {
        return line_start_x();
    }

    for (size_t g = 0; g < glyphs.size(); ++g) {
        const auto &glyph = glyphs[g];
        const float left_x = glyph_positions[g].x - glyph.x_offset;
        const float right_x = left_x + glyph.x_advance;

        if (static_cast<int32_t>(caret_index) <= glyph.start) {
            return left_x;
        }
        if (static_cast<int32_t>(caret_index) < glyph.end) {
            const float span = static_cast<float>(std::max(1, glyph.end - glyph.start));
            const float ratio = static_cast<float>(static_cast<int32_t>(caret_index) - glyph.start) / span;
            return left_x + ratio * glyph.x_advance;
        }
        if (static_cast<int32_t>(caret_index) == glyph.end) {
            return right_x;
        }
    }

    return line_end_x();
}

uint32_t LineEdit::caret_index_at_x(float rel_x) const {
    if (text_u32_.empty()) {
        return 0;
    }
    const auto &glyphs = label_->get_glyphs();
    const auto &glyph_positions = label_->get_glyph_positions();
    if (glyphs.empty() || glyphs.size() != glyph_positions.size() || rel_x <= line_start_x()) {
        return 0;
    }

    for (size_t g = 0; g < glyphs.size(); ++g) {
        const auto &glyph = glyphs[g];
        const float left_x = glyph_positions[g].x - glyph.x_offset;
        const float right_x = left_x + glyph.x_advance;
        const float mid_x = 0.5f * (left_x + right_x);
        if (rel_x < mid_x) {
            return static_cast<uint32_t>(glyph.start);
        }
    }

    return static_cast<uint32_t>(text_u32_.size());
}

float LineEdit::caret_top_in_label() const {
    const float font_size = static_cast<float>(label_->get_font_size());
    return std::max(0.0f, (label_->get_size().y - font_size) * 0.5f);
}

void LineEdit::ensure_caret_visible() {
    const float content_width = std::max(0.0f, size.x - padding_ * 2.0f);
    const float caret_margin = 2.0f;

    if (text_u32_.empty() || content_width <= 0.0f) {
        scroll_offset_x_ = 0.0f;
    } else {
        const float text_width = std::max(0.0f, line_end_x() - line_start_x());
        if (text_width + caret_margin <= content_width) {
            scroll_offset_x_ = 0.0f;
        } else {
            const float caret_x = caret_x_for_index(current_caret_index_) + label_->get_alignment_shift().x;
            const float max_scroll = std::max(0.0f, text_width + caret_margin - content_width);
            scroll_offset_x_ = std::clamp(scroll_offset_x_, 0.0f, max_scroll);
            if (caret_x - scroll_offset_x_ > content_width - caret_margin) {
                scroll_offset_x_ = caret_x - (content_width - caret_margin);
            } else if (caret_x - scroll_offset_x_ < 0.0f) {
                scroll_offset_x_ = caret_x;
            }
            scroll_offset_x_ = std::clamp(scroll_offset_x_, 0.0f, max_scroll);
        }
    }

    label_->set_position({padding_ - scroll_offset_x_, padding_});
    label_->calc_global_transform(get_global_transform());
}

void LineEdit::delete_selection() {
    if (!editable_ || selection_start_index_ == current_caret_index_) {
        return;
    }
    const uint32_t start_index = std::min(selection_start_index_, current_caret_index_);
    const uint32_t count = std::max(selection_start_index_, current_caret_index_) - start_index;
    text_u32_.erase(start_index, count);
    text_ = utf32_to_utf8(text_u32_);
    current_caret_index_ = start_index;
    selection_start_index_ = start_index;
    sync_display_label();
    queue_relayout();
}

void LineEdit::input(InputEvent &event) {
    auto context = get_context();
    if (!context) {
        return;
    }

    auto input_server = context->input_server;

    bool consume_flag = false;
    bool text_changed = false;
    bool caret_moved = false;

    const uint32_t codepoint_count = static_cast<uint32_t>(text_u32_.size());

    switch (event.type) {
        case InputEventType::MouseButton: {
            const auto args = event.args.mouse_button;

            if (!event.consumed && !event.pointer_clipped && has_point(args.position) && args.button == 0) {
                if (args.pressed) {
                    const Vec2F local_pos = label_->to_local(args.position) - label_->get_alignment_shift();
                    current_caret_index_ = caret_index_at_x(local_pos.x);
                    if (!input_server->is_shift_pressed()) {
                        selection_start_index_ = current_caret_index_;
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                    is_pressed_inside = true;
                } else {
                    is_pressed_inside = false;
                }
                consume_flag = true;
            }

            if (!args.pressed) {
                is_pressed_inside = false;
            }
        } break;
        case InputEventType::MouseMotion: {
            const auto args = event.args.mouse_motion;

            if (!event.pointer_clipped && has_point(args.position)) {
                consume_flag = true;
            }

            if (is_pressed_inside) {
                const Vec2F local_pos = label_->to_local(args.position) - label_->get_alignment_shift();
                current_caret_index_ = caret_index_at_x(local_pos.x);
                caret_blink_timer_ = 0.0f;
                caret_moved = true;
            }
        } break;
        case InputEventType::Text: {
            if (!has_focus() || event.consumed) {
                break;
            }

            if (editable_) {
                if (input_server->is_ctrl_pressed() || input_server->is_super_pressed()) {
                    break;
                }

                const char32_t cp = event.args.text.codepoint;
                if (cp == U'\r' || cp == U'\n') {
                    break;
                }
                if (numbers_only_ && (cp < 48 || cp > 57)) {
                    break;
                }

                if (selection_start_index_ != current_caret_index_) {
                    delete_selection();
                }

                if (max_length_ == 0 || text_u32_.size() < max_length_) {
                    text_u32_.insert(text_u32_.begin() + current_caret_index_, cp);
                    text_ = utf32_to_utf8(text_u32_);
                    current_caret_index_++;
                    selection_start_index_ = current_caret_index_;
                    caret_blink_timer_ = 0.0f;
                    sync_display_label();
                    queue_relayout();
                    text_changed = true;
                    caret_moved = true;
                }
            }

            consume_flag = true;
        } break;
        case InputEventType::Key: {
            if (!has_focus() || event.consumed) {
                break;
            }

            const auto &key_args = event.args.key;
            const bool shift_held = key_args.shift || input_server->is_shift_pressed();
            const bool ctrl_or_cmd_held =
                key_args.ctrl || key_args.super || input_server->is_ctrl_pressed() || input_server->is_super_pressed();

            if (key_args.key == KeyCode::Backspace) {
                if (key_args.pressed || key_args.repeated) {
                    if (selection_start_index_ != current_caret_index_) {
                        if (editable_) {
                            delete_selection();
                            text_changed = true;
                        }
                    } else if (editable_ && current_caret_index_ > 0) {
                        text_u32_.erase(current_caret_index_ - 1, 1);
                        text_ = utf32_to_utf8(text_u32_);
                        current_caret_index_--;
                        selection_start_index_ = current_caret_index_;
                        sync_display_label();
                        queue_relayout();
                        text_changed = true;
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                }
                consume_flag = true;
            } else if (key_args.key == KeyCode::Delete) {
                if (key_args.pressed || key_args.repeated) {
                    if (selection_start_index_ != current_caret_index_) {
                        if (editable_) {
                            delete_selection();
                            text_changed = true;
                        }
                    } else if (editable_ && current_caret_index_ < codepoint_count) {
                        text_u32_.erase(current_caret_index_, 1);
                        text_ = utf32_to_utf8(text_u32_);
                        sync_display_label();
                        queue_relayout();
                        text_changed = true;
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                }
                consume_flag = true;
            } else if (key_args.key == KeyCode::Enter) {
                if (key_args.pressed) {
                    on_text_submitted.emit(text_);
                }
                consume_flag = true;
            } else if (key_args.pressed || key_args.repeated) {
                if (key_args.key == KeyCode::Left) {
                    if (!shift_held && current_caret_index_ != selection_start_index_) {
                        current_caret_index_ = std::min(selection_start_index_, current_caret_index_);
                        selection_start_index_ = current_caret_index_;
                    } else if (current_caret_index_ > 0) {
                        current_caret_index_--;
                        if (!shift_held) {
                            selection_start_index_ = current_caret_index_;
                        }
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::Right) {
                    if (!shift_held && current_caret_index_ != selection_start_index_) {
                        current_caret_index_ = std::max(selection_start_index_, current_caret_index_);
                        selection_start_index_ = current_caret_index_;
                    } else if (current_caret_index_ < codepoint_count) {
                        current_caret_index_++;
                        if (!shift_held) {
                            selection_start_index_ = current_caret_index_;
                        }
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::Home) {
                    current_caret_index_ = 0;
                    if (!shift_held) {
                        selection_start_index_ = 0;
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::End) {
                    current_caret_index_ = codepoint_count;
                    if (!shift_held) {
                        selection_start_index_ = current_caret_index_;
                    }
                    caret_blink_timer_ = 0.0f;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::A && ctrl_or_cmd_held) {
                    select_all();
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::C && ctrl_or_cmd_held) {
                    if (!secret_) {
                        const uint32_t start_index = std::min(selection_start_index_, current_caret_index_);
                        const uint32_t count = std::max(selection_start_index_, current_caret_index_) - start_index;
                        input_server->set_clipboard(utf32_to_utf8(text_u32_.substr(start_index, count)));
                    }
                    consume_flag = true;
                } else if (key_args.key == KeyCode::V && ctrl_or_cmd_held) {
                    if (editable_) {
                        if (selection_start_index_ != current_caret_index_) {
                            delete_selection();
                        }
                        std::string clipboard_text =
                            numbers_only_ ? keep_ascii_digits(input_server->get_clipboard())
                                          : strip_line_breaks(input_server->get_clipboard());

                        std::u32string paste_u32;
                        utf8_to_utf32(clipboard_text, paste_u32);
                        if (max_length_ > 0) {
                            const size_t remaining =
                                text_u32_.size() >= max_length_ ? 0 : (max_length_ - text_u32_.size());
                            if (paste_u32.size() > remaining) {
                                paste_u32.resize(remaining);
                            }
                        }

                        if (!paste_u32.empty()) {
                            text_u32_.insert(current_caret_index_, paste_u32);
                            text_ = utf32_to_utf8(text_u32_);
                            current_caret_index_ += static_cast<uint32_t>(paste_u32.size());
                            selection_start_index_ = current_caret_index_;
                            caret_blink_timer_ = 0.0f;
                            sync_display_label();
                            queue_relayout();
                            text_changed = true;
                            caret_moved = true;
                        }
                    }
                    consume_flag = true;
                } else if (key_args.key == KeyCode::X && ctrl_or_cmd_held) {
                    if (!secret_) {
                        const uint32_t start_index = std::min(selection_start_index_, current_caret_index_);
                        const uint32_t count = std::max(selection_start_index_, current_caret_index_) - start_index;
                        input_server->set_clipboard(utf32_to_utf8(text_u32_.substr(start_index, count)));
                        if (editable_ && count > 0) {
                            delete_selection();
                            caret_blink_timer_ = 0.0f;
                            text_changed = true;
                            caret_moved = true;
                        }
                    }
                    consume_flag = true;
                }
            }
        } break;
        default:
            break;
    }

    if (text_changed) {
        on_text_changed.emit();
    }
    if (caret_moved) {
        caret_moved_pending_ = true;
        scroll_update_pending_ = true;
    }

    NodeUi::input(event);

    if (consume_flag) {
        event.consumed = true;
    }
}

void LineEdit::update(double dt) {
    NodeUi::update(dt);
    caret_blink_timer_ += static_cast<float>(dt);
}

void LineEdit::after_update(double dt) {
    NodeUi::after_update(dt);

    if (scroll_update_pending_ || caret_moved_pending_) {
        ensure_caret_visible();
        scroll_update_pending_ = false;
    }
    if (caret_moved_pending_) {
        caret_moved_pending_ = false;
        on_caret_moved.emit(get_caret_rect());
    }
}

void LineEdit::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    NodeUi::draw();

    auto vector_server = context->vector_server;
    auto default_theme = context->default_resource->get_default_theme();

    const bool effectively_disabled = !is_globally_input_enabled();
    ColorU target_text_color = default_theme->label.text;
    if (effectively_disabled) {
        target_text_color = default_theme->button.text_disabled;
    } else if (text_u32_.empty()) {
        target_text_color = theme_override_placeholder_color.value_or(default_theme->button.text_disabled);
    }

    auto text_style = label_->get_text_style();
    if (!std::holds_alternative<ColorU>(text_style.fill) || std::get<ColorU>(text_style.fill) != target_text_color) {
        text_style.set_fill_color(target_text_color);
        label_->set_text_style(text_style);
    }

    const StyleBox theme_normal = theme_override_normal.value_or(default_theme->text_edit.normal);
    const StyleBox theme_focused = theme_override_focused.value_or(default_theme->text_edit.focused);

    std::optional<StyleBox> active_style_box = has_focus() ? theme_focused : theme_normal;
    if ((!editable_ || effectively_disabled) && theme_override_uneditable.has_value()) {
        active_style_box = theme_override_uneditable;
    }

    if (active_style_box.has_value()) {
        vector_server->draw_style_box(active_style_box.value(), get_global_transform(), size, get_global_opacity());
    }
}

void LineEdit::pre_draw_children() {
    NodeUi::pre_draw_children();
    clip_pushed_ = false;

    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;
    auto canvas = vector_server->get_canvas();
    if (!canvas) {
        return;
    }

    const RectF content_rect(padding_,
                             padding_,
                             std::max(padding_, size.x - padding_),
                             std::max(padding_, size.y - padding_));

    canvas->save_state();
    clip_pushed_ = true;

    Pathfinder::Path2d clip_path;
    clip_path.add_rect(content_rect, 0);
    canvas->set_transform(vector_server->compute_canvas_transform(get_global_transform()));
    canvas->clip_path(clip_path, Pathfinder::FillRule::Winding);

    // Draw selection box behind the text label.
    if (has_focus() && selection_start_index_ != current_caret_index_ && !text_u32_.empty()) {
        auto default_theme = context->default_resource->get_default_theme();
        const StyleBox theme_selection = theme_override_selection.value_or(default_theme->text_edit.selection);

        const uint32_t sel_min = std::min(current_caret_index_, selection_start_index_);
        const uint32_t sel_max = std::max(current_caret_index_, selection_start_index_);
        const float x0 = caret_x_for_index(sel_min);
        const float x1 = caret_x_for_index(sel_max);

        if (x1 > x0) {
            const float font_size = static_cast<float>(label_->get_font_size());
            const Vec2F box_pos(label_->get_alignment_shift().x + x0, caret_top_in_label());
            const auto box_xform = label_->get_global_transform() * Transform2::from_translation(box_pos);
            vector_server->draw_style_box(theme_selection, box_xform, Vec2F(x1 - x0, font_size), get_global_opacity());
        }
    }
}

void LineEdit::post_draw_children() {
    if (clip_pushed_) {
        auto context = get_context();
        if (context) {
            auto vector_server = context->vector_server;
            auto canvas = vector_server->get_canvas();

            // Restore the tight text/selection clip first so scrolled-out text stays inside padding,
            // then draw the caret within a slightly wider rect so its stroke isn't halved at x = padding_.
            if (canvas) {
                canvas->restore_state();
            }

            if (has_focus() && editable_) {
                auto default_theme = context->default_resource->get_default_theme();
                StyleLine theme_caret = theme_override_caret.value_or(default_theme->text_edit.caret);
                const float caret_alpha = 0.15f + 0.85f * (0.5f + 0.5f * std::cos(caret_blink_timer_ * 5.0f));
                theme_caret.color.a_ =
                    static_cast<uint8_t>(static_cast<float>(theme_caret.color.a_) * caret_alpha);

                const float half_w = std::max(1.0f, theme_caret.width * 0.5f);
                const RectF caret_clip(std::max(0.0f, padding_ - half_w),
                                       padding_,
                                       std::min(size.x, std::max(padding_, size.x - padding_ + half_w)),
                                       std::max(padding_, size.y - padding_));
                if (canvas) {
                    canvas->save_state();
                    Pathfinder::Path2d clip_path;
                    clip_path.add_rect(caret_clip, 0);
                    canvas->set_transform(vector_server->compute_canvas_transform(get_global_transform()));
                    canvas->clip_path(clip_path, Pathfinder::FillRule::Winding);
                }

                const float font_size = static_cast<float>(label_->get_font_size());
                const float caret_x =
                    text_u32_.empty() ? 0.0f : (label_->get_alignment_shift().x + caret_x_for_index(current_caret_index_));
                const Vec2F caret_pos(caret_x, caret_top_in_label());
                const Vec2F start = caret_pos + Vec2F(0.0f, 2.0f);
                const Vec2F end = start + Vec2F(0.0f, std::max(4.0f, font_size - 4.0f));
                vector_server->draw_style_line(
                    theme_caret, label_->get_global_transform(), start, end, get_global_opacity());

                if (canvas) {
                    canvas->restore_state();
                }
            }
        }
        clip_pushed_ = false;
    }

    NodeUi::post_draw_children();
}

void LineEdit::calc_minimum_size() {
    const float font_size = static_cast<float>(label_->get_font_size());
    calculated_minimum_size = Vec2F(font_size + padding_ * 2.0f, font_size + padding_ * 2.0f);
}

void LineEdit::adjust_layout() {
    const float content_width = std::max(0.0f, size.x - padding_ * 2.0f);
    const float content_height = std::max(0.0f, size.y - padding_ * 2.0f);
    const float text_width = label_->get_effective_minimum_size().x;
    label_->set_size({std::max(content_width, text_width), content_height});
    scroll_update_pending_ = true;
}

RectF LineEdit::get_caret_rect() const {
    const float font_size = static_cast<float>(label_->get_font_size());
    const float caret_x =
        text_u32_.empty() ? 0.0f : (label_->get_alignment_shift().x + caret_x_for_index(current_caret_index_));
    const Vec2F pos_in_edit = label_->get_position() + Vec2F(caret_x, caret_top_in_label());
    return RectF(pos_in_edit, pos_in_edit + Vec2F(2.0f, font_size));
}

void LineEdit::on_focus_gained() {
    caret_blink_timer_ = 0.0f;
}

} // namespace vecgui
