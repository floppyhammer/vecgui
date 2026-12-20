#pragma once

#include <functional>
#include <optional>

#include "../../../resources/style_box.h"
#include "../container/box_container.h"
#include "../container/margin_container.h"
#include "../label.h"
#include "../node_ui.h"
#include "../texture_rect.h"

namespace vecgui {

class ToggleButtonGroup;

class Button : public NodeUi {
    friend class ToggleButtonGroup;

public:
    Button();
    ~Button() override;

    void input(InputEvent &event) override;

    void draw() override;

    void calc_minimum_size() override;

    void set_text(const std::string &text);

    std::string get_text() const;

    void set_horizontal_alignment(Alignment alignment);

    void set_icon_normal(const std::shared_ptr<Image> &icon);

    void set_icon_pressed(const std::shared_ptr<Image> &icon);

    /// If to disable all styles.
    void set_flat(bool flat) {
        flat_ = flat;
    }

    /// The icon will expand until it's height matches that of the button.
    void set_icon_expand(bool enable);

    void set_toggle_mode(bool enable);

    void set_toggled(bool p_toggled);

    bool get_toggled() const {
        return toggled;
    }

    void trigger();

    /// Manual setting, no signal.
    void set_toggled_no_signal(bool new_toggled) {
        if (!toggle_mode) {
            return;
        }

        toggled = new_toggled;
    }

    void set_disabled(bool disabled);

    bool is_disabled() const {
        return disabled_;
    }

    bool can_grab_focus() const override;

    void set_pressed_style_to_toggled(bool value) {
        use_pressed_style_box_for_toggled = value;
    }

    enum class IconTintMode {
        None,
        FollowText,
        FollowAccent,
        Custom,
    };

    void set_icon_tint_mode(IconTintMode mode) {
        icon_tint_mode_ = mode;
    }

    IconTintMode get_icon_tint_mode() const {
        return icon_tint_mode_;
    }

    void set_icon_tint(std::optional<ColorU> tint) {
        icon_tint_ = tint;
        icon_tint_mode_ = tint.has_value() ? IconTintMode::Custom : IconTintMode::None;
    }

    ToggleButtonGroup *group = nullptr;

    /// Signals.
    Signal<> on_hovered;     // Cursor entered
    Signal<> on_pressed;     // Button is down
    Signal<> on_released;    // Button is up
    Signal<> on_triggered;   // Button pressed then released
    Signal<bool> on_toggled; // For toggle mode only

    // Style overrides.
    std::optional<StyleBox> theme_override_normal;
    std::optional<StyleBox> theme_override_hovered;
    std::optional<StyleBox> theme_override_pressed;
    std::optional<StyleBox> theme_override_focused;
    std::optional<StyleBox> theme_override_disabled;

public:
    void cancel_input_state() override;

protected:
    void on_focus_lost() override;

    bool pressed = false;
    bool pressed_by_mouse_ = false;
    bool pressed_by_key_ = false;
    std::optional<Vec2F> pressed_position;
    Vec2F pressed_local_position_{};
    bool hovered = false;

    bool toggle_mode = false;
    bool toggled = false;
    bool use_pressed_style_box_for_toggled = false;

    bool icon_expand_ = false;

    bool flat_ = false;

    bool disabled_ = false;

    /// Embed children: Button<HBoxContainer<TextureRect, Label>>
    std::shared_ptr<MarginContainer> margin_container;
    std::shared_ptr<HBoxContainer> hbox_container;
    std::shared_ptr<TextureRect> icon_rect;
    std::shared_ptr<Label> label;

    std::shared_ptr<Image> icon_normal_;
    std::shared_ptr<Image> icon_pressed_;
    std::optional<ColorU> icon_tint_;
    IconTintMode icon_tint_mode_ = IconTintMode::None;

    void notify_pressed();

    void notify_released();

    void notify_triggered();

    void notify_toggled(bool toggled);

    void on_ready() override;

    SignalConnectionId cursor_entered_conn_id_ = 0;
    SignalConnectionId cursor_exited_conn_id_ = 0;
};

class ToggleButtonGroup {
public:
    void add_button(const std::weak_ptr<Button> &new_button);

    void remove_button(const Button *button);

    void clear_buttons();

    void notify_toggled(const Button *toggled_button);

    std::vector<std::weak_ptr<Button>> buttons;

    bool multi_selection = false;
    uint32_t max_selection = 0;
};

} // namespace vecgui
