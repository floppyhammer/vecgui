#include "scene_tree.h"

#include "nodes/proxy_window.h"
#include "nodes/ui/popup_menu.h"
#include "servers/render_server.h"

namespace vecgui {

void build_preorder_ltr(Node* base, std::vector<Node*>& out_preorder, std::vector<Node*>& work_stack) {
    out_preorder.clear();
    if (base == nullptr) {
        return;
    }

    work_stack.clear();
    work_stack.push_back(base);

    while (!work_stack.empty()) {
        Node* current = work_stack.back();
        work_stack.pop_back();

        out_preorder.push_back(current);

        // Push children in reverse order so embedded_children then normal children are popped left-to-right.
        current->for_each_child_reversed([&work_stack](Node* child) { work_stack.push_back(child); });
    }
}

namespace {

void collect_popup_menus_iterative(Node* target,
                                   std::vector<PopupMenu*>& popup_menus,
                                   std::vector<Node*>& work_stack) {
    popup_menus.clear();
    if (target == nullptr) {
        return;
    }

    work_stack.clear();
    work_stack.push_back(target);

    while (!work_stack.empty()) {
        Node* current = work_stack.back();
        work_stack.pop_back();

        if (current->get_node_type() == NodeType::PopupMenu) {
            popup_menus.push_back(static_cast<PopupMenu*>(current));
        }

        current->for_each_child_reversed([&work_stack](Node* child) { work_stack.push_back(child); });
    }
}

void propagate_input(GuiContext* context,
                     Node* node,
                     InputEvent& event,
                     std::vector<std::shared_ptr<Node>>& child_stack) {
    if (!node->get_visibility()) {
        return;
    }

    // Snapshot children into a reusable stack buffer (embedded_children then children, iterated in reverse)
    // to preserve lifetime and mutation safety if an input callback modifies children, without heap churn.
    const size_t base_index = child_stack.size();
    const auto& embedded = node->get_embedded_children_ref();
    const auto& children = node->get_children_ref();
    child_stack.insert(child_stack.end(), embedded.begin(), embedded.end());
    child_stack.insert(child_stack.end(), children.begin(), children.end());
    const size_t end_index = child_stack.size();

    for (size_t i = end_index; i > base_index; --i) {
        Node* child = child_stack[i - 1].get();
#ifdef VECGUI_USE_WINDOW
        if (child->is_render_target()) {
            continue;
        }
#endif
        if (!node->get_visibility()) {
            continue;
        }

        // Do not propagate out-of-bounds mouse input events if they are explicitly ignored.
        if (node->get_node_type() == NodeType::ScrollContainer) {
            auto* ui_node = static_cast<NodeUi*>(node);

            // Intercept out-of-scope mouse input events.
            auto global_position = ui_node->get_global_position();

            auto active_rect = RectF(global_position, global_position + ui_node->get_size());

            switch (event.type) {
                case InputEventType::MouseMotion:
                case InputEventType::MouseButton:
                case InputEventType::MouseScroll: {
                    if (!active_rect.contains_point(context->input_server->cursor_position)) {
                        // todo: send an unfocus signal
                        InputEvent dummy_event = event; // Copy
                        dummy_event.consumed = false;
                        dummy_event.type = InputEventType::MouseMotion;
                        dummy_event.args.mouse_motion.position = {-99999, -99999};
                        propagate_input(context, child, dummy_event, child_stack);
                        continue;
                    }
                } break;
                default:
                    break;
            }
        }

        propagate_input(context, child, event, child_stack);
    }

    child_stack.resize(base_index);

    node->input(event);
}

} // namespace

SceneTree::SceneTree(GuiContext* context, Vec2I primary_window_size) : context(context) {
#ifdef VECGUI_USE_WINDOW
    auto primary_window = std::make_shared<ProxyWindow>(primary_window_size, 0);
    primary_window->name = "Primary window";
    root = primary_window;
    root->set_tree_recursive(this);
#else
    Logger::error("You are creating a windowed scene tree without a window system!");
#endif
}

SceneTree::SceneTree(GuiContext* context) : context(context) {
    // In headless mode, we use a generic RenderTarget as the root.
    root = std::make_shared<RenderTarget>(Vec2I{1, 1});
    root->name = "Root";
    root->set_tree_recursive(this);
}

void propagate_draw(Node* base) {
    if (base == nullptr) {
        return;
    }

    base->draw();

    base->pre_draw_children();

    base->for_each_child([](Node* child) {
        if (!child->get_visibility()) {
            return;
        }
        // Don't propagate to RenderTargets (Sub-windows) as we'll handle them differently.
        if (child->is_render_target()) {
            return;
        }
        if (child->get_node_type() == NodeType::PopupMenu) {
            return;
        }

        propagate_draw(child);
    });

    base->post_draw_children();
}

void SceneTree::defer_release(std::shared_ptr<Node> node) {
    if (in_process_ && node != nullptr) {
        deferred_release_pool_.push_back(std::move(node));
    }
}

void SceneTree::flush_tree_pending_children() {
    if (root == nullptr) {
        return;
    }

    work_stack_.clear();
    work_stack_.push_back(root.get());

    while (!work_stack_.empty()) {
        Node* current = work_stack_.back();
        work_stack_.pop_back();

        current->flush_self_pending();

        current->for_each_child_reversed([this](Node* child) { work_stack_.push_back(child); });
    }
}

void SceneTree::ensure_preorder_cache() const {
    if (!topology_dirty_) {
        return;
    }

    build_preorder_ltr(root.get(), preorder_nodes_, work_stack_);
    topology_dirty_ = false;
}

void SceneTree::process(double dt) {
    if (root == nullptr) {
        return;
    }

    in_process_ = true;

#if defined(VECGUI_USE_WINDOW)
    auto primary_window = get_primary_window();
    if (primary_window && primary_window->get_resize_flag()) {
        std::ostringstream ss;
        ss << "Notify window resizing: physical size " << primary_window->get_physical_size() << " | logical size "
           << primary_window->get_logical_size() << std::endl;

        Logger::info(ss.str(), "vecgui");
        notify_primary_window_size_changed(primary_window->get_logical_size());
        root->set_size(primary_window->get_logical_size());

        primary_window->clear_resize_flag();
    }
#endif

    // 1. Flush pending children iteratively only when new children were queued.
    if (has_pending_children_) {
        has_pending_children_ = false;
        flush_tree_pending_children();
    }

    ensure_preorder_cache();

    // 2. Input dispatch (reverse of preorder LTR == exact postorder RTL for priority nodes).
    auto& input_queue = context->input_server->input_queue;
    if (!input_queue.empty()) {
        priority_nodes_buffer_.clear();
        for (auto it = preorder_nodes_.rbegin(); it != preorder_nodes_.rend(); ++it) {
            Node* node = *it;
            if (node->is_render_target() || node->get_node_type() == NodeType::PopupMenu) {
                priority_nodes_buffer_.push_back(node);
            }
        }

        for (Node* p_node : priority_nodes_buffer_) {
            if (p_node->tree_ != this || !p_node->get_visibility()) {
                continue;
            }

            for (auto& event : input_queue) {
                if (event.window_index != p_node->get_window_index()) {
                    continue;
                }

                propagate_input(context, p_node, event, input_child_stack_);
            }
        }

        ensure_preorder_cache();
    }

    // 3. Update (flat forward preorder LTR).
    for (Node* node : preorder_nodes_) {
        if (node->tree_ == this && node->ready_) {
            node->update(dt);
        }
    }
    ensure_preorder_cache();

    // 4. Calculate minimum size bottom-up (flat reverse preorder LTR).
    for (auto it = preorder_nodes_.rbegin(); it != preorder_nodes_.rend(); ++it) {
        Node* node = *it;
        if (node->tree_ == this && node->is_ui_node()) {
            auto* ui_node = static_cast<NodeUi*>(node);
            if (ui_node->is_layout_dirty()) {
                ui_node->calc_minimum_size();
            }
        }
    }

    // 5. Adjust container & anchor layouts top-down (flat forward preorder LTR).
    for (Node* node : preorder_nodes_) {
        if (node->tree_ == this && node->is_ui_node()) {
            auto* ui_node = static_cast<NodeUi*>(node);
            if (ui_node->is_layout_dirty()) {
                ui_node->apply_anchor();
                ui_node->adjust_layout();
                ui_node->clear_layout_dirty();
            }
        }
    }

    // 6. Update global transform top-down (flat forward preorder LTR).
    for (Node* node : preorder_nodes_) {
        if (node->tree_ == this && node->is_ui_node()) {
            auto* ui_node = static_cast<NodeUi*>(node);
            Node* parent = ui_node->get_parent();
            if (parent != nullptr && parent->is_ui_node()) {
                ui_node->calc_global_transform(static_cast<NodeUi*>(parent)->get_global_transform());
            } else {
                ui_node->calc_global_transform(Pathfinder::Transform2());
            }
        }
    }

    // 7. Post-layout update (flat forward preorder LTR).
    for (Node* node : preorder_nodes_) {
        if (node->tree_ == this && node->ready_) {
            node->after_update(dt);
        }
    }

    in_process_ = false;
    deferred_release_pool_.clear();
}

bool SceneTree::render() const {
    ensure_preorder_cache();

    // Collect all render targets from cached flat preorder list.
    render_targets_buffer_.clear();
    for (Node* node : preorder_nodes_) {
        if (node->is_render_target()) {
            render_targets_buffer_.push_back(static_cast<RenderTarget*>(node));
        }
    }

    // Draw all targets.
    for (auto* target : render_targets_buffer_) {
        if (!target->get_visibility()) {
            continue;
        }

        // Get all pop menus that belong to this target iteratively.
        collect_popup_menus_iterative(target, popup_menus_buffer_, work_stack_);

        target->pre_draw_propagation();

        // Collect renderable objects
        propagate_draw(target);

        // Draw popup menus
        for (auto* m : popup_menus_buffer_) {
            if (!m->get_visibility()) {
                continue;
            }

            propagate_draw(m);
        }

        // Submit render commands
        target->post_draw_propagation();
    }

#if defined(VECGUI_USE_WINDOW)
    auto primary_window = get_primary_window();
    bool should_close = primary_window ? primary_window->should_close() : false;

    return should_close || quited;
#else
    return quited;
#endif
}

void SceneTree::notify_primary_window_size_changed(Vec2I new_size) const {
    root->when_parent_size_changed(new_size.to_f32());
}

std::shared_ptr<Node> SceneTree::get_root() const {
    return std::static_pointer_cast<Node>(root);
}

void SceneTree::quit() {
    quited = true;
}

std::shared_ptr<Pathfinder::Window> SceneTree::get_primary_window() const {
#if defined(VECGUI_USE_WINDOW)
    if (auto proxy_window = std::dynamic_pointer_cast<ProxyWindow>(root)) {
        return proxy_window->get_raw_window();
    }
#endif
    return nullptr;
}

Vec2I SceneTree::get_view_size() const {
    if (!root) {
        return Vec2I{0, 0};
    }
    return root->get_size();
}

float SceneTree::get_dpi_scale() const {
    if (!root) {
        return 1.0f;
    }
    return root->get_dpi_scale();
}

} // namespace vecgui
