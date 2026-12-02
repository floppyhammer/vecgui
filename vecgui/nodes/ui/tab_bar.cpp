#include "tab_bar.h"

#include <cmath>

#include "../../resources/default_resource.h"
#include "container/scroll_container.h"

namespace vecgui {

TabBar::TabBar() {
    type = NodeType::TabBar;

    button_scroll_container = std::make_shared<ScrollContainer>();
    button_scroll_container->enable_vscroll(false);
    add_embedded_child(button_scroll_container);

    button_container = std::make_shared<HBoxContainer>();
    button_container->set_separation(0);
    button_scroll_container->add_child(button_container);

    tab_button_group = std::make_shared<ToggleButtonGroup>();
}

TabBar::~TabBar() {
    for (size_t i = 0; i < tab_buttons.size() && i < tab_button_conn_ids_.size(); ++i) {
        if (tab_buttons[i]) {
            tab_buttons[i]->on_toggled.disconnect(tab_button_conn_ids_[i]);
        }
    }
    tab_button_conn_ids_.clear();
}

void TabBar::after_update(double dt) {
    NodeUi::after_update(dt);

    if (current_tab.has_value() && *current_tab < tab_buttons.size()) {
        const auto &target_btn = tab_buttons[*current_tab];
        float target_x = target_btn->get_position().x;
        float target_w = target_btn->get_size().x;

        if (!indicator_initialized) {
            // Instantly snap to target position on first entry or tab sync
            // without animation, avoiding first-frame position flashes.
            indicator_x = target_x;
            indicator_w = target_w;
            indicator_initialized = true;
        } else {
            // Smoothly interpolate (slide) towards the target position
            // when switching between tabs.
            float t = 1.0f - std::exp(-indicator_animation_speed * static_cast<float>(dt));
            indicator_x += (target_x - indicator_x) * t;
            indicator_w += (target_w - indicator_w) * t;
        }
    } else {
        indicator_initialized = false;
    }
}

void TabBar::calc_minimum_size() {
    Vec2F min_size = button_container->get_effective_minimum_size();
    if (custom_tab_height.has_value()) {
        min_size.y = std::max(min_size.y, custom_tab_height.value());
    }
    calculated_minimum_size = min_size;
}

void TabBar::adjust_layout() {
    size = get_effective_minimum_size().max(size);

    button_scroll_container->set_position({0, 0});
    button_scroll_container->set_size({size.x, size.y});

    float button_container_width = std::max(button_container->get_effective_minimum_size().x, size.x);
    button_container->set_size({button_container_width, size.y});
}

void TabBar::draw() {
    NodeUi::draw();

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vs = context->vector_server;
    auto default_theme = context->default_resource->get_default_theme();

    auto theme_tab_bg = theme_override_tab_bg.value_or(default_theme->tab_container.styles["tab_background"]);

    vs->draw_style_box(theme_tab_bg, get_global_transform(), size, get_global_opacity());

    for (const auto &btn : tab_buttons) {
        btn->theme_override_normal = default_theme->tab_container.styles["tab_button_normal"];
        btn->theme_override_hovered = btn->theme_override_normal;
        btn->theme_override_pressed = default_theme->tab_container.styles["tab_button_pressed"];
    }
}

void TabBar::post_draw_children() {
    NodeUi::post_draw_children();
    draw_indicator();
}

void TabBar::draw_indicator() {
    if (!current_tab.has_value() || tab_buttons.empty() || !indicator_initialized) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vs = context->vector_server;
    auto default_theme = context->default_resource->get_default_theme();

    ColorU color = theme_override_indicator_color.value_or(default_theme->accent_color);

    float hscroll = button_scroll_container ? button_scroll_container->get_hscroll() : 0.0f;
    float container_height = size.y;

    float y = indicator_on_top ? 0.0f : (container_height - indicator_height);
    Vec2F pos = Vec2F(indicator_x - hscroll, y);
    Vec2F line_size = Vec2F(indicator_w, indicator_height);

    if (line_size.x <= 0 || line_size.y <= 0) {
        return;
    }

    StyleBox style;
    style.bg_color = color;
    style.corner_radius = 0;

    vs->draw_style_box(style, get_global_transform() * Transform2::from_translation(pos), line_size, get_global_opacity());
}

uint32_t TabBar::add_tab(const std::string &title) {
    std::string resolved_title = title.empty() ? "TAB" : title;
    tab_titles.push_back(resolved_title);
    tab_disabled_states.push_back(false);
    create_tab_button(resolved_title, false);
    const uint32_t new_index = static_cast<uint32_t>(tab_titles.size() - 1);
    if (!current_tab.has_value()) {
        set_current_tab(0);
    }
    queue_relayout();
    return new_index;
}

void TabBar::set_tab_title(uint32_t index, const std::string &title) {
    if (index < tab_titles.size()) {
        tab_titles[index] = title;
        if (index < tab_buttons.size()) {
            tab_buttons[index]->set_text(title);
        }
    }
}

std::string TabBar::get_tab_title(uint32_t index) const {
    if (index < tab_titles.size()) {
        return tab_titles[index];
    }
    return "";
}

void TabBar::remove_tab(uint32_t index) {
    if (index < tab_titles.size()) {
        tab_titles.erase(tab_titles.begin() + index);
        tab_disabled_states.erase(tab_disabled_states.begin() + index);
        if (index < tab_buttons.size()) {
            if (index < tab_button_conn_ids_.size()) {
                if (tab_buttons[index]) {
                    tab_buttons[index]->on_toggled.disconnect(tab_button_conn_ids_[index]);
                }
                tab_button_conn_ids_.erase(tab_button_conn_ids_.begin() + index);
            }
            tab_button_group->remove_button(tab_buttons[index].get());
            tab_buttons.erase(tab_buttons.begin() + index);
            button_container->remove_child(index);
        }
        if (current_tab.has_value()) {
            if (current_tab.value() == index) {
                if (tab_titles.empty()) {
                    current_tab.reset();
                    indicator_initialized = false;
                } else if (index >= tab_titles.size()) {
                    set_current_tab(static_cast<uint32_t>(tab_titles.size() - 1));
                } else {
                    set_current_tab(index);
                }
            } else if (current_tab.value() > index) {
                set_current_tab(current_tab.value() - 1);
            }
        }
        queue_relayout();
    }
}

void TabBar::clear_tabs() {
    for (size_t i = 0; i < tab_buttons.size() && i < tab_button_conn_ids_.size(); ++i) {
        if (tab_buttons[i]) {
            tab_buttons[i]->on_toggled.disconnect(tab_button_conn_ids_[i]);
        }
    }
    tab_button_conn_ids_.clear();
    tab_titles.clear();
    tab_disabled_states.clear();
    button_container->remove_all_children();
    tab_buttons.clear();
    tab_button_group->clear_buttons();
    current_tab.reset();
    indicator_initialized = false;
    queue_relayout();
}

size_t TabBar::get_tab_count() const {
    return tab_titles.size();
}

std::optional<uint32_t> TabBar::get_current_tab() const {
    return current_tab;
}

void TabBar::set_current_tab(uint32_t index) {
    if (index >= tab_titles.size() && !tab_titles.empty()) {
        index = static_cast<uint32_t>(tab_titles.size() - 1);
    }
    bool changed = (current_tab != index);
    current_tab = index;
    if (index < tab_buttons.size()) {
        for (size_t i = 0; i < tab_buttons.size(); ++i) {
            tab_buttons[i]->set_toggled_no_signal(i == index);
        }
    }
    if (changed) {
        emit_tab_changed();
    }
}

void TabBar::emit_tab_changed() {
    if (!current_tab.has_value()) {
        return;
    }
    on_tab_changed.emit(current_tab.value());
}

void TabBar::set_tab_disabled(uint32_t index, bool disabled) {
    if (index < tab_disabled_states.size()) {
        tab_disabled_states[index] = disabled;
        if (index < tab_buttons.size()) {
            tab_buttons[index]->set_disabled(disabled);
        }
    }
}

void TabBar::set_all_tabs_disabled(bool disabled) {
    for (size_t i = 0; i < tab_disabled_states.size(); ++i) {
        tab_disabled_states[i] = disabled;
    }
    for (auto &btn : tab_buttons) {
        btn->set_disabled(disabled);
    }
}

void TabBar::set_tab_height(float height) {
    custom_tab_height = height;
    button_container->set_custom_minimum_size({0, height});
    queue_relayout();
}

void TabBar::set_tab_width(float width) {
    if (width <= 0) {
        return;
    }
    tab_button_min_width = width;
    for (auto &btn : tab_buttons) {
        btn->set_custom_minimum_size({width, 0});
    }
}

void TabBar::set_tab_alignment(TabAlignment alignment) {
    if (tab_alignment == alignment) {
        return;
    }
    tab_alignment = alignment;
    switch (tab_alignment) {
        case TabAlignment::Left:
            button_container->set_alignment(BoxContainerAlignment::Begin);
            break;
        case TabAlignment::Center:
            button_container->set_alignment(BoxContainerAlignment::Center);
            break;
        case TabAlignment::Right:
            button_container->set_alignment(BoxContainerAlignment::End);
            break;
    }
    queue_relayout();
}

TabAlignment TabBar::get_tab_alignment() const {
    return tab_alignment;
}

void TabBar::set_indicator_height(float height) {
    indicator_height = height;
}

float TabBar::get_indicator_height() const {
    return indicator_height;
}

void TabBar::set_indicator_animation_speed(float speed) {
    indicator_animation_speed = speed;
}

float TabBar::get_indicator_animation_speed() const {
    return indicator_animation_speed;
}

void TabBar::set_indicator_on_top(bool on_top) {
    indicator_on_top = on_top;
}

bool TabBar::is_indicator_on_top() const {
    return indicator_on_top;
}

void TabBar::create_tab_button(const std::string &title, bool disabled) {
    auto button = std::make_shared<Button>();
    button->set_pressed_style_to_toggled(true);
    if (tab_button_min_width.has_value()) {
        button->set_custom_minimum_size({tab_button_min_width.value(), 0});
    }
    button->set_text(title);
    button->set_disabled(disabled);
    button->set_toggle_mode(true);

    const size_t new_index = tab_buttons.size();
    std::weak_ptr<Button> weak_button = button;
    tab_button_conn_ids_.push_back(button->on_toggled.connect([this, weak_button](const bool toggled) {
        if (!toggled) {
            return;
        }
        auto target_button = weak_button.lock();
        if (!target_button) {
            return;
        }
        for (size_t i = 0; i < tab_buttons.size(); ++i) {
            if (tab_buttons[i] == target_button) {
                set_current_tab(static_cast<uint32_t>(i));
                break;
            }
        }
    }));

    button_container->add_child(button);
    tab_buttons.push_back(button);
    tab_button_group->add_button(button);

    if (current_tab.has_value() && *current_tab == new_index) {
        button->set_toggled_no_signal(true);
    }
}

} // namespace vecgui
