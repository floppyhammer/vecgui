#pragma once

#include <memory>
#include <optional>

#include "container.h"
#include "../tab_bar.h"

namespace vecgui {

class TabContainer : public Container {
public:
    TabContainer();

    void update(double dt) override;
    void adjust_layout() override;
    void calc_minimum_size() override;
    void draw() override;

    void add_child(const std::shared_ptr<Node> &new_child) override;
    void add_child_at_index(const std::shared_ptr<Node> &new_child, uint32_t index) override;

    std::shared_ptr<TabBar> get_tab_bar() const;

    std::optional<uint32_t> get_current_tab() const;
    void set_current_tab(uint32_t index);

    void set_tab_disabled(bool disabled);
    void set_tab_height(float height);
    void set_tab_width(float width);

    void set_tab_alignment(TabAlignment alignment);
    TabAlignment get_tab_alignment() const;

    std::optional<StyleBox> theme_override_tab_bg;
    std::optional<StyleBox> theme_override_bg;

protected:
    void sync_tabs_from_children();

    std::shared_ptr<TabBar> tab_bar;

    // Sync tabs
    bool sync_dirty = false;
};

} // namespace vecgui
