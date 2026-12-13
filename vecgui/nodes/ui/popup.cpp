#include "popup.h"

namespace vecgui {

Popup::Popup() {
    type = NodeType::Popup;
    visible_ = false;
}

void Popup::input(InputEvent &event) {
    if (!visible_) {
        return;
    }

    bool consume_flag = false;

    if (event.type == InputEventType::MouseButton) {
        const auto &args = event.args.mouse_button;

        // Consume mouse button events while popup is visible so nodes underneath cannot capture them.
        consume_flag = true;

        // Hide popup when clicking outside its rect.
        if (!event.consumed && !exclusive_ && args.pressed && !has_point(args.position)) {
            set_visibility(false);
        }
    } else if (event.type == InputEventType::MouseMotion || event.type == InputEventType::MouseScroll) {
        // Block hover and scroll events from reaching nodes underneath the popup.
        consume_flag = true;
    } else if (event.type == InputEventType::Key && !event.consumed) {
        const auto &key_args = event.args.key;
        if (!exclusive_ && key_args.pressed && key_args.key == KeyCode::Escape) {
            consume_flag = true;
            set_visibility(false);
        }
    }

    NodeUi::input(event);

    if (consume_flag) {
        event.consumed = true;
    }
}

void Popup::set_visibility(bool visible) {
    if (visible_ == visible) {
        return;
    }

    NodeUi::set_visibility(visible);

    if (!visible_) {
        when_popup_hide();
    }
}

void Popup::popup() {
    show();
}

void Popup::set_exclusive(bool exclusive) {
    exclusive_ = exclusive;
}

bool Popup::is_exclusive() const {
    return exclusive_;
}

void Popup::when_popup_hide() {
    on_popup_hide.emit();
}

} // namespace vecgui
