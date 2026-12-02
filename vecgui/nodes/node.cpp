#include "node.h"

#include <ranges>
#include <string>

#include "../scene_tree.h"
#include "proxy_window.h"
#include "ui/node_ui.h"

namespace vecgui {

const char *NodeNames[] = {
    "Node",
    "RenderTarget",
    "Window",

    "NodeUi",

    "Container",
    "CenterContainer",
    "MarginContainer",
    "HBoxContainer",
    "VBoxContainer",
    "ScrollContainer",
    "TabContainer",
    "TabBar",
    "CollapseContainer",
    "SplitContainer",

    "Button",
    "MenuButton",
    "OptionButton",
    "CheckButton",
    "RadioButton",

    "Slider",

    "Label",
    "TextEdit",
    "SpinBox",
    "Panel",
    "TextureRect",
    "Tree",
    "ProgressBar",
    "PopupMenu",

    "NotInstantiable",

    "Max",
};

static_assert(std::size(NodeNames) == static_cast<size_t>(NodeType::Max) + 1, "NodeNames must match NodeType");

std::string get_node_type_name(NodeType type) {
    const auto index = static_cast<size_t>(type);
    if (index >= std::size(NodeNames)) {
        return "Unknown";
    }
    return NodeNames[index];
}

void Node::ready() {
    if (ready_ && tree_ != nullptr) {
        return;
    }

    // Call on_ready only once if tree_ is not null,
    // or keep trying until it is not null.
    if (!ready_ || tree_ != nullptr) {
        ready_ = true;
        on_ready();
    }
}

void Node::input(InputEvent &event) {
    on_input(event);
}

void Node::update(double dt) {
    on_update(dt);
}

void Node::draw() {
    if (!visible_) {
        return;
    }

    on_draw();
}

Node *Node::get_parent() const {
    return parent;
}

std::vector<std::shared_ptr<Node>> Node::get_children() {
    return children;
}

std::vector<std::shared_ptr<Node>> Node::get_embedded_children() {
    return embedded_children;
}

std::vector<std::shared_ptr<Node>> Node::get_all_children() {
    std::vector<std::shared_ptr<Node>> all_children;
    all_children.reserve(embedded_children.size() + children.size());
    all_children.insert(all_children.end(), embedded_children.begin(), embedded_children.end());
    all_children.insert(all_children.end(), children.begin(), children.end());

    return all_children;
}

std::vector<std::shared_ptr<Node>> Node::get_all_children_reversed() {
    auto all_children = get_all_children();

    std::ranges::reverse(all_children);

    return all_children;
}

void Node::add_child(const std::shared_ptr<Node> &new_child) {
    assert(new_child && new_child.get() != this);

    pending_children.push_back({new_child});
    if (tree_ != nullptr) {
        tree_->mark_pending_children();
    }
}

void Node::add_embedded_child(const std::shared_ptr<Node> &new_child) {
    assert(new_child && new_child.get() != this);

    pending_embedded_children.push_back(new_child);
    if (tree_ != nullptr) {
        tree_->mark_pending_children();
    }
}

void Node::remove_embedded_child(const Node *child) {
    if (child == nullptr) {
        return;
    }

    auto pending_it = std::find_if(pending_embedded_children.begin(),
                                   pending_embedded_children.end(),
                                   [child](const std::shared_ptr<Node> &node) { return node.get() == child; });
    if (pending_it != pending_embedded_children.end()) {
        pending_embedded_children.erase(pending_it);
    }

    auto it = std::find_if(embedded_children.begin(),
                           embedded_children.end(),
                           [child](const std::shared_ptr<Node> &node) { return node.get() == child; });
    if (it == embedded_children.end()) {
        return;
    }

    std::shared_ptr<Node> removed = std::move(*it);
    embedded_children.erase(it);

    removed->parent = nullptr;
    if (tree_ != nullptr) {
        SceneTree *old_tree = tree_;
        removed->set_tree_recursive(nullptr);
        old_tree->mark_topology_dirty();
        old_tree->defer_release(std::move(removed));
    }

    if (this->is_ui_node()) {
        static_cast<NodeUi *>(this)->queue_relayout();
    }

    on_children_changed();
}

void Node::flush_self_pending() {
    ready();

    bool changed = false;

    // 1. Process pending normal children.
    if (!pending_children.empty()) {
        std::vector<PendingChild> currently_pending = std::move(pending_children);
        pending_children.clear();

        for (auto &pending : currently_pending) {
            auto &new_child = pending.node;

            if (std::find(children.begin(), children.end(), new_child) != children.end()) {
                std::cout << "Attempted to add a repeated child!" << std::endl;
                continue;
            }

            // Set self as the parent of the new node.
            new_child->parent = this;
            new_child->set_tree_recursive(tree_);
            if (!new_child->get_global_visibility() || !new_child->is_globally_input_enabled()) {
                new_child->cancel_subtree_input_state();
                new_child->release_subtree_focus();
            }

            if (pending.index >= children.size()) {
                children.push_back(new_child);
            } else {
                children.insert(children.begin() + pending.index, new_child);
            }

            changed = true;
        }
    }

    // 2. Process pending embedded children.
    if (!pending_embedded_children.empty()) {
        std::vector<std::shared_ptr<Node>> currently_pending_embedded = std::move(pending_embedded_children);
        pending_embedded_children.clear();

        for (auto &new_child : currently_pending_embedded) {
            if (std::find(embedded_children.begin(), embedded_children.end(), new_child) !=
                embedded_children.end()) {
                std::cout << "Attempted to add a repeated embedded child!" << std::endl;
                continue;
            }

            // Set self as the parent of the new node.
            new_child->parent = this;
            new_child->set_tree_recursive(tree_);
            if (!new_child->get_global_visibility() || !new_child->is_globally_input_enabled()) {
                new_child->cancel_subtree_input_state();
                new_child->release_subtree_focus();
            }

            embedded_children.push_back(new_child);

            changed = true;
        }
    }

    if (changed) {
        if (this->is_ui_node()) {
            static_cast<NodeUi *>(this)->queue_relayout();
        }
        if (tree_ != nullptr) {
            tree_->mark_topology_dirty();
        }
        on_children_changed();
    }
}

void Node::flush_pending_children() {
    std::vector<Node *> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        Node *current = stack.back();
        stack.pop_back();

        current->flush_self_pending();

        current->for_each_child_reversed([&stack](Node *child) { stack.push_back(child); });
    }
}

