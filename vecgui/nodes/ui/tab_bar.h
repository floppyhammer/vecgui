#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "button/button.h"
#include "node_ui.h"
#include "container/box_container.h"

namespace vecgui {

class ScrollContainer;

enum class TabAlignment {
    Left,
    Center,
    Right,
    Begin = Left,
    End = Right,
};

class TabBar : public NodeUi {
public:
    TabBar();

    void update(double dt) override;
    void after_update(double dt) override;
    void adjust_layout() override;
    void calc_minimum_size() override;
    void draw() override;
    void post_draw_children() override;

    uint32_t add_tab(const std::string &title = "");
    void set_tab_title(uint32_t index, const std::string &title);
    std::string get_tab_title(uint32_t index) const;
    void remove_tab(uint32_t index);
    void clear_tabs();
    size_t get_tab_count() const;

    std::optional<uint32_t> get_current_tab() const;
    void set_current_tab(uint32_t index);

    void set_tab_disabled(uint32_t index, bool disabled);
    void set_all_tabs_disabled(bool disabled);

    void set_tab_height(float height);
    void set_tab_width(float width);

    void set_tab_alignment(TabAlignment alignment);
    TabAlignment get_tab_alignment() const;

    void set_indicator_height(float height);
    float get_indicator_height() const;

    void set_indicator_animation_speed(float speed);
    float get_indicator_animation_speed() const;

    void set_indicator_on_top(bool on_top);
    bool is_indicator_on_top() const;

    void connect_signal(const std::string &signal, const AnyCallable<void> &callback) override;

    std::optional<StyleBox> theme_override_tab_bg;
    std::optional<ColorU> theme_override_indicator_color;

protected:
    void reload_tab_buttons();
    void emit_tab_changed();
    void draw_indicator();

    bool tabs_dirty = true;
    std::vector<std::string> tab_titles;
    std::vector<bool> tab_disabled_states;

    std::optional<uint32_t> current_tab;
    bool current_tab_changed = false;

    TabAlignment tab_alignment = TabAlignment::Left;

    std::shared_ptr<HBoxContainer> button_container;
    std::shared_ptr<ScrollContainer> button_scroll_container;
    std::optional<float> tab_button_min_width;
    std::optional<float> custom_tab_height;

    std::shared_ptr<ToggleButtonGroup> tab_button_group;
    std::vector<std::shared_ptr<Button>> tab_buttons;

    std::vector<AnyCallable<void>> tab_changed_callbacks;

    float indicator_x = 0.0f;
    float indicator_w = 0.0f;
    bool indicator_initialized = false;
    float indicator_height = 4.0f;
    float indicator_animation_speed = 16.0f;
    bool indicator_on_top = true;
};

} // namespace vecgui
