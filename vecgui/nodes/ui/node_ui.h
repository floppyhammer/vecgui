#pragma once

#include <memory>
#include <vector>
#include <optional>

#include "../../common/geometry.h"
#include "../../resources/style_box.h"
#include "../../servers/input_server.h"
#include "../../servers/vector_server.h"
#include "../node.h"

namespace vecgui {

class FocusManager;

/// How a UI node handles mouse input propagation.
enum class MouseFilter {
    Stop,   // Use input and mark it as consumed.
    Pass,   // Use input and don't mark it as consumed.
    Ignore, // Ignore input.
};

/// How a UI node participates in the focus system.
enum class FocusMode {
    None,  // Cannot receive focus.
    Click, // Can receive focus by mouse click or explicit grab_focus(), skipped by Tab navigation.
    All,   // Can receive focus by mouse click, explicit grab_focus(), and Tab / Shift+Tab navigation.
};

/// Anchor takes effect only when a UI node is not a child of a container.
enum class AnchorFlag {
    None,

    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,

    CenterLeft,
    CenterRight,
    CenterTop,
    CenterBottom,
    Center,

    LeftWide,
    RightWide,
    TopWide,
    BottomWide,

    VCenterWide,
    HCenterWide,

    FullRect,

    Max,
};

/// Sizing space: the space in which a UI node can adjust its position and size.

enum class ContainerSizingFlag {
    // Not expanding the sizing space in a direction. The sizing space is the minimum size of the UI node.
    NoExpand,
    // Sizing space is expanded
    Fill,         // Occupy the full space in the sizing space.
    ShrinkStart,  // Shrink to the minimum size at the start in the sizing space.
    ShrinkCenter, // Shrink to the minimum size at the center in the sizing space.
    ShrinkEnd,    // Shrink to the minimum size at the end in the sizing space.
};

/// How a parent container organizes this UI node.
struct ContainerSizing {
    /// Control how the position & size changes in the horizontal sizing space.
    ContainerSizingFlag flag_h = ContainerSizingFlag::NoExpand;
    /// Control how the position & size changes in the vertical sizing space.
    ContainerSizingFlag flag_v = ContainerSizingFlag::NoExpand;

    bool expand_h() const {
        return flag_h != ContainerSizingFlag::NoExpand;
    }

    bool expand_v() const {
        return flag_v != ContainerSizingFlag::NoExpand;
    }

    bool operator==(const ContainerSizing &other) const {
        return flag_h == other.flag_h && flag_v == other.flag_v;
    }

    bool operator!=(const ContainerSizing &other) const {
        return !(*this == other);
    }
};

class NodeUi : public Node {
    friend class FocusManager;

public:
    NodeUi();

    ~NodeUi() override;

    virtual void set_position(Vec2F new_position);

    virtual Vec2F get_position() const;

    virtual void set_size(Vec2F new_size);

    virtual Vec2F get_size() const;

    virtual void set_custom_minimum_size(Vec2F new_size);

    virtual Vec2F get_custom_minimum_size() const;

    Vec2F get_effective_minimum_size() const;

    /// Calculates the minimum size of this node, considering all its children's sizing effect.
    virtual void calc_minimum_size();

    void apply_anchor();

    virtual void adjust_layout();

    void queue_relayout();

    bool is_layout_dirty() const {
        return layout_is_dirty;
    }

    void clear_layout_dirty() {
        layout_is_dirty = false;
    }

    bool is_ui_node() const override {
        return true;
    }

    Vec2F get_global_position() const;

    Vec2F get_draw_position() const;

    Transform2 get_local_transform() const;

    Transform2 get_global_transform() const;

    void calc_global_transform(const Transform2 &parent_global_transform);

    /// Transform a global/screen point into this node's local [0, size] coordinate space.
    /// Returns false if the global transform is singular (e.g. zero scale).
    bool try_to_local(Vec2F global_point, Vec2F &out_local_point) const;

    /// Transform a global/screen point into this node's local [0, size] coordinate space.
    Vec2F to_local(Vec2F global_point) const;

    /// Transform-aware hit-testing against this node's local [0, size] bounds.
    virtual bool has_point(Vec2F global_point) const;

    /**
     * Whether mouse events outside this node's local `[0, size]` rect should be clipped from reaching its children.
     *
     * Override to return `true` in clipping containers (such as `ScrollContainer`) whose children may extend
     * geometrically beyond the container's visible viewport. Used by `filter_child_input()`.
     */
    virtual bool ignore_mouse_input_outside_rect() const {
        return false;
    }

