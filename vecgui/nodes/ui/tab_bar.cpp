#include "tab_bar.h"

#include "../../resources/default_resource.h"
#include "container/scroll_container.h"

namespace vecgui {

TabBar::TabBar() {
    type = NodeType::TabBar;

    button_scroll_container = std::make_shared<ScrollContainer>();
    button_scroll_container->enable_vscroll(false);
    add_embedded_child(button_scroll_container);

    button_container = std::make_shared<HBoxContainer>();
    button_scroll_container->add_child(button_container);

    tab_button_group = std::make_shared<ToggleButtonGroup>();
}

void TabBar::update(double dt) {
    NodeUi::update(dt);

    if (tabs_dirty) {
        reload_tab_buttons();
        tabs_dirty = false;
    }

    if (current_tab_changed && current_tab.has_value() && *current_tab < tab_buttons.size()) {
        tab_buttons[*current_tab]->set_toggled(true);
        current_tab_changed = false;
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
    auto global_pos = get_global_position();
    auto default_theme = context->default_resource->get_default_theme();

    auto theme_tab_bg = theme_override_tab_bg.value_or(default_theme->tab_container.styles["tab_background"]);

    vs->draw_style_box(theme_tab_bg, global_pos, size);

    for (const auto &btn : tab_buttons) {
        btn->theme_override_normal = default_theme->tab_container.styles["tab_button_normal"];
        btn->theme_override_hovered = btn->theme_override_normal;
        btn->theme_override_pressed = default_theme->tab_container.styles["tab_button_pressed"];
    }
}

uint32_t TabBar::add_tab(const std::string &title) {
    tab_titles.push_back(title.empty() ? "TAB" : title);
    tab_disabled_states.push_back(false);
    tabs_dirty = true;
    if (!current_tab.has_value()) {
        set_current_tab(0);
    }
    return static_cast<uint32_t>(tab_titles.size() - 1);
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
        tabs_dirty = true;
        if (current_tab.has_value()) {
            if (current_tab.value() == index) {
                if (tab_titles.empty()) {
                    current_tab.reset();
                } else if (index >= tab_titles.size()) {
                    set_current_tab(static_cast<uint32_t>(tab_titles.size() - 1));
                } else {
                    set_current_tab(index);
                }
            } else if (current_tab.value() > index) {
                set_current_tab(current_tab.value() - 1);
            }
        }
    }
}

void TabBar::clear_tabs() {
    tab_titles.clear();
    tab_disabled_states.clear();
    current_tab.reset();
    tabs_dirty = true;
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
    current_tab_changed = true;
    if (changed) {
        emit_tab_changed();
    }
}

void TabBar::emit_tab_changed() {
    if (!current_tab.has_value()) {
        return;
    }
    uint32_t idx = current_tab.value();
    for (auto &cb : tab_changed_callbacks) {
        try {
            uint32_t val = idx;
            cb.operator()<uint32_t>(std::move(val));
        } catch (const std::bad_any_cast &) {
            try {
                int val = static_cast<int>(idx);
                cb.operator()<int>(std::move(val));
            } catch (const std::bad_any_cast &) {
                try {
                    cb.operator()();
                } catch (const std::bad_any_cast &) {
                }
            }
        }
    }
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

void TabBar::reload_tab_buttons() {
    button_container->remove_all_children();
    tab_buttons.clear();
    tab_button_group->clear_buttons();

    for (size_t idx = 0; idx < tab_titles.size(); idx++) {
        auto button = std::make_shared<Button>();
        button->set_pressed_style_to_toggled(true);
        if (tab_button_min_width.has_value()) {
            button->set_custom_minimum_size({tab_button_min_width.value(), 0});
        }
        button->set_text(tab_titles[idx]);
        if (idx < tab_disabled_states.size()) {
            button->set_disabled(tab_disabled_states[idx]);
        }

        button_container->add_child(button);
        tab_buttons.push_back(button);
        tab_button_group->add_button(button);

        auto callback = [this, idx](const bool toggled) {
            if (toggled) {
                set_current_tab(static_cast<uint32_t>(idx));
            }
        };
        button->connect_signal("toggled", callback);
        button->set_toggle_mode(true);
    }

    if (!current_tab.has_value() && !tab_titles.empty()) {
        set_current_tab(0);
    } else if (current_tab.has_value() && *current_tab < tab_buttons.size()) {
        tab_buttons[*current_tab]->set_toggled(true);
    }

    button_container->flush_pending_children();
}

void TabBar::connect_signal(const std::string &signal, const AnyCallable<void> &callback) {
    NodeUi::connect_signal(signal, callback);
    if (signal == "tab_changed") {
        tab_changed_callbacks.push_back(callback);
    }
}

} // namespace vecgui
