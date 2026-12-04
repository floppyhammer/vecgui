#pragma once

#include <functional>
#include <optional>

#include "../../resources/style_box.h"
#include "container/box_container.h"
#include "container/margin_container.h"
#include "label.h"
#include "node_ui.h"
#include "texture_rect.h"

namespace vecgui {

class Slider : public NodeUi {
public:
    Slider();
    ~Slider() override;

    void ready() override;

    void on_ready() override;

    void input(InputEvent &event) override;

    void cancel_input_state() override;

    void update(double dt) override;

    void draw() override;

    void set_position(Vec2F _position) override;

    void notify_value_changed(float new_value);

    void set_range(float start, float end);

    float get_value() const;

    void set_value(float new_value);

    void set_integer_mode(bool enabled);

    void set_disabled(bool disabled);

    bool is_disabled() const {
        return disabled_;
    }

    bool can_grab_focus() const override;

    /// Signals.
    Signal<float> on_value_changed;

protected:
    bool pressed = false;
    std::optional<Vec2F> pressed_position;
    bool hovered = false;

    bool disabled_ = false;

    float ratio_ = 0.5f;
    float prev_value_ = 0.f;

    float range_start_ = 0;
    float range_end_ = 100;

    bool integer_mode_ = false;

    float grabber_margin_ = 4.f;

    void change_ratio(float new_ratio);

    SignalConnectionId cursor_entered_conn_id_ = 0;
    SignalConnectionId cursor_exited_conn_id_ = 0;
};

} // namespace vecgui
