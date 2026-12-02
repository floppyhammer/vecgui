#include "tab_container.h"

#include "../../../resources/default_resource.h"

namespace vecgui {

TabContainer::TabContainer() {
    type = NodeType::TabContainer;

    tab_bar = std::make_shared<TabBar>();
    add_embedded_child(tab_bar);

    tab_bar->on_tab_changed.connect([this](uint32_t index) {
        queue_relayout();
    });
}

std::shared_ptr<TabBar> TabContainer::get_tab_bar() const {
    return tab_bar;
}

void TabContainer::adjust_layout() {
    size = get_effective_minimum_size().max(size);

    auto tab_bar_height = tab_bar->get_effective_minimum_size().y;

    tab_bar->set_position({0, 0});
    tab_bar->set_size({size.x, tab_bar_height});

    auto current_tab = get_current_tab();

    for (int i = 0; i < (int)children.size(); i++) {
        if (!children[i]->is_ui_node()) {
            continue;
        }

        // Set visibility only when state changes to avoid relayout loops.
        bool should_be_visible = (current_tab.has_value() && (uint32_t)i == current_tab.value());
        if (children[i]->get_visibility() != should_be_visible) {
            children[i]->set_visibility(should_be_visible);
        }

        auto ui_child = dynamic_cast<NodeUi *>(children[i].get());
        ui_child->set_position({0, tab_bar_height});
        ui_child->set_size({size.x, size.y - tab_bar_height});
    }
}

void TabContainer::update(double dt) {
    Container::update(dt);

    if (sync_dirty || children.size() != tab_bar->get_tab_count()) {
        sync_tabs_from_children();
        sync_dirty = false;
    }

    if (theme_override_tab_bg.has_value()) {
        tab_bar->theme_override_tab_bg = theme_override_tab_bg;
    }
}

void TabContainer::calc_minimum_size() {
    Vec2F min_size;

    // Find the largest child size.
    for (auto &child : children) {
        if (!child->is_ui_node()) {
            continue;
        }

        auto cast_child = dynamic_cast<NodeUi *>(child.get());
        auto child_min_size = cast_child->get_effective_minimum_size();

        min_size = min_size.max(child_min_size);
    }

    auto tab_bar_height = tab_bar->get_effective_minimum_size().y;
    min_size.y += tab_bar_height;

    calculated_minimum_size = min_size;
}

std::optional<uint32_t> TabContainer::get_current_tab() const {
    return tab_bar->get_current_tab();
}

void TabContainer::set_current_tab(uint32_t index) {
    tab_bar->set_current_tab(index);
    queue_relayout();
}

void TabContainer::draw() {
    Container::draw();

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vs = context->vector_server;
    auto global_transform = get_global_transform();
    auto tab_bar_height = tab_bar->get_effective_minimum_size().y;
    auto default_theme = context->default_resource->get_default_theme();

    auto theme_bg = theme_override_bg.value_or(default_theme->tab_container.styles["background"]);

    vs->draw_style_box(theme_bg,
                       global_transform * Transform2::from_translation({0, tab_bar_height}),
                       size - Vec2F{0, tab_bar_height});
}

void TabContainer::add_child(const std::shared_ptr<Node> &new_child) {
    Container::add_child(new_child);
    sync_dirty = true;
}

void TabContainer::add_child_at_index(const std::shared_ptr<Node> &new_child, uint32_t index) {
    Container::add_child_at_index(new_child, index);
    sync_dirty = true;
}

void TabContainer::sync_tabs_from_children() {
    auto old_tab = get_current_tab();
    tab_bar->clear_tabs();

    for (const auto &child : children) {
        if (!child->is_ui_node()) continue;
        std::string title = child->name.empty() ? "TAB" : child->name;
        tab_bar->add_tab(title);
    }

    if (old_tab.has_value() && old_tab.value() < tab_bar->get_tab_count()) {
        tab_bar->set_current_tab(old_tab.value());
    } else if (tab_bar->get_tab_count() > 0) {
        tab_bar->set_current_tab(0);
    }
}

void TabContainer::set_tab_disabled(bool disabled) {
    tab_bar->set_all_tabs_disabled(disabled);
}

void TabContainer::set_tab_height(float height) {
    tab_bar->set_tab_height(height);
}

void TabContainer::set_tab_width(float width) {
    tab_bar->set_tab_width(width);
}

void TabContainer::set_tab_alignment(TabAlignment alignment) {
    tab_bar->set_tab_alignment(alignment);
}

TabAlignment TabContainer::get_tab_alignment() const {
    return tab_bar->get_tab_alignment();
}

} // namespace vecgui
