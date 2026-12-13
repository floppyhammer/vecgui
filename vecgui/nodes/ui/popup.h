#pragma once

#include "node_ui.h"

namespace vecgui {

class Popup : public NodeUi {
public:
    Popup();
    ~Popup() override = default;

    bool is_top_level_overlay() const override {
        return true;
    }

    void input(InputEvent &event) override;

    void set_visibility(bool visible) override;

    void popup();

    void set_exclusive(bool exclusive);

    bool is_exclusive() const;

    /// Signals.
    Signal<> on_popup_hide;

protected:
    virtual void when_popup_hide();

    bool exclusive_ = false;
};

} // namespace vecgui
