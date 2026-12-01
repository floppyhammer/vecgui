#pragma once

#include "../common/signal.h"
#include "input_server.h"

namespace vecgui {

class NodeUi;
class SceneTree;

/// Manages global UI focus exclusivity and keyboard focus chain navigation (Tab / Shift+Tab / Escape).
class FocusManager {
public:
    FocusManager() = default;

    /// Give focus to `node`, automatically releasing focus from any previously focused node.
    bool grab_focus(NodeUi *node);

    /// Release focus if `node` currently holds it.
    void release_focus(NodeUi *node);

    /// Release focus unconditionally from whichever node currently holds it.
    void clear_focus();

    /// Called when a NodeUi is detached from the tree or being destroyed.
    void notify_node_detaching(NodeUi *node, bool emit_signal = true);

    NodeUi *get_focused_node() const {
        return focused_node_;
    }

    /// Ensure the currently focused node is still valid, visible, and focusable.
    void validate_focus();

    /// Track whether any focusable widget claimed focus during a pointer press event.
    void begin_pointer_press();
    void end_pointer_press(uint8_t window_index);

    /// Cycle focus forward (Tab) or backward (Shift+Tab) across eligible controls in `tree`.
    NodeUi *focus_next(const SceneTree *tree, uint8_t window_index = 0);
    NodeUi *focus_prev(const SceneTree *tree, uint8_t window_index = 0);

    /// Process unconsumed global navigation keys (Tab / Shift+Tab / Escape).
    void handle_unhandled_input(const SceneTree *tree, const InputServer *input_server, InputEvent &event);

    Signal<NodeUi *> on_focus_changed;

private:
    NodeUi *cycle_focus(const SceneTree *tree, uint8_t window_index, int direction);

    NodeUi *focused_node_ = nullptr;
    bool focus_grabbed_in_press_ = false;
};

} // namespace vecgui
