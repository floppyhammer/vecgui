#pragma once

#include <memory>
#include <vector>

#include "../common/context.h"
#include "../common/signal.h"
#include "../servers/input_server.h"

namespace vecgui {

enum class NodeType {
    // General.
    Node = 0,
    RenderTarget,
    Window,

    // UI.
    NodeUi,

    Container,
    CenterContainer,
    MarginContainer,
    HBoxContainer,
    VBoxContainer,
    ScrollContainer,
    TabContainer,
    TabBar,
    CollapseContainer,
    SplitContainer,

    Button,
    MenuButton,
    OptionButton, // todo
    CheckButton,
    RadioButton,

    Slider,

    Label,
    LineEdit,
    TextEdit,
    SpinBox,
    Panel,
    TextureRect,
    Tree,
    ProgressBar,
    Popup,
    PopupMenu,
    MenuBar,
    Tooltip,

    NotInstantiable,

    Max,
};

/// Controls how `SceneTree` propagates an input event to a node's children during pre-order clipping checks.
enum class ChildInputFilterResult {
    Pass = 0, // Propagate the original `event` to children unchanged.
    Replace,  // Propagate `out_replacement_event` instead (e.g. synthetic out-of-bounds coordinates to clear child hover/pressed states).
    Block,    // Stop propagating this event to children completely (e.g. clicks or scrolls outside a clipping viewport).
};

std::string get_node_type_name(NodeType type);

class SceneTree;

/// Position-independent, window-independent base node.
class Node : public std::enable_shared_from_this<Node> {
    friend class SceneTree;

public:
    std::string name;

    virtual ~Node();

    /// Called at first time entering the tree.
    virtual void ready();

    virtual void input(InputEvent &event);

    virtual void update(double dt);

    /// Called after the layout system has computed positions and sizes for all nodes.
    /// Used to update data after layout settling, preventing first-frame geometry race conditions and flashing.
    virtual void after_update(double dt) {
    }

    virtual void draw();

    /// For special nodes (e.g. RenderTarget, ProxyWindow, ScrollContainer).
    virtual void pre_draw_children() {
    }

    virtual void post_draw_children() {
    }

    virtual void add_child(const std::shared_ptr<Node> &new_child);

    virtual void add_child_at_index(const std::shared_ptr<Node> &new_child, uint32_t index);

    void add_embedded_child(const std::shared_ptr<Node> &new_child);

    void remove_embedded_child(const Node *child);

    NodeType get_node_type() const;

    Node *get_parent() const;

    std::vector<std::shared_ptr<Node>> get_children();
    std::vector<std::shared_ptr<Node>> get_embedded_children();
    std::vector<std::shared_ptr<Node>> get_all_children();
    std::vector<std::shared_ptr<Node>> get_all_children_reversed();

    const std::vector<std::shared_ptr<Node>> &get_children_ref() const {
        return children;
    }

    const std::vector<std::shared_ptr<Node>> &get_embedded_children_ref() const {
        return embedded_children;
    }

    template <typename Fn>
    void for_each_child(Fn &&fn) const {
        for (const auto &child : embedded_children) {
            fn(child.get());
        }
        for (const auto &child : children) {
            fn(child.get());
        }
    }

    template <typename Fn>
    void for_each_child_reversed(Fn &&fn) const {
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            fn(it->get());
        }
        for (auto it = embedded_children.rbegin(); it != embedded_children.rend(); ++it) {
            fn(it->get());
        }
    }

    virtual std::shared_ptr<Node> get_child(size_t index);

    void remove_child(size_t index);

    bool remove_child(const std::shared_ptr<Node> &child);

    void remove_all_children();

    void detach();

    bool reparent(const std::shared_ptr<Node> &new_parent, uint32_t index = 0xFFFFFFFFu);

    virtual bool is_ui_node() const;

    virtual bool is_container() const {
        return false;
    }

    virtual bool is_top_level_overlay() const {
        return false;
    }

    virtual bool is_render_target() const {
        return false;
    }

    /**
     * Pre-order input clipping hook invoked by `SceneTree` BEFORE propagating `event` to this node's children.
     *
     * Although `input()` itself is dispatched bottom-up (children before parent), viewport clipping must happen
     * top-down so children scrolled outside a clipping container never receive or consume out-of-bounds pointer events.
     *
     * @param context               Active GUI service context.
     * @param event                 Incoming input event being propagated.
     * @param out_replacement_event Populated when returning `ChildInputFilterResult::Replace`.
     * @return `Pass` to forward `event`, `Replace` to forward `out_replacement_event`, or `Block` to skip children.
     */
    virtual ChildInputFilterResult filter_child_input(const GuiContext *context,
                                                      const InputEvent &event,
                                                      InputEvent &out_replacement_event) const {
        return ChildInputFilterResult::Pass;
    }

    virtual void set_visibility(bool visible);

    /**
     * Enable or disable input processing and focus acquisition for this node and its entire subtree.
     *
     * When set to `false`:
     * - Mouse, scroll, key, and text events are no longer dispatched to `input()` on this node or its descendants
     *   (visible `NodeUi` nodes with `MouseFilter::Stop` still block pointer events from falling through).
     * - Transient hover/press/drag states and active focus within the subtree are immediately cleared, and
     *   `FocusManager` skips the subtree during `Tab` / `Shift+Tab` navigation.
     * - Re-enabling (`true`) restores interactivity without overwriting per-widget states (e.g. `Button::is_disabled()`,
     *   `TextEdit` editability, or `FocusMode`).
     */
    virtual void set_input_enabled(bool enabled);

    /// Return whether input is enabled locally on this node (ignoring ancestors).
    bool is_input_enabled() const;

    /// Return whether input is enabled on this node and all of its ancestors up to the root.
    bool is_globally_input_enabled() const;

    /// Reset transient pointer/drag/press/hover states when this node (or an ancestor) is hidden, disabled, or detached.
    virtual void cancel_input_state() {
    }

    void show();

    void hide();

    bool get_visibility() const;

    bool get_global_visibility() const;

    uint8_t get_window_index() const;

    virtual void when_parent_size_changed(Vec2F new_size);

    /**
     * Called when the subtree structure of this node changed.
     */
    void when_subtree_changed();

    /// Signal emitted when subtree structure changes.
    Signal<> on_subtree_changed;

    SceneTree *get_tree() const;

    GuiContext *get_context() const;

    void set_tree_recursive(SceneTree *tree);

    void flush_pending_children();

protected:
    void cancel_subtree_input_state();

    void release_subtree_focus();

    void flush_self_pending();

    bool can_attach_child(const std::shared_ptr<Node> &new_child) const;

    struct PendingChild {
        std::shared_ptr<Node> node;
        uint32_t index = 0xFFFFFFFF; // Max value for push_back
    };

    virtual void on_ready() {
    }

    virtual void on_children_changed() {
    }

    virtual void on_update(double dt) {
    }

    virtual void on_input(InputEvent &event) {
    }

    virtual void on_draw() {
    }

protected:
    NodeType type = NodeType::Node;

    bool ready_ = false;

    bool visible_ = true;

    bool input_enabled_ = true;

    std::vector<std::shared_ptr<Node>> children;

    std::vector<std::shared_ptr<Node>> embedded_children;

    std::vector<PendingChild> pending_children;
    std::vector<std::shared_ptr<Node>> pending_embedded_children;

    // Don't use a shared pointer as it causes circular references.
    // Also, we must initialize it to null.
    Node *parent{};

    SceneTree *tree_{};
};

} // namespace vecgui