void Node::add_child_at_index(const std::shared_ptr<Node> &new_child, uint32_t index) {
    assert(new_child && new_child.get() != this);

    pending_children.push_back({new_child, index});
    if (tree_ != nullptr) {
        tree_->mark_pending_children();
    }
}

std::shared_ptr<Node> Node::get_child(size_t index) {
    if (index >= children.size()) {
        return nullptr;
    }

    return children[index];
}

void Node::remove_child(size_t index) {
    if (index >= children.size()) {
        return;
    }

    std::shared_ptr<Node> removed = std::move(children[index]);
    children.erase(children.begin() + index);

    removed->parent = nullptr;
    if (tree_ != nullptr) {
        SceneTree *old_tree = tree_;
        removed->set_tree_recursive(nullptr);
        old_tree->mark_topology_dirty();
        old_tree->defer_release(std::move(removed));
    }

    if (this->is_ui_node()) {
        static_cast<NodeUi *>(this)->queue_relayout();
    }

    on_children_changed();
}

void Node::remove_all_children() {
    if (children.empty()) {
        return;
    }

    for (auto &removed : children) {
        removed->parent = nullptr;
        if (tree_ != nullptr) {
            removed->set_tree_recursive(nullptr);
            tree_->defer_release(std::move(removed));
        }
    }
    children.clear();

    if (tree_ != nullptr) {
        tree_->mark_topology_dirty();
    }

    if (this->is_ui_node()) {
        static_cast<NodeUi *>(this)->queue_relayout();
    }

    on_children_changed();
}

bool Node::is_ui_node() const {
    return false;
}

