#include "focus_manager.h"

#include <algorithm>
#include <vector>

#include "../nodes/ui/node_ui.h"
#include "../scene_tree.h"

namespace vecgui {

namespace {

bool is_inside_visible_overlay(const Node *node) {
    for (const Node *cur = node; cur != nullptr; cur = cur->get_parent()) {
        if (cur->is_top_level_overlay() && cur->get_global_visibility()) {
            return true;
        }
    }
    return false;
}

} // namespace

bool FocusManager::grab_focus(NodeUi *node) {
    if (node == nullptr || !node->can_grab_focus()) {
        return false;
    }

    focus_grabbed_in_press_ = true;

    if (focused_node_ == node) {
        node->set_focused_internal(this, true, false);
        return true;
    }

    NodeUi *old_focus = focused_node_;
    focused_node_ = nullptr;

    if (old_focus != nullptr) {
        old_focus->set_focused_internal(this, false, true);
    }

    focused_node_ = node;
    focused_node_->set_focused_internal(this, true, true);
    on_focus_changed.emit(focused_node_);
    return true;
}

void FocusManager::release_focus(NodeUi *node) {
    if (node == nullptr) {
        return;
    }

    if (focused_node_ == node) {
        focused_node_ = nullptr;
        node->set_focused_internal(this, false, true);
        on_focus_changed.emit(nullptr);
    } else if (node->has_focus()) {
        node->set_focused_internal(nullptr, false, true);
    }
}

void FocusManager::clear_focus() {
    if (focused_node_ == nullptr) {
        return;
    }

    NodeUi *old_focus = focused_node_;
    focused_node_ = nullptr;
    old_focus->set_focused_internal(this, false, true);
    on_focus_changed.emit(nullptr);
}

void FocusManager::notify_node_detaching(NodeUi *node, bool emit_signal) {
    if (node == nullptr) {
        return;
    }

    if (focused_node_ == node) {
        focused_node_ = nullptr;
        node->set_focused_internal(this, false, emit_signal);
        if (emit_signal) {
            on_focus_changed.emit(nullptr);
        }
    } else if (node->has_focus()) {
        node->set_focused_internal(nullptr, false, emit_signal);
    }
}

void FocusManager::validate_focus() {
    if (focused_node_ != nullptr && !focused_node_->can_grab_focus()) {
        clear_focus();
    }
}

void FocusManager::begin_pointer_press() {
    focus_grabbed_in_press_ = false;
}

void FocusManager::end_pointer_press(uint8_t window_index) {
    if (!focus_grabbed_in_press_ && focused_node_ != nullptr && focused_node_->get_window_index() == window_index) {
        clear_focus();
    }
}

NodeUi *FocusManager::focus_next(const SceneTree *tree, uint8_t window_index) {
    return cycle_focus(tree, window_index, +1);
}

NodeUi *FocusManager::focus_prev(const SceneTree *tree, uint8_t window_index) {
    return cycle_focus(tree, window_index, -1);
}

NodeUi *FocusManager::cycle_focus(const SceneTree *tree, uint8_t window_index, int direction) {
    if (focused_node_ != nullptr && focused_node_->get_window_index() == window_index) {
        NodeUi *explicit_target = (direction >= 0) ? focused_node_->get_focus_next() : focused_node_->get_focus_prev();
        if (explicit_target != nullptr && explicit_target->can_grab_focus()) {
            grab_focus(explicit_target);
            return explicit_target;
        }
    }

    if (tree == nullptr) {
        return nullptr;
    }

    const auto &preorder = tree->get_preorder_nodes();
    std::vector<NodeUi *> candidates;
    std::vector<NodeUi *> overlay_candidates;

    for (Node *node : preorder) {
        if (node == nullptr || node->get_tree() != tree || !node->is_ui_node()) {
            continue;
        }
        if (node->get_window_index() != window_index) {
            continue;
        }

        auto *ui_node = static_cast<NodeUi *>(node);
        if (ui_node->get_focus_mode() != FocusMode::All || !ui_node->can_grab_focus()) {
            continue;
        }

        if (is_inside_visible_overlay(ui_node)) {
            overlay_candidates.push_back(ui_node);
        }
        candidates.push_back(ui_node);
    }

    const std::vector<NodeUi *> &chain = overlay_candidates.empty() ? candidates : overlay_candidates;
    if (chain.empty()) {
        return nullptr;
    }

    auto it = std::find(chain.begin(), chain.end(), focused_node_);
    NodeUi *target = nullptr;
    if (it == chain.end()) {
        target = (direction >= 0) ? chain.front() : chain.back();
    } else {
        const size_t count = chain.size();
        const size_t current_idx = static_cast<size_t>(std::distance(chain.begin(), it));
        const size_t next_idx =
            (direction >= 0) ? ((current_idx + 1) % count) : ((current_idx + count - 1) % count);
        target = chain[next_idx];
    }

    if (target != nullptr) {
        grab_focus(target);
    }
    return target;
}

void FocusManager::handle_unhandled_input(const SceneTree *tree, const InputServer *input_server, InputEvent &event) {
    if (event.consumed || event.type != InputEventType::Key) {
        return;
    }

    const auto &key_args = event.args.key;
    if (!key_args.pressed && !key_args.repeated) {
        return;
    }

    if (key_args.key == KeyCode::Tab) {
        const bool shift_held = key_args.shift || (input_server && input_server->is_shift_pressed());
        NodeUi *focused = shift_held ? focus_prev(tree, event.window_index) : focus_next(tree, event.window_index);
        if (focused != nullptr) {
            event.consumed = true;
        }
    } else if (key_args.key == KeyCode::Escape && key_args.pressed) {
        if (focused_node_ != nullptr && focused_node_->get_window_index() == event.window_index) {
            clear_focus();
            event.consumed = true;
        }
    }
}

} // namespace vecgui
