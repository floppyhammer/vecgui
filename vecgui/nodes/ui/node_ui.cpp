#include "node_ui.h"

#include <cmath>

#include "../../common/context.h"
#include "../../common/geometry.h"
#include "../../resources/default_resource.h"
#include "../../scene_tree.h"
#include "../../servers/focus_manager.h"
#include "../../servers/vector_server.h"

using Pathfinder::Rect;

namespace vecgui {

NodeUi::NodeUi() {
    type = NodeType::NodeUi;
    calculated_global_transform = Pathfinder::Transform2();
}

NodeUi::~NodeUi() {
    if (active_focus_manager_ != nullptr) {
        active_focus_manager_->notify_node_detaching(this, false);
    }
}

void NodeUi::calc_minimum_size() {
    calculated_minimum_size = {};
}

void NodeUi::adjust_layout() {
    size = get_effective_minimum_size().max(size);
}

void NodeUi::queue_relayout() {
    if (layout_is_dirty) {
        return;
    }

    layout_is_dirty = true;

    if (parent && parent->is_ui_node()) {
        auto ui_parent = static_cast<NodeUi *>(parent);
        ui_parent->queue_relayout();
    }
}

Vec2F NodeUi::get_effective_minimum_size() const {
    // Take both custom_minimum_size and calculated_minimum_size into account.
    return custom_minimum_size.max(calculated_minimum_size);
}

void NodeUi::draw() {
    Node::draw();

    if (visible_ && debug_box.has_value()) {
        auto context = get_context();
        if (!context) {
            return;
        }

        auto vector_server = context->vector_server;

        auto global_transform = get_global_transform();

        vector_server->draw_style_box(debug_box.value(), global_transform, size, get_global_opacity());
    }
}

void NodeUi::update(double dt) {
    Node::update(dt);
}

bool NodeUi::try_to_local(Vec2F global_point, Vec2F &out_local_point) const {
    const float det = calculated_global_transform.m11() * calculated_global_transform.m22() -
                      calculated_global_transform.m21() * calculated_global_transform.m12();
    if (std::abs(det) <= 1e-6f) {
        return false;
    }

    out_local_point = calculated_global_transform.inverse() * global_point;
    return true;
}

Vec2F NodeUi::to_local(Vec2F global_point) const {
    Vec2F local_point{-99999.0f, -99999.0f};
    try_to_local(global_point, local_point);
    return local_point;
}

bool NodeUi::has_point(Vec2F global_point) const {
    Vec2F local_point;
    if (!try_to_local(global_point, local_point)) {
        return false;
    }

    return RectF({0.0f, 0.0f}, size).contains_point(local_point);
}

ChildInputFilterResult NodeUi::filter_child_input(const GuiContext *context,
                                                  const InputEvent &event,
                                                  InputEvent &out_replacement_event) const {
    if (!ignore_mouse_input_outside_rect()) {
        return ChildInputFilterResult::Pass;
    }

    switch (event.type) {
        case InputEventType::MouseMotion: {
            if (!has_point(event.args.mouse_motion.position)) {
                // Preserve real cursor coordinates for active drags (e.g. TextEdit selection, Slider),
                // while marking the event clipped so children exit hover and do not hit-test/consume clipped regions.
                out_replacement_event = event;
                out_replacement_event.consumed = false;
                out_replacement_event.pointer_clipped = true;
                return ChildInputFilterResult::Replace;
            }
        } break;
        case InputEventType::MouseButton: {
            if (!has_point(event.args.mouse_button.position)) {
                if (!event.args.mouse_button.pressed) {
                    // Forward button release with real coordinates and pointer_clipped = true so dragged/pressed
                    // children release cleanly without firing click/trigger callbacks on clipped regions.
                    out_replacement_event = event;
                    out_replacement_event.consumed = false;
                    out_replacement_event.pointer_clipped = true;
                    return ChildInputFilterResult::Replace;
                }
                // Block button press outside the clipping rect so scrolled-out children cannot be clicked.
                return ChildInputFilterResult::Block;
            }
        } break;
        case InputEventType::MouseScroll: {
            // Block wheel scrolling from reaching nested scrollable children when the cursor is outside this viewport.
            if (context && context->input_server && !has_point(context->input_server->cursor_position)) {
                return ChildInputFilterResult::Block;
            }
        } break;
        default:
            break;
    }

    return ChildInputFilterResult::Pass;
}

void NodeUi::cancel_input_state() {
    pressed_mouse_position.reset();
    is_pressed_inside = false;
    if (is_cursor_inside) {
        is_cursor_inside = false;
        cursor_exited();
    }
}

void NodeUi::input(InputEvent &event) {
    const bool is_mouse_event = (event.type == InputEventType::MouseMotion ||
                                 event.type == InputEventType::MouseButton ||
                                 event.type == InputEventType::MouseScroll);

    if (is_mouse_event && mouse_filter == MouseFilter::Ignore) {
        return;
    }

    // Hit-testing rect in local space [0, size] (get_local_transform() already accounts for -pivot * size).
    RectF local_rect({0.0f, 0.0f}, size);

    // Handle mouse input propagation.
    bool consume_flag = false;

    switch (event.type) {
        case InputEventType::MouseMotion: {
            Vec2F local_pos{-99999.0f, -99999.0f};
            const bool valid = try_to_local(event.args.mouse_motion.position, local_pos);
            local_mouse_position = local_pos;

            if (!event.pointer_clipped && valid && local_rect.contains_point(local_pos)) {
                if (!event.consumed) {
                    if (!is_cursor_inside) {
                        cursor_entered();
                    }
                    is_cursor_inside = true;
                }

                consume_flag = true;
            } else {
                if (is_cursor_inside) {
                    is_cursor_inside = false;
                    cursor_exited();
                }
            }
        } break;
        case InputEventType::MouseButton: {
            const auto &args = event.args.mouse_button;

            if (!event.consumed && !event.pointer_clipped && args.pressed) {
                if (has_point(args.position)) {
                    if (can_grab_focus()) {
                        grab_focus();
                    }

                    consume_flag = true;
                }
            }
        } break;
        default:
            break;
    }

    if (mouse_filter == MouseFilter::Stop && consume_flag) {
        event.consumed = true;
    }

    Node::input(event);
}

Vec2F NodeUi::get_global_position() const {
    return calculated_global_position;
}

Vec2F NodeUi::get_draw_position() const {
    return calculated_global_position - pivot * size;
}

Transform2 NodeUi::get_local_transform() const {
    // Correct order for local transform:
    // T = Translation(position) * Rotation(rotation) * Scale(scale) * Translation(-pivot * size)
    // In Pathfinder API, A.op(B) means Op(B) * A.
    // So we start from the innermost (last applied) operation.
    return Transform2::from_translation(-pivot * size).scale(scale).rotate(rotation).translate(position);
}

Transform2 NodeUi::get_global_transform() const {
    return calculated_global_transform;
}

void NodeUi::calc_global_transform(const Transform2 &parent_global_transform) {
    calculated_global_transform = parent_global_transform * get_local_transform();
    calculated_global_position = position;
    if (parent && parent->is_ui_node()) {
        auto ui_parent = static_cast<NodeUi *>(parent);
        calculated_global_position = ui_parent->get_global_position() + position;
    }
}

void NodeUi::set_mouse_filter(MouseFilter filter) {
    mouse_filter = filter;
}

void NodeUi::set_pivot(Vec2F new_pivot) {
    pivot = new_pivot;
}

Vec2F NodeUi::get_pivot() const {
    return pivot;
}

void NodeUi::set_rotation(float new_rotation) {
    rotation = new_rotation;
}

float NodeUi::get_rotation() const {
    return rotation;
}

void NodeUi::set_rotation_degree(float degree) {
    rotation = degree * (Pathfinder::PI / 180.0f);
}

float NodeUi::get_rotation_degree() const {
    return rotation * (180.0f / Pathfinder::PI);
}

void NodeUi::set_scale(Vec2F new_scale) {
    scale = new_scale;
}

Vec2F NodeUi::get_scale() const {
    return scale;
}

void NodeUi::set_container_sizing(const ContainerSizing &new_sizing) {
    if (container_sizing == new_sizing) {
        return;
    }

    container_sizing = new_sizing;
    queue_relayout();
}

const ContainerSizing &NodeUi::get_container_sizing() const {
    return container_sizing;
}

void NodeUi::set_container_sizing_h(ContainerSizingFlag flag_h) {
    if (container_sizing.flag_h == flag_h) {
        return;
    }

    container_sizing.flag_h = flag_h;
    queue_relayout();
}

void NodeUi::set_container_sizing_v(ContainerSizingFlag flag_v) {
    if (container_sizing.flag_v == flag_v) {
        return;
    }

    container_sizing.flag_v = flag_v;
    queue_relayout();
}

void NodeUi::set_position(Vec2F new_position) {
    position = new_position;
}

void NodeUi::set_size(Vec2F new_size) {
    if (size == new_size) {
        return;
    }

    size = new_size;
    queue_relayout();

    // When size changes, all UI children (including embedded ones) must be notified
    // to re-evaluate their anchors and internal layouts.
    for_each_child([](Node *child) {
        if (child->is_ui_node()) {
            static_cast<NodeUi *>(child)->queue_relayout();
        }
    });
}

Vec2F NodeUi::get_position() const {
    return position;
}

Vec2F NodeUi::get_size() const {
    return size;
}

void NodeUi::set_custom_minimum_size(Vec2F new_size) {
    if (custom_minimum_size == new_size) {
        return;
    }
    custom_minimum_size = new_size;
    queue_relayout();
}

Vec2F NodeUi::get_custom_minimum_size() const {
    return custom_minimum_size;
}

Vec2F NodeUi::get_local_mouse_position() const {
    return local_mouse_position;
}

void NodeUi::set_focus_mode(FocusMode mode) {
    if (focus_mode == mode) {
        return;
    }

    focus_mode = mode;
    if (focus_mode == FocusMode::None && focused) {
        release_focus();
    }
}

bool NodeUi::can_grab_focus() const {
    return focus_mode != FocusMode::None && get_global_visibility() && is_globally_input_enabled();
}

void NodeUi::set_focus_next(const std::weak_ptr<NodeUi> &next) {
    focus_next_ = next;
}

void NodeUi::set_focus_prev(const std::weak_ptr<NodeUi> &prev) {
    focus_prev_ = prev;
}

NodeUi *NodeUi::get_focus_next() const {
    return focus_next_.lock().get();
}

NodeUi *NodeUi::get_focus_prev() const {
    return focus_prev_.lock().get();
}

FocusManager *NodeUi::resolve_focus_manager() const {
    if (active_focus_manager_ != nullptr) {
        return active_focus_manager_;
    }
    return tree_ ? tree_->get_focus_manager() : nullptr;
}

void NodeUi::set_focused_internal(FocusManager *manager, bool new_focused, bool emit_signals) {
    if (focused == new_focused) {
        active_focus_manager_ = new_focused ? manager : nullptr;
        return;
    }

    focused = new_focused;
    active_focus_manager_ = new_focused ? manager : nullptr;

    if (!emit_signals) {
        return;
    }

    if (focused) {
        on_focus_gained();
        on_focus_entered.emit();
    } else {
        on_focus_lost();
        on_focus_released.emit();
    }
}

void NodeUi::grab_focus() {
    if (!can_grab_focus()) {
        return;
    }

    if (auto *fm = resolve_focus_manager()) {
        fm->grab_focus(this);
    } else {
        set_focused_internal(nullptr, true, true);
    }
}

void NodeUi::release_focus() {
    if (!focused) {
        return;
    }

    if (auto *fm = resolve_focus_manager()) {
        fm->release_focus(this);
    } else {
        set_focused_internal(nullptr, false, true);
    }
}

void NodeUi::set_opacity(float new_opacity) {
    opacity_ = std::clamp(new_opacity, 0.0f, 1.0f);
}

float NodeUi::get_opacity() const {
    return opacity_;
}

float NodeUi::get_global_opacity() const {
    if (parent && parent->is_ui_node()) {
        const auto *cast_parent = static_cast<const NodeUi *>(parent);
        return opacity_ * cast_parent->get_global_opacity();
    }

    return opacity_;
}

bool NodeUi::is_inside_container() const {
    return parent != nullptr && parent->is_container();
}

Vec2F NodeUi::get_max_child_min_size() const {
    Vec2F max_child_min_size;

    for (auto &child : children) {
        if (child->is_ui_node()) {
            auto cast_child = static_cast<NodeUi *>(child.get());
            max_child_min_size = max_child_min_size.max(cast_child->get_effective_minimum_size());
        }
    }

    return max_child_min_size;
}

void NodeUi::apply_anchor() {
    if (is_inside_container()) {
        return;
    }

    Vec2F parent_size;

    // If it has no parent or the parent is not a UI node, use the parent window's size for anchoring.
    if (parent && parent->is_ui_node()) {
        auto ui_parent = static_cast<NodeUi *>(parent);
        parent_size = ui_parent->get_size();
    } else if (tree_) {
        parent_size = tree_->get_view_size().to_f32();
    }

    auto minimum_size = get_effective_minimum_size();

    float center_x = (parent_size.x - minimum_size.x) * 0.5f;
    float center_y = (parent_size.y - minimum_size.y) * 0.5f;
    float right = parent_size.x - minimum_size.x;
    float bottom = parent_size.y - minimum_size.y;

    // Always shrink to minimal size when anchor is set.
    if (anchor_mode != AnchorFlag::None || size < minimum_size) {
        set_size(minimum_size);
    }

    switch (anchor_mode) {
        case AnchorFlag::None: {
            // Do nothing.
        } break;
        case AnchorFlag::TopLeft: {
            position = {0, 0};
        } break;
        case AnchorFlag::TopRight: {
            position = {right, 0};
        } break;
        case AnchorFlag::BottomRight: {
            position = {right, bottom};
        } break;
        case AnchorFlag::BottomLeft: {
            position = {0, bottom};
        } break;
        case AnchorFlag::CenterLeft: {
            position = {0, center_y};
        } break;
        case AnchorFlag::CenterRight: {
            position = {right, center_y};
        } break;
        case AnchorFlag::CenterTop: {
            position = {center_x, 0};
        } break;
        case AnchorFlag::CenterBottom: {
            position = {center_x, bottom};
        } break;
        case AnchorFlag::Center: {
            position = {center_x, center_y};
        } break;
        case AnchorFlag::LeftWide: {
            position = {0, 0};
            size = {minimum_size.x, parent_size.y};
        } break;
        case AnchorFlag::RightWide: {
            position = {right, 0};
            size = {minimum_size.x, parent_size.y};
        } break;
        case AnchorFlag::TopWide: {
            position = {0, 0};
            size = {parent_size.x, minimum_size.y};
        } break;
        case AnchorFlag::BottomWide: {
            position = {0, bottom};
            size = {parent_size.x, minimum_size.y};
        } break;
        case AnchorFlag::VCenterWide: {
            position = {0, center_y};
            size = {parent_size.x, minimum_size.y};
        } break;
        case AnchorFlag::HCenterWide: {
            position = {center_x, 0};
            size = {minimum_size.x, parent_size.y};
        } break;
        case AnchorFlag::FullRect: {
            position = {0, 0};
            size = {parent_size.x, parent_size.y};
        } break;
        case AnchorFlag::Max: {
            abort();
        }
    }
}

void NodeUi::cursor_entered() {
    on_cursor_entered.emit();
}

void NodeUi::cursor_exited() {
    on_cursor_exited.emit();
}

void NodeUi::set_anchor_flag(AnchorFlag anchor_flag) {
    if (anchor_flag == anchor_mode) {
        return;
    }

    anchor_mode = anchor_flag;
    queue_relayout();
}

AnchorFlag NodeUi::get_anchor_flag() const {
    return anchor_mode;
}

void NodeUi::set_tooltip_text(const std::string &text) {
    tooltip_text_ = text;
}

const std::string &NodeUi::get_tooltip_text() const {
    return tooltip_text_;
}

void NodeUi::when_parent_size_changed(Vec2F new_size) {
    queue_relayout();
    on_parent_size_changed.emit(new_size);
    for_each_child([this](Node *child) {
        if (child->is_ui_node()) {
            static_cast<NodeUi *>(child)->when_parent_size_changed(size);
        }
    });
}

} // namespace vecgui