void Node::cancel_subtree_input_state() {
    std::vector<Node *> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        Node *current = stack.back();
        stack.pop_back();

        current->cancel_input_state();
        for (auto it = current->pending_children.rbegin(); it != current->pending_children.rend(); ++it) {
            if (it->node) {
                stack.push_back(it->node.get());
            }
        }
        for (auto it = current->pending_embedded_children.rbegin(); it != current->pending_embedded_children.rend();
             ++it) {
            if (*it) {
                stack.push_back(it->get());
            }
        }
        current->for_each_child_reversed([&stack](Node *child) { stack.push_back(child); });
    }
}

void Node::release_subtree_focus() {
    std::vector<Node *> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        Node *current = stack.back();
        stack.pop_back();

        if (current->is_ui_node()) {
            auto *ui_node = static_cast<NodeUi *>(current);
            if (ui_node->has_focus()) {
                ui_node->release_focus();
            }
        }
        for (auto it = current->pending_children.rbegin(); it != current->pending_children.rend(); ++it) {
            if (it->node) {
                stack.push_back(it->node.get());
            }
        }
        for (auto it = current->pending_embedded_children.rbegin(); it != current->pending_embedded_children.rend();
             ++it) {
            if (*it) {
                stack.push_back(it->get());
            }
        }
        current->for_each_child_reversed([&stack](Node *child) { stack.push_back(child); });
    }
}

void Node::set_visibility(bool visible) {
    if (visible_ == visible) {
        return;
    }

    visible_ = visible;

    if (!visible_) {
        cancel_subtree_input_state();
        release_subtree_focus();
        if (tree_ != nullptr) {
            if (auto *fm = tree_->get_focus_manager()) {
                fm->validate_focus();
            }
        }
    }

    if (this->is_ui_node()) {
        static_cast<NodeUi *>(this)->queue_relayout();
    }
}

void Node::set_input_enabled(bool enabled) {
    if (input_enabled_ == enabled) {
        return;
    }

    input_enabled_ = enabled;

    if (!input_enabled_) {
        cancel_subtree_input_state();
        release_subtree_focus();
        if (tree_ != nullptr) {
            if (auto *fm = tree_->get_focus_manager()) {
                fm->validate_focus();
            }
        }
    }
}

bool Node::is_input_enabled() const {
    return input_enabled_;
}

bool Node::is_globally_input_enabled() const {
    for (const Node *cur = this; cur != nullptr; cur = cur->parent) {
        if (!cur->input_enabled_) {
            return false;
        }
    }
    return true;
}

void Node::show() {
    set_visibility(true);
}

void Node::hide() {
    set_visibility(false);
}

bool Node::get_visibility() const {
    return visible_;
}

bool Node::get_global_visibility() const {
    if (parent) {
        return parent->get_global_visibility() && get_visibility();
    }

    return get_visibility();
}

uint8_t Node::get_window_index() const {
    if (type == NodeType::Window) {
#ifdef VECGUI_USE_WINDOW
        auto sub_window_node = (ProxyWindow *)this;
        auto raw_window = sub_window_node->get_raw_window();
        return raw_window ? raw_window->window_index : 0;
#else
        return 0;
#endif
    }

    if (parent) {
        return parent->get_window_index();
    }

    return 0;
}

void Node::when_parent_size_changed(Vec2F new_size) {
    for_each_child([new_size](Node *child) { child->when_parent_size_changed(new_size); });
}

void Node::when_subtree_changed() {
    on_subtree_changed.emit();

    // Branch->root signal propagation.
    if (parent) {
        parent->when_subtree_changed();
    }
}

NodeType Node::get_node_type() const {
    return type;
}

SceneTree *Node::get_tree() const {
    return tree_;
}

GuiContext *Node::get_context() const {
    return tree_ ? tree_->get_context() : nullptr;
}

void Node::set_tree_recursive(SceneTree *tree) {
    if (tree_ == tree) {
        return;
    }

    if (tree == nullptr) {
        cancel_input_state();
        if (this->is_ui_node()) {
            static_cast<NodeUi *>(this)->release_focus();
        }
    }

    tree_ = tree;

    if (tree_ != nullptr) {
        ready();
        if (!pending_children.empty() || !pending_embedded_children.empty()) {
            tree_->mark_pending_children();
        }
    }

    for_each_child([tree](Node *child) { child->set_tree_recursive(tree); });
}

} // namespace vecgui
