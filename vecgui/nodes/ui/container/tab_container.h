#pragma once

#include <memory>
#include <optional>

#include "container.h"
#include "../tab_bar.h"

namespace vecgui {

class TabContainer : public Container {
public:
    TabContainer();
    ~TabContainer() override;

    void adjust_layout() override;
    void calc_minimum_size() override;
    void draw() override;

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
    void on_children_changed() override;
    void sync_tabs_from_children();

    std::shared_ptr<TabBar> tab_bar;
    SignalConnectionId tab_bar_changed_conn_id_ = 0;
};

} // namespace vecgui
