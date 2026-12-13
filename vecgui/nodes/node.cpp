#include "node.h"

#include <algorithm>
#include <ranges>
#include <string>

#include "../common/utils.h"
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
    "LineEdit",
    "TextEdit",
    "SpinBox",
    "Panel",
    "TextureRect",
    "Tree",
    "ProgressBar",
    "Popup",
    "PopupMenu",
    "MenuBar",
    "Tooltip",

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

Node::~Node() {
    for (auto &child : children) {
        if (child && child->parent == this) {
            child->parent = nullptr;
        }
    }
    for (auto &child : embedded_children) {
        if (child && child->parent == this) {
            child->parent = nullptr;
        }
    }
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

bool Node::can_attach_child(const std::shared_ptr<Node> &new_child) const {
    if (!new_child || new_child.get() == this) {
        Logger::error("Cannot add a null or self child node!", "vecgui");
        return false;
    }
    if (new_child->parent != nullptr) {
        Logger::error("Child node already has a parent! Call reparent() or detach() explicitly.", "vecgui");
        return false;
    }
    for (const Node *cur = this; cur != nullptr; cur = cur->parent) {
        if (cur == new_child.get()) {
            Logger::error("Cannot add an ancestor node as a child (cycle detected)!", "vecgui");
            return false;
        }
    }
    return true;
}

void Node::add_child(const std::shared_ptr<Node> &new_child) {
    if (!can_attach_child(new_child)) {
        return;
    }

    pending_children.push_back({new_child});
    if (tree_ != nullptr) {
        tree_->mark_pending_children();
    }
}

void Node::add_embedded_child(const std::shared_ptr<Node> &new_child) {
    if (!can_attach_child(new_child)) {
        return;
    }

    pending_embedded_children.push_back(new_child);
    if (tree_ != nullptr) {
        tree_->mark_pending_children();
    }
}

void Node::remove_embedded_child(const Node *child) {
    if (child == nullptr) {
        return;
    }

    std::erase_if(pending_embedded_children,
                  [child](const std::shared_ptr<Node> &node) { return node.get() == child; });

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
    when_subtree_changed();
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
            if (!can_attach_child(new_child)) {
                continue;
            }

            // Set self as the parent of the new node.
            new_child->parent = this;
            new_child->set_tree_recursive(tree_);
            if (new_child->is_ui_node()) {
                static_cast<NodeUi *>(new_child.get())->queue_relayout();
            }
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
            if (!can_attach_child(new_child)) {
                continue;
            }

            // Set self as the parent of the new node.
            new_child->parent = this;
            new_child->set_tree_recursive(tree_);
            if (new_child->is_ui_node()) {
                static_cast<NodeUi *>(new_child.get())->queue_relayout();
            }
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
        when_subtree_changed();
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
    if (!can_attach_child(new_child)) {
        return;
    }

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
    when_subtree_changed();
}

bool Node::remove_child(const std::shared_ptr<Node> &child) {
    if (!child) {
        return false;
    }

    const size_t erased_pending =
        std::erase_if(pending_children, [&child](const PendingChild &pending) { return pending.node == child; });

    auto it = std::find(children.begin(), children.end(), child);
    if (it != children.end()) {
        remove_child(static_cast<size_t>(std::distance(children.begin(), it)));
        return true;
    }

    return erased_pending > 0;
}

void Node::remove_all_children() {
    pending_children.clear();

    if (children.empty()) {
        return;
    }

    std::vector<std::shared_ptr<Node>> removed_children = std::move(children);
    children.clear();

    for (auto &removed : removed_children) {
        removed->parent = nullptr;
        if (tree_ != nullptr) {
            removed->set_tree_recursive(nullptr);
            tree_->defer_release(std::move(removed));
        }
    }

    if (tree_ != nullptr) {
        tree_->mark_topology_dirty();
    }

    if (this->is_ui_node()) {
        static_cast<NodeUi *>(this)->queue_relayout();
    }

    on_children_changed();
    when_subtree_changed();
}

void Node::detach() {
    if (parent == nullptr) {
        return;
    }

    std::shared_ptr<Node> self_guard = weak_from_this().lock();
    Node *old_parent = parent;

    if (std::any_of(old_parent->embedded_children.begin(),
                    old_parent->embedded_children.end(),
                    [this](const std::shared_ptr<Node> &n) { return n.get() == this; })) {
        old_parent->remove_embedded_child(this);
        return;
    }

    auto it = std::find_if(old_parent->children.begin(),
                           old_parent->children.end(),
                           [this](const std::shared_ptr<Node> &n) { return n.get() == this; });
    if (it != old_parent->children.end()) {
        old_parent->remove_child(static_cast<size_t>(std::distance(old_parent->children.begin(), it)));
    } else {
        parent = nullptr;
    }
}

bool Node::reparent(const std::shared_ptr<Node> &new_parent, uint32_t index) {
    std::shared_ptr<Node> self = weak_from_this().lock();
    if (!self || !new_parent || new_parent.get() == this) {
        Logger::error("Invalid reparent target or node ownership!", "vecgui");
        return false;
    }
    for (const Node *cur = new_parent.get(); cur != nullptr; cur = cur->parent) {
        if (cur == this) {
            Logger::error("Cannot reparent a node to its own descendant (cycle detected)!", "vecgui");
            return false;
        }
    }
    if (parent != nullptr &&
        std::any_of(parent->embedded_children.begin(),
                    parent->embedded_children.end(),
                    [this](const std::shared_ptr<Node> &n) { return n.get() == this; })) {
        Logger::error("Cannot reparent an embedded child node!", "vecgui");
        return false;
    }
    if (index == 0xFFFFFFFFu && parent == new_parent.get()) {
        return true;
    }

    detach();
    if (index == 0xFFFFFFFFu) {
        new_parent->add_child(self);
    } else {
        new_parent->add_child_at_index(self, index);
    }
    return true;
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
    std::weak_ptr<Node> next_weak = parent ? parent->weak_from_this() : std::weak_ptr<Node>{};
    on_subtree_changed.emit();

    if (auto next = next_weak.lock()) {
        next->when_subtree_changed();
    } else if (parent != nullptr && weak_from_this().expired()) {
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
