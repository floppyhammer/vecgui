#pragma once

#include <memory>
#include <optional>
#include <string>

#include "../../common/geometry.h"
#include "../../resources/style_box.h"
#include "../timer.h"
#include "container/margin_container.h"
#include "label.h"
#include "node_ui.h"

namespace vecgui {

class Tooltip : public NodeUi {
public:
    Tooltip();
    ~Tooltip() override;

    bool is_top_level_overlay() const override {
        return true;
    }

    void update(double dt) override;

    void draw() override;

    void calc_minimum_size() override;

    void adjust_layout() override;

    void set_text(const std::string &text);

    std::string get_text() const;

    void set_delay(float delay_seconds);

    float get_delay() const;

    void set_max_width(float max_width);

    float get_max_width() const;

    void set_cursor_offset(Vec2F offset);

    Vec2F get_cursor_offset() const;

    /// Schedule a tooltip for the given target node after `delay_` seconds.
    void schedule_tooltip(const std::weak_ptr<NodeUi> &target, const std::string &text, Vec2F cursor_pos);

    /// Show the tooltip immediately at the given cursor position.
    void show_tooltip(const std::string &text, Vec2F anchor_cursor_pos);

    /// Hide the tooltip and cancel any pending timer.
    void hide_tooltip();

    std::optional<StyleBox> theme_override_bg;
    std::optional<ColorU> theme_override_text_color;
    std::optional<uint32_t> theme_override_font_size;

private:
    bool is_target_valid() const;

    std::shared_ptr<MarginContainer> margin_container_;
    std::shared_ptr<Label> label_;
    std::shared_ptr<Timer> delay_timer_;
    SignalConnectionId timer_conn_id_ = 0;

    std::weak_ptr<NodeUi> target_node_;
    std::string pending_text_;
    Vec2F anchor_cursor_pos_{};
    Vec2F cursor_offset_{12.0f, 18.0f};

    float delay_ = 0.5f;
    float max_width_ = 360.0f;
    bool wrapped_layout_ = false;
};

} // namespace vecgui
