#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../common/geometry.h"
#include "../../resources/style_box.h"
#include "label.h"

namespace vecgui {

class MarginContainer;

/**
 * Single-line or multi-line text input field.
 */
class TextEdit : public NodeUi {
public:
    TextEdit();
    ~TextEdit() override;

    void set_text(std::string new_text);

    std::string get_text() const;

    void input(InputEvent &event) override;

    void update(double dt) override;

    void after_update(double dt) override;

    void draw() override;

    void calc_minimum_size() override;

    void set_editable(bool new_value);
    bool is_editable() const {
        return editable;
    }

    void set_numbers_only(bool new_value);

    void set_single_line(bool new_value);
    bool is_single_line() const {
        return single_line;
    }

    void set_word_wrap(bool new_value);
    bool get_word_wrap() const;

    void set_vertical_alignment(Alignment alignment);

    void set_font_size(uint32_t new_font_size);
    uint32_t get_font_size() const;

    void set_font(const std::shared_ptr<Font> &new_font);

    void set_line_spacing(float spacing);
    float get_line_spacing() const;

    void set_padding(float padding);

    void set_caret_index(uint32_t index);
    uint32_t get_caret_index() const {
        return current_caret_index;
    }

    void get_caret_line_column(uint32_t &out_line, uint32_t &out_column) const;

    RectF get_caret_rect() const;

    /// Signals.
    Signal<> on_text_changed;
    Signal<const std::string &> on_text_submitted;
    Signal<RectF> on_caret_moved;

protected:
    void on_focus_gained() override;

public:
    std::optional<StyleBox> theme_override_normal;
    std::optional<StyleBox> theme_override_focused;
    std::optional<StyleBox> theme_override_uneditable;
    std::optional<StyleLine> theme_override_caret;
    std::optional<StyleBox> theme_override_selection;

private:
    struct VisualLineInfo {
        uint32_t start_cp = 0;
        uint32_t end_cp = 0;
        int32_t glyph_start = 0;
        int32_t glyph_end = 0; // Excludes trailing '\n' glyph if present
        bool ends_with_newline = false;
        float y_top = 0.0f;
        float line_start_x = 0.0f;
        float line_end_x = 0.0f;
    };

    bool editable = true;
    bool single_line = false;
    bool word_wrap_ = true;
    bool numbers_only = false;

    /// The codepoint which the caret currently targets to. (Codepoint, not glyph!)
    /// 0 means the caret is at the beginning (before the first codepoint if there's any).
    /// codepoints.size() means the caret is at the end (after the last codepoint if there's any).
    uint32_t current_caret_index = 0;
    uint32_t selection_start_index = 0;
    std::optional<float> desired_caret_x_;

    std::shared_ptr<MarginContainer> margin_container;
    std::shared_ptr<Label> label;

    float caret_blink_timer = 0;
    bool caret_moved_pending_ = false;

    void delete_selection();

    /// Build per-line codepoint ranges and layout coordinates from the underlying Label's laid-out lines,
    /// including a virtual trailing empty line when multi-line text ends with '\n'.
    std::vector<VisualLineInfo> build_visual_lines() const;

    /// Return the index in `lines` that owns `caret_index` (distinguishing hard newlines from soft wraps).
    size_t find_line_for_caret(const std::vector<VisualLineInfo> &lines, uint32_t caret_index) const;

    /// Compute the caret's horizontal position on `line` (in Label layout coordinates before alignment_shift).
    float caret_x_on_line(const VisualLineInfo &line, uint32_t caret_index) const;

    /// Find the closest caret codepoint index on `line` for a horizontal coordinate `rel_x`.
    uint32_t caret_index_on_line_at_x(const VisualLineInfo &line, float rel_x) const;

    /// Get the closest codepoint to a mouse click.
    /// We have to pass the cursor position local to the label (the label is a child of a margin container).
    uint32_t calculate_caret_index(Vec2F local_cursor_position_to_label) const;

    Vec2F calculate_caret_position(int32_t caret_index) const;

    SignalConnectionId cursor_entered_conn_id_ = 0;
    SignalConnectionId cursor_exited_conn_id_ = 0;
};

} // namespace vecgui
