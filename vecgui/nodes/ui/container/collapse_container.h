#pragma once

#include <optional>

#include "../../../resources/style_box.h"
#include "../button/button.h"
#include "../label.h"
#include "box_container.h"

namespace vecgui {

enum class CollapseButtonType {
    Default,
    Check,
};

class CollapseContainer : public Container {
public:
    CollapseContainer(CollapseButtonType button_type);
    ~CollapseContainer() override;

    void draw() override;

    void calc_minimum_size() override;

    void set_title(std::string title);

    void adjust_layout() override;

    void set_highlight_color(ColorU color);

    void set_collapse(bool collapse);

    bool get_collapse() const;

    /// Signals.
    Signal<bool> on_collapsed;

    std::optional<StyleBox> theme_override_title_bar_;
    std::optional<StyleBox> theme_override_bg_;

protected:
    void on_ready() override;
    void on_children_changed() override;

private:
    void when_collapsed(bool collapsed);

    CollapseButtonType button_type_;
    std::string title_ = "Collapsing Container";

    bool collapsed_ = false;

    std::shared_ptr<Button> collapse_button_;
    SignalConnectionId collapse_button_conn_id_ = 0;

    float title_bar_height_ = 32;
    float margin_ = 8;

    Vec2F size_before_collapse_;

    std::optional<ColorU> highlight_color_;
};

} // namespace vecgui
