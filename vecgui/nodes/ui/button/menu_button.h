#pragma once

#include "button.h"

namespace vecgui {

class PopupMenu;

class MenuButton : public Button {
public:
    MenuButton();
    ~MenuButton() override;

    std::weak_ptr<PopupMenu> get_popup_menu() const;

    void cancel_input_state() override;

    /// Signals.
    Signal<> on_about_to_popup;

protected:
    std::shared_ptr<PopupMenu> menu;

    SignalConnectionId triggered_conn_id_ = 0;
};

} // namespace vecgui