    /**
     * Clips child mouse input when `ignore_mouse_input_outside_rect()` is enabled:
     * - Blocks `MouseButton` press and `MouseScroll` events outside `has_point()` so clipped children cannot be triggered.
     * - Marks out-of-bounds `MouseMotion` and `MouseButton` release events with `pointer_clipped = true` (`Replace`)
     *   while preserving real pointer coordinates, so children exit hover and reset pressed states without breaking
     *   active drag tracking (e.g. `TextEdit` selection or `Slider` dragging).
     */
    ChildInputFilterResult filter_child_input(const GuiContext *context,
                                              const InputEvent &event,
                                              InputEvent &out_replacement_event) const override;

    void cancel_input_state() override;

    void draw() override;

    void set_mouse_filter(MouseFilter filter);

    MouseFilter get_mouse_filter() const {
        return mouse_filter;
    }

    void set_pivot(Vec2F new_pivot);

    Vec2F get_pivot() const;

    void set_rotation(float new_rotation);

    float get_rotation() const;

    void set_rotation_degree(float degree);

    float get_rotation_degree() const;

    void set_scale(Vec2F new_scale);

    Vec2F get_scale() const;

    void set_container_sizing(const ContainerSizing &new_sizing);

    const ContainerSizing &get_container_sizing() const;

    void set_container_sizing_h(ContainerSizingFlag flag_h);

    void set_container_sizing_v(ContainerSizingFlag flag_v);

    Vec2F get_local_mouse_position() const;

    void set_focus_mode(FocusMode mode);

    FocusMode get_focus_mode() const {
        return focus_mode;
    }

    bool has_focus() const {
        return focused;
    }

    virtual bool can_grab_focus() const;

    void set_focus_next(const std::weak_ptr<NodeUi> &next);

    void set_focus_prev(const std::weak_ptr<NodeUi> &prev);

    NodeUi *get_focus_next() const;

    NodeUi *get_focus_prev() const;

    virtual void grab_focus();

    virtual void release_focus();

    void set_opacity(float new_opacity);

    float get_opacity() const;

    /// Returns the effective opacity for this node and its subtree (multiplied with UI ancestors).
    float get_global_opacity() const;

    /**
     * Check if the node is a child of a container.
     * @return
     */
    bool is_inside_container() const;

    Vec2F get_max_child_min_size() const;

    /**
     * Adjust the node's position and size according to the anchor flag.
     */
    void set_anchor_flag(AnchorFlag new_flag);

    AnchorFlag get_anchor_flag() const;

    void set_tooltip_text(const std::string &text);

    const std::string &get_tooltip_text() const;

    bool is_hovered() const {
        return is_cursor_inside;
    }

    void when_parent_size_changed(Vec2F new_size) override;

    /// Signals.
    Signal<> on_cursor_entered;
    Signal<> on_cursor_exited;
    Signal<> on_focus_entered;
    Signal<> on_focus_released;
    Signal<Vec2F> on_parent_size_changed;

    std::optional<StyleBox> debug_box;

protected:
    virtual void on_focus_gained() {
    }

    virtual void on_focus_lost() {
    }

    void set_focused_internal(FocusManager *manager, bool new_focused, bool emit_signals);

    FocusManager *resolve_focus_manager() const;

    ContainerSizing container_sizing{};

    Vec2F size{16, 16};

    /// Transform.
    Vec2F position{0};
    Vec2F scale{1};
    float rotation = 0;

    /// Transform origin. Unit: normalized.
    Vec2F pivot{0};

    Vec2F calculated_global_position{0};

    Transform2 calculated_global_transform;

    bool layout_is_dirty = true;

    bool focused = false;

    FocusMode focus_mode = FocusMode::None;

    FocusManager *active_focus_manager_ = nullptr;

    std::weak_ptr<NodeUi> focus_next_;
    std::weak_ptr<NodeUi> focus_prev_;

    bool is_pressed_inside = false;

    Vec2F custom_minimum_size{};

    /// Minimum size with all elements considered. Differs from user set `minimum_size`.
    Vec2F calculated_minimum_size{};

    Vec2F local_mouse_position;

    std::optional<Vec2F> pressed_mouse_position;

    AnchorFlag anchor_mode = AnchorFlag::None;

    bool is_cursor_inside = false;

    void update(double dt) override;

    void input(InputEvent &input_event) override;

    void cursor_entered();

    void cursor_exited();

    float opacity_ = 1.0f;

    MouseFilter mouse_filter = MouseFilter::Stop;

    std::string tooltip_text_;
};

} // namespace vecgui
