#include "text_edit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <string>

#include "../../common/context.h"
#include "../../common/utils.h"
#include "../../resources/default_resource.h"
#include "../../servers/input_server.h"
#include "../../servers/vector_server.h"
#include "container/margin_container.h"

namespace vecgui {

namespace {

std::string keep_numbers(const std::string &src) {
    std::string dst;

    for (const char c : src) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            dst += c;
        }
    }

    return dst;
}

// Normalize CRLF ("\r\n") and CR ("\r") line endings to LF ("\n").
// Font::get_glyphs() splits paragraphs only on '\n', and a stray '\r' would both
// shape as a missing-glyph box and occupy an extra codepoint for caret movement.
std::string normalize_newlines(const std::string &src) {
    std::string dst;
    dst.reserve(src.size());
    for (size_t i = 0; i < src.size(); ++i) {
        if (src[i] == '\r') {
            // Collapse "\r\n" into a single '\n' instead of producing two line breaks.
            if (i + 1 < src.size() && src[i + 1] == '\n') {
                ++i;
            }
            dst.push_back('\n');
        } else {
            dst.push_back(src[i]);
        }
    }
    return dst;
}

} // namespace

TextEdit::TextEdit() {
    type = NodeType::TextEdit;
    focus_mode = FocusMode::All;

    label = std::make_shared<Label>();
    label->set_horizontal_alignment(Alignment::Begin);
    label->set_vertical_alignment(single_line ? Alignment::Center : Alignment::Begin);
    label->set_mouse_filter(MouseFilter::Ignore);
    label->set_word_wrap(true);

    margin_container = std::make_shared<MarginContainer>();
    margin_container->set_margin_all(4);
    margin_container->add_child(label);
    margin_container->set_mouse_filter(MouseFilter::Ignore);
    margin_container->set_anchor_flag(AnchorFlag::FullRect);

    add_embedded_child(margin_container);

    set_text("Enter text");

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

TextEdit::~TextEdit() {
    on_cursor_entered.disconnect(cursor_entered_conn_id_);
    cursor_entered_conn_id_ = 0;
    on_cursor_exited.disconnect(cursor_exited_conn_id_);
    cursor_exited_conn_id_ = 0;
}

void TextEdit::set_text(std::string new_text) {
    if (numbers_only) {
        new_text = keep_numbers(new_text);
    } else if (single_line) {
        std::string filtered;
        filtered.reserve(new_text.size());
        for (char c : new_text) {
            if (c != '\r' && c != '\n') {
                filtered.push_back(c);
            }
        }
        new_text = std::move(filtered);
    } else {
        new_text = normalize_newlines(new_text);
    }

    label->set_text(new_text);
    current_caret_index = 0;
    selection_start_index = 0;
    desired_caret_x_.reset();
    caret_blink_timer = 0;
}

std::string TextEdit::get_text() const {
    return label->get_text();
}

// Convert Label's glyph-level Line list into editor-oriented VisualLineInfo entries
// with codepoint intervals and layout-space coordinates (before Label alignment_shift).
std::vector<TextEdit::VisualLineInfo> TextEdit::build_visual_lines() const {
    std::vector<VisualLineInfo> result;

    const auto &text_u32 = label->get_text_u32();
    const auto &glyphs = label->get_glyphs();
    const auto &glyph_positions = label->get_glyph_positions();
    const auto &label_lines = label->get_lines();

    const float font_size = static_cast<float>(label->get_font_size());
    const float line_step = font_size + label->get_line_spacing();

    // Fall back to a single empty line if text is empty or Label layout has not settled yet.
    if (text_u32.empty() || label_lines.empty() || glyphs.size() != glyph_positions.size()) {
        VisualLineInfo empty_line;
        empty_line.start_cp = 0;
        empty_line.end_cp = 0;
        empty_line.y_top = 0.0f;
        result.push_back(empty_line);
        return result;
    }

    uint32_t prev_end_cp = 0;
    for (size_t i = 0; i < label_lines.size(); ++i) {
        const auto &line = label_lines[i];
        const int32_t gs = static_cast<int32_t>(line.glyph_ranges.start);
        const int32_t ge = static_cast<int32_t>(line.glyph_ranges.end);

        VisualLineInfo info;
        info.y_top = static_cast<float>(i) * line_step;
        info.glyph_start = gs;
        info.glyph_end = ge;

        if (gs < ge && ge <= static_cast<int32_t>(glyphs.size())) {
            const bool has_newline = (glyphs[ge - 1].text == "\n");
            info.ends_with_newline = has_newline;
            info.start_cp = static_cast<uint32_t>(glyphs[gs].start);
            // glyph_positions[gs].x already includes x_offset; subtract it to recover the pen origin.
            info.line_start_x = glyph_positions[gs].x - glyphs[gs].x_offset;

            if (has_newline) {
                // Exclude the '\n' glyph so end_cp stops before the line break on this line.
                info.glyph_end = ge - 1;
                info.end_cp = static_cast<uint32_t>(glyphs[ge - 1].start);
                info.line_end_x = glyph_positions[ge - 1].x;
                prev_end_cp = static_cast<uint32_t>(glyphs[ge - 1].end);
            } else {
                info.glyph_end = ge;
                info.end_cp = static_cast<uint32_t>(glyphs[ge - 1].end);
                info.line_end_x = glyph_positions[ge - 1].x - glyphs[ge - 1].x_offset + glyphs[ge - 1].x_advance;
                prev_end_cp = info.end_cp;
            }
        } else {
            // Empty paragraph/line with no glyphs: anchor its codepoint range to the previous line's end.
            info.start_cp = prev_end_cp;
            info.end_cp = prev_end_cp;
        }

        result.push_back(info);
    }

    // Font::get_glyphs() does not emit a trailing empty Line after a final '\n',
    // so append a virtual empty line where the caret can sit after pressing Enter at EOF.
    if (!single_line && text_u32.back() == U'\n') {
        VisualLineInfo trailing_line;
        trailing_line.start_cp = static_cast<uint32_t>(text_u32.size());
        trailing_line.end_cp = trailing_line.start_cp;
        trailing_line.glyph_start = static_cast<int32_t>(glyphs.size());
        trailing_line.glyph_end = static_cast<int32_t>(glyphs.size());
        trailing_line.y_top = static_cast<float>(label_lines.size()) * line_step;
        result.push_back(trailing_line);
    }

    return result;
}

// Resolve which visual line a given codepoint caret index belongs to.
size_t TextEdit::find_line_for_caret(const std::vector<VisualLineInfo> &lines, uint32_t caret_index) const {
    if (lines.empty()) {
        return 0;
    }

    for (size_t i = 0; i < lines.size(); ++i) {
        const auto &line = lines[i];
        if (caret_index < line.end_cp) {
            return i;
        }
        if (caret_index == line.end_cp) {
            // If this line ends with an explicit '\n' (or is the last line), caret_index sits at its end.
            if (line.ends_with_newline || i + 1 == lines.size()) {
                return i;
            }
            // For soft-wrapped lines without a trailing newline, boundary codepoint belongs to the start of next line
            // unless we are at the end of the line; prefer keeping caret at start of the next line if it matches.
            if (lines[i + 1].start_cp == caret_index) {
                return i + 1;
            }
            return i;
        }
    }

    return lines.size() - 1;
}

// Map a codepoint caret index on `line` to a horizontal coordinate in Label layout space.
float TextEdit::caret_x_on_line(const VisualLineInfo &line, uint32_t caret_index) const {
    if (caret_index <= line.start_cp || line.glyph_start >= line.glyph_end) {
        return line.line_start_x;
    }
    if (caret_index >= line.end_cp) {
        return line.line_end_x;
    }

    const auto &glyphs = label->get_glyphs();
    const auto &glyph_positions = label->get_glyph_positions();

    for (int32_t g = line.glyph_start; g < line.glyph_end; ++g) {
        const auto &glyph = glyphs[g];
        const float left_x = glyph_positions[g].x - glyph.x_offset;
        const float right_x = left_x + glyph.x_advance;

        if (static_cast<int32_t>(caret_index) <= glyph.start) {
            return left_x;
        }
        // Multi-codepoint cluster: interpolate proportionally across the glyph's advance width.
        if (static_cast<int32_t>(caret_index) < glyph.end) {
            const float span = static_cast<float>(std::max(1, glyph.end - glyph.start));
            const float ratio = static_cast<float>(static_cast<int32_t>(caret_index) - glyph.start) / span;
            return left_x + ratio * glyph.x_advance;
        }
        if (static_cast<int32_t>(caret_index) == glyph.end) {
            return right_x;
        }
    }

    return line.line_end_x;
}

// Hit-test a horizontal coordinate `rel_x` against the glyphs on `line` and return the nearest caret index.
uint32_t TextEdit::caret_index_on_line_at_x(const VisualLineInfo &line, float rel_x) const {
    if (line.glyph_start >= line.glyph_end || rel_x <= line.line_start_x) {
        return line.start_cp;
    }

    const auto &glyphs = label->get_glyphs();
    const auto &glyph_positions = label->get_glyph_positions();

    // Snap to the start of the first glyph whose midpoint lies to the right of `rel_x`.
    for (int32_t g = line.glyph_start; g < line.glyph_end; ++g) {
        const auto &glyph = glyphs[g];
        const float left_x = glyph_positions[g].x - glyph.x_offset;
        const float right_x = left_x + glyph.x_advance;
        const float mid_x = 0.5f * (left_x + right_x);

        if (rel_x < mid_x) {
            return static_cast<uint32_t>(glyph.start);
        }
    }

    return line.end_cp;
}

void TextEdit::input(InputEvent &event) {
    auto context = get_context();
    if (!context) {
        return;
    }

    auto input_server = context->input_server;

    // Handle mouse input propagation.
    bool consume_flag = false;
    bool text_changed = false;
    bool caret_moved = false;

    const uint32_t codepoint_count = static_cast<uint32_t>(label->get_text_u32().size());

    switch (event.type) {
        case InputEventType::MouseButton: {
            auto args = event.args.mouse_button;

            if (!event.consumed && has_point(args.position) && args.button == 0) {
                if (args.pressed) {
                    const auto local_mouse_pos_to_label = label->to_local(args.position) - label->get_alignment_shift();
                    const uint32_t clicked_index = calculate_caret_index(local_mouse_pos_to_label);
                    current_caret_index = clicked_index;
                    if (!input_server->is_shift_pressed()) {
                        selection_start_index = current_caret_index;
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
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
            auto args = event.args.mouse_motion;

            if (has_point(args.position)) {
                consume_flag = true;
            }

            if (is_pressed_inside) {
                const auto local_mouse_pos_to_label = label->to_local(args.position) - label->get_alignment_shift();
                current_caret_index = calculate_caret_index(local_mouse_pos_to_label);
                desired_caret_x_.reset();
                caret_blink_timer = 0;
                caret_moved = true;

                Logger::verbose("Caret position: current " + std::to_string(current_caret_index) + ", selected " +
                                    std::to_string(selection_start_index),
                                "vecgui");
            }
        } break;
        case InputEventType::Text: {
            if (!has_focus() || event.consumed) {
                break;
            }

            if (editable) {
                if (input_server->is_ctrl_pressed() || input_server->is_super_pressed()) {
                    break;
                }

                if (numbers_only && (event.args.text.codepoint < 48 || event.args.text.codepoint > 57)) {
                    break;
                }

                if (selection_start_index != current_caret_index) {
                    delete_selection();
                }

                label->insert_text(current_caret_index, cpp11_codepoint_to_utf8(event.args.text.codepoint));

                current_caret_index++;
                selection_start_index = current_caret_index;
                desired_caret_x_.reset();
                caret_blink_timer = 0;
                text_changed = true;
                caret_moved = true;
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
                    if (selection_start_index != current_caret_index) {
                        if (editable) {
                            delete_selection();
                            text_changed = true;
                        }
                    } else if (editable && current_caret_index > 0) {
                        label->remove_text(current_caret_index - 1, 1);
                        current_caret_index--;
                        selection_start_index = current_caret_index;
                        text_changed = true;
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                }
                consume_flag = true;
            } else if (key_args.key == KeyCode::Delete) {
                if (key_args.pressed || key_args.repeated) {
                    if (selection_start_index != current_caret_index) {
                        if (editable) {
                            delete_selection();
                            text_changed = true;
                        }
                    } else if (editable && current_caret_index < codepoint_count) {
                        label->remove_text(current_caret_index, 1);
                        text_changed = true;
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                }
                consume_flag = true;
            } else if (key_args.key == KeyCode::Enter) {
                if (key_args.pressed || key_args.repeated) {
                    if (single_line) {
                        if (key_args.pressed) {
                            on_text_submitted.emit(get_text());
                        }
                    } else if (editable) {
                        if (selection_start_index != current_caret_index) {
                            delete_selection();
                        }
                        label->insert_text(current_caret_index, "\n");
                        current_caret_index++;
                        selection_start_index = current_caret_index;
                        desired_caret_x_.reset();
                        caret_blink_timer = 0;
                        text_changed = true;
                        caret_moved = true;
                    }
                }
                consume_flag = true;
            } else if (key_args.key == KeyCode::Tab && !single_line && !ctrl_or_cmd_held) {
                if (key_args.pressed || key_args.repeated) {
                    if (editable) {
                        if (selection_start_index != current_caret_index) {
                            delete_selection();
                        }
                        label->insert_text(current_caret_index, "    ");
                        current_caret_index += 4;
                        selection_start_index = current_caret_index;
                        desired_caret_x_.reset();
                        caret_blink_timer = 0;
                        text_changed = true;
                        caret_moved = true;
                    }
                }
                consume_flag = true;
            } else if (key_args.pressed || key_args.repeated) {
                if (key_args.key == KeyCode::Left) {
                    if (!shift_held && current_caret_index != selection_start_index) {
                        current_caret_index = std::min(selection_start_index, current_caret_index);
                        selection_start_index = current_caret_index;
                    } else if (current_caret_index > 0) {
                        current_caret_index--;
                        if (!shift_held) {
                            selection_start_index = current_caret_index;
                        }
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::Right) {
                    if (!shift_held && current_caret_index != selection_start_index) {
                        current_caret_index = std::max(selection_start_index, current_caret_index);
                        selection_start_index = current_caret_index;
                    } else if (current_caret_index < codepoint_count) {
                        current_caret_index++;
                        if (!shift_held) {
                            selection_start_index = current_caret_index;
                        }
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                    consume_flag = true;
                } else if (!single_line && (key_args.key == KeyCode::Up || key_args.key == KeyCode::Down ||
                                            key_args.key == KeyCode::PageUp || key_args.key == KeyCode::PageDown)) {
                    const auto lines = build_visual_lines();
                    const size_t cur_line_idx = find_line_for_caret(lines, current_caret_index);
                    if (!desired_caret_x_.has_value()) {
                        desired_caret_x_ = caret_x_on_line(lines[cur_line_idx], current_caret_index);
                    }

                    size_t target_line_idx = cur_line_idx;
                    const size_t page_step = 15;
                    if (key_args.key == KeyCode::Up) {
                        if (cur_line_idx > 0) {
                            target_line_idx = cur_line_idx - 1;
                        }
                    } else if (key_args.key == KeyCode::Down) {
                        if (cur_line_idx + 1 < lines.size()) {
                            target_line_idx = cur_line_idx + 1;
                        }
                    } else if (key_args.key == KeyCode::PageUp) {
                        target_line_idx = (cur_line_idx > page_step) ? (cur_line_idx - page_step) : 0;
                    } else if (key_args.key == KeyCode::PageDown) {
                        target_line_idx = std::min(lines.size() - 1, cur_line_idx + page_step);
                    }

                    current_caret_index = caret_index_on_line_at_x(lines[target_line_idx], *desired_caret_x_);
                    if (!shift_held) {
                        selection_start_index = current_caret_index;
                    }
                    caret_blink_timer = 0;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::Home) {
                    const auto lines = build_visual_lines();
                    const size_t cur_line_idx = find_line_for_caret(lines, current_caret_index);
                    current_caret_index = lines[cur_line_idx].start_cp;
                    if (!shift_held) {
                        selection_start_index = current_caret_index;
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::End) {
                    const auto lines = build_visual_lines();
                    const size_t cur_line_idx = find_line_for_caret(lines, current_caret_index);
                    current_caret_index = lines[cur_line_idx].end_cp;
                    if (!shift_held) {
                        selection_start_index = current_caret_index;
                    }
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::A && ctrl_or_cmd_held) {
                    selection_start_index = 0;
                    current_caret_index = codepoint_count;
                    desired_caret_x_.reset();
                    caret_blink_timer = 0;
                    caret_moved = true;
                    consume_flag = true;
                } else if (key_args.key == KeyCode::C && ctrl_or_cmd_held) {
                    const uint32_t start_index = std::min(selection_start_index, current_caret_index);
                    const uint32_t count = std::max(selection_start_index, current_caret_index) - start_index;
                    const std::string selected_text = label->get_sub_text(start_index, count);
                    input_server->set_clipboard(selected_text);
                    consume_flag = true;
                } else if (key_args.key == KeyCode::V && ctrl_or_cmd_held) {
                    if (editable) {
                        if (selection_start_index != current_caret_index) {
                            delete_selection();
                        }
                        std::string clipboard_text = input_server->get_clipboard();

                        if (numbers_only) {
                            clipboard_text = keep_numbers(clipboard_text);
                        } else if (single_line) {
                            std::string filtered;
                            filtered.reserve(clipboard_text.size());
                            for (char c : clipboard_text) {
                                if (c != '\r' && c != '\n') {
                                    filtered.push_back(c);
                                }
                            }
                            clipboard_text = std::move(filtered);
                        } else {
                            clipboard_text = normalize_newlines(clipboard_text);
                        }

                        std::u32string clipboard_text_u32;
                        utf8_to_utf32(clipboard_text, clipboard_text_u32);
                        label->insert_text(current_caret_index, clipboard_text);
                        current_caret_index += static_cast<uint32_t>(clipboard_text_u32.size());
                        selection_start_index = current_caret_index;
                        desired_caret_x_.reset();
                        caret_blink_timer = 0;
                        text_changed = true;
                        caret_moved = true;
                    }
                    consume_flag = true;
                } else if (key_args.key == KeyCode::X && ctrl_or_cmd_held) {
                    const uint32_t start_index = std::min(selection_start_index, current_caret_index);
                    const uint32_t count = std::max(selection_start_index, current_caret_index) - start_index;
                    const std::string selected_text = label->get_sub_text(start_index, count);
                    input_server->set_clipboard(selected_text);
                    if (editable && count > 0) {
                        delete_selection();
                        desired_caret_x_.reset();
                        caret_blink_timer = 0;
                        text_changed = true;
                        caret_moved = true;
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
    }

    NodeUi::input(event);

    if (consume_flag) {
        event.consumed = true;
    }
}

void TextEdit::update(double dt) {
    NodeUi::update(dt);

    caret_blink_timer += static_cast<float>(dt);
}

void TextEdit::after_update(double dt) {
    NodeUi::after_update(dt);

    if (caret_moved_pending_) {
        caret_moved_pending_ = false;
        on_caret_moved.emit(get_caret_rect());
    }
}

void TextEdit::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;

    auto global_transform = get_global_transform();
    auto label_transform = label->get_global_transform();
    const float global_opacity = get_global_opacity();

    auto default_theme = context->default_resource->get_default_theme();

    auto theme_normal = theme_override_normal.value_or(default_theme->text_edit.styles["normal"]);
    auto theme_focused = theme_override_focused.value_or(default_theme->text_edit.styles["focused"]);
    auto theme_caret = theme_override_caret.value_or(default_theme->text_edit.caret);
    auto theme_selection = theme_override_selection.value_or(default_theme->text_edit.styles["selection"]);

    const bool effectively_disabled = !is_globally_input_enabled();
    const ColorU target_text_color =
        effectively_disabled ? default_theme->button.colors["text_disabled"] : default_theme->label.colors["text"];
    auto text_style = label->get_text_style();
    if (!std::holds_alternative<ColorU>(text_style.fill) || std::get<ColorU>(text_style.fill) != target_text_color) {
        text_style.set_fill_color(target_text_color);
        label->set_text_style(text_style);
    }

    // Draw bg.
    {
        std::optional<StyleBox> active_style_box;
        active_style_box = has_focus() ? theme_focused : theme_normal;
        if ((!editable || effectively_disabled) && theme_override_uneditable.has_value()) {
            active_style_box = theme_override_uneditable;
        }

        if (active_style_box.has_value()) {
            vector_server->draw_style_box(active_style_box.value(), global_transform, size, global_opacity);
        }
    }

    const auto lines = build_visual_lines();
    const float font_size = static_cast<float>(label->get_font_size());
    const Vec2F alignment_shift = label->get_alignment_shift();

    // Draw selection box across visual lines.
    if (has_focus() && selection_start_index != current_caret_index) {
        const uint32_t sel_min = std::min(current_caret_index, selection_start_index);
        const uint32_t sel_max = std::max(current_caret_index, selection_start_index);

        for (const auto &line : lines) {
            if (sel_max < line.start_cp || sel_min > line.end_cp) {
                if (!(line.ends_with_newline && sel_min <= line.end_cp && sel_max > line.end_cp)) {
                    continue;
                }
            }

            const uint32_t line_sel_start = std::max(sel_min, line.start_cp);
            const uint32_t line_sel_end = std::min(sel_max, line.end_cp);

            float x0 = caret_x_on_line(line, line_sel_start);
            float x1 = caret_x_on_line(line, line_sel_end);

            if (line.ends_with_newline && sel_max > line.end_cp) {
                x1 += font_size * 0.35f;
            }

            if (x1 > x0) {
                const Vec2F box_pos = alignment_shift + Vec2F(x0, line.y_top);
                const auto box_xform = label_transform * Transform2::from_translation(box_pos);
                const Vec2F box_size(x1 - x0, font_size);
                vector_server->draw_style_box(theme_selection, box_xform, box_size, global_opacity);
            }
        }
    }

    // Draw text.
    label->draw();

    // Draw blinking caret.
    if (has_focus() && editable) {
        theme_caret.color.a_ = static_cast<uint8_t>(255.0f * std::ceil(std::max(0.0f, std::sin(caret_blink_timer * 5.0f))));

        const size_t caret_line = find_line_for_caret(lines, current_caret_index);
        const float caret_x = caret_x_on_line(lines[caret_line], current_caret_index);
        const Vec2F caret_pos = alignment_shift + Vec2F(caret_x, lines[caret_line].y_top);
        const Vec2F start = caret_pos + Vec2F(0, 2);
        const Vec2F end = start + Vec2F(0, std::max(4.0f, font_size - 4.0f));
        vector_server->draw_style_line(theme_caret, label_transform, start, end, global_opacity);
    }

    NodeUi::draw();
}

void TextEdit::calc_minimum_size() {
    Vec2F min_size = margin_container->get_effective_minimum_size();
    const auto &text_u32 = label->get_text_u32();
    if (!single_line && !text_u32.empty() && text_u32.back() == U'\n') {
        min_size.y += static_cast<float>(label->get_font_size()) + label->get_line_spacing();
    }
    calculated_minimum_size = min_size;
}

uint32_t TextEdit::calculate_caret_index(Vec2F local_cursor_position_to_label) const {
    const auto lines = build_visual_lines();
    if (lines.empty()) {
        return 0;
    }

    const float line_step = static_cast<float>(label->get_font_size()) + label->get_line_spacing();
    size_t target_line = 0;

    if (local_cursor_position_to_label.y <= lines.front().y_top) {
        target_line = 0;
    } else if (local_cursor_position_to_label.y >= lines.back().y_top + line_step) {
        target_line = lines.size() - 1;
    } else {
        for (size_t i = 0; i < lines.size(); ++i) {
            if (local_cursor_position_to_label.y < lines[i].y_top + line_step) {
                target_line = i;
                break;
            }
        }
    }

    return caret_index_on_line_at_x(lines[target_line], local_cursor_position_to_label.x);
}

Vec2F TextEdit::calculate_caret_position(int32_t target_caret_index) const {
    const auto lines = build_visual_lines();
    const uint32_t clamped = static_cast<uint32_t>(std::max(0, target_caret_index));
    const size_t line_idx = find_line_for_caret(lines, clamped);
    const float x = caret_x_on_line(lines[line_idx], clamped);
    return label->get_alignment_shift() + Vec2F(x, lines[line_idx].y_top);
}

void TextEdit::on_focus_gained() {
    caret_blink_timer = 0;
}

void TextEdit::set_editable(bool new_value) {
    editable = new_value;
}

void TextEdit::set_numbers_only(bool new_value) {
    numbers_only = new_value;
}

void TextEdit::set_single_line(bool new_value) {
    if (single_line == new_value) {
        return;
    }
    single_line = new_value;
    if (single_line) {
        label->set_vertical_alignment(Alignment::Center);
        label->set_word_wrap(false);
    } else {
        label->set_vertical_alignment(Alignment::Begin);
        label->set_word_wrap(word_wrap_);
    }
    queue_relayout();
}

void TextEdit::set_word_wrap(bool new_value) {
    word_wrap_ = new_value;
    if (!single_line) {
        label->set_word_wrap(new_value);
        queue_relayout();
    }
}

bool TextEdit::get_word_wrap() const {
    return label->get_word_wrap();
}

void TextEdit::set_vertical_alignment(Alignment alignment) {
    label->set_vertical_alignment(alignment);
}

void TextEdit::set_font_size(uint32_t new_font_size) {
    label->set_font_size(new_font_size);
    queue_relayout();
}

uint32_t TextEdit::get_font_size() const {
    return label->get_font_size();
}

void TextEdit::set_font(const std::shared_ptr<Font> &new_font) {
    label->set_font(new_font);
    queue_relayout();
}

void TextEdit::set_line_spacing(float spacing) {
    label->set_line_spacing(spacing);
    queue_relayout();
}

float TextEdit::get_line_spacing() const {
    return label->get_line_spacing();
}

void TextEdit::set_padding(float padding) {
    margin_container->set_margin_all(padding);
    queue_relayout();
}

void TextEdit::set_caret_index(uint32_t index) {
    const uint32_t max_index = static_cast<uint32_t>(label->get_text_u32().size());
    current_caret_index = std::min(index, max_index);
    selection_start_index = current_caret_index;
    desired_caret_x_.reset();
    caret_blink_timer = 0;
    caret_moved_pending_ = true;
}

void TextEdit::get_caret_line_column(uint32_t &out_line, uint32_t &out_column) const {
    const auto &text_u32 = label->get_text_u32();
    const uint32_t limit = std::min(current_caret_index, static_cast<uint32_t>(text_u32.size()));

    uint32_t line = 1;
    uint32_t col = 1;
    for (uint32_t i = 0; i < limit; ++i) {
        if (text_u32[i] == U'\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }
    }

    out_line = line;
    out_column = col;
}

RectF TextEdit::get_caret_rect() const {
    const Vec2F pos_in_label = calculate_caret_position(static_cast<int32_t>(current_caret_index));
    const Vec2F pos_in_edit = label->get_position() + pos_in_label;
    return RectF(pos_in_edit, pos_in_edit + Vec2F(2.0f, static_cast<float>(label->get_font_size())));
}

void TextEdit::delete_selection() {
    if (!editable) {
        return;
    }
    const uint32_t start_index = std::min(selection_start_index, current_caret_index);
    const uint32_t count = std::max(selection_start_index, current_caret_index) - start_index;
    label->remove_text(start_index, count);
    current_caret_index = selection_start_index = start_index;
}

} // namespace vecgui
