#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "../../common/geometry.h"
#include "../../resources/style_box.h"
#include "label.h"

namespace vecgui {

/**
 * Single-line text input field with placeholder, secret masking, and horizontal scrolling.
 */
class LineEdit : public NodeUi {
public:
    LineEdit();
    ~LineEdit() override;

    void set_text(std::string new_text);
    const std::string &get_text() const {
        return text_;
    }

    void set_placeholder_text(std::string placeholder);
    const std::string &get_placeholder_text() const {
        return placeholder_text_;
    }

    void set_secret(bool enabled);
    bool is_secret() const {
        return secret_;
    }

    void set_secret_character(std::string ch);
    const std::string &get_secret_character() const {
        return secret_character_;
    }

    void set_editable(bool new_value);
    bool is_editable() const {
        return editable_;
    }

    void set_numbers_only(bool new_value);
    bool is_numbers_only() const {
        return numbers_only_;
    }

    void set_max_length(uint32_t max_length);
    uint32_t get_max_length() const {
        return max_length_;
    }

    void set_horizontal_alignment(Alignment alignment);
    Alignment get_horizontal_alignment() const {
        return horizontal_alignment_;
    }

    void set_font_size(uint32_t new_font_size);
    uint32_t get_font_size() const;

    void set_font(const std::shared_ptr<Font> &new_font);

    void set_padding(float padding);
    float get_padding() const {
        return padding_;
    }

    void set_caret_index(uint32_t index);
    uint32_t get_caret_index() const {
        return current_caret_index_;
    }

    void select_all();
    void clear_selection();

    RectF get_caret_rect() const;
    float get_scroll_offset_x() const {
        return scroll_offset_x_;
    }

    void input(InputEvent &event) override;
    void update(double dt) override;
    void after_update(double dt) override;
    void draw() override;
    void pre_draw_children() override;
    void post_draw_children() override;
    void calc_minimum_size() override;
    void adjust_layout() override;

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
    std::optional<ColorU> theme_override_placeholder_color;

private:
    std::string text_;
    std::u32string text_u32_;
    std::string placeholder_text_;
    std::string secret_character_ = "*";

    bool editable_ = true;
    bool secret_ = false;
    bool numbers_only_ = false;
    uint32_t max_length_ = 0;
    Alignment horizontal_alignment_ = Alignment::Begin;
    float padding_ = 4.0f;

    uint32_t current_caret_index_ = 0;
    uint32_t selection_start_index_ = 0;
    float scroll_offset_x_ = 0.0f;
    float caret_blink_timer_ = 0.0f;
    bool caret_moved_pending_ = false;
    bool scroll_update_pending_ = false;
    bool clip_pushed_ = false;

    std::shared_ptr<Label> label_;

    SignalConnectionId cursor_entered_conn_id_ = 0;
    SignalConnectionId cursor_exited_conn_id_ = 0;

    std::string filter_text(const std::string &src) const;
    void sync_display_label();
    void delete_selection();
    void ensure_caret_visible();

    float line_start_x() const;
    float line_end_x() const;
    float caret_x_for_index(uint32_t caret_index) const;
    uint32_t caret_index_at_x(float rel_x) const;
    float caret_top_in_label() const;
};

} // namespace vecgui
