#include "scene_tree.h"

#include "nodes/proxy_window.h"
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

void collect_overlays_iterative(Node* target, std::vector<Node*>& overlays, std::vector<Node*>& work_stack) {
    overlays.clear();
    if (target == nullptr) {
        return;
    }

    work_stack.clear();
    work_stack.push_back(target);

    while (!work_stack.empty()) {
        Node* current = work_stack.back();
        work_stack.pop_back();

        if (current->is_top_level_overlay()) {
            overlays.push_back(current);
        }

        current->for_each_child_reversed([&work_stack](Node* child) {
            if (child->is_render_target()) {
                return;
            }
            work_stack.push_back(child);
        });
    }
}

void collect_render_targets_postorder(Node* base,
                                      std::vector<RenderTarget*>& out_targets,
                                      std::vector<std::pair<Node*, bool>>& work_stack) {
    out_targets.clear();
    if (base == nullptr) {
        return;
    }

    work_stack.clear();
    work_stack.emplace_back(base, false);

    while (!work_stack.empty()) {
        auto [current, visited] = work_stack.back();
        work_stack.pop_back();

        if (visited) {
            if (current->is_render_target()) {
                out_targets.push_back(static_cast<RenderTarget*>(current));
            }
            continue;
        }

        work_stack.emplace_back(current, true);
        current->for_each_child_reversed([&work_stack](Node* child) { work_stack.emplace_back(child, false); });
    }
}

bool is_visible_in_subtree(const Node* node, const Node* subtree_root) {
    for (const Node* cur = node; cur != nullptr; cur = cur->get_parent()) {
        if (!cur->get_visibility()) {
            return false;
        }
        if (cur == subtree_root) {
            return true;
        }
    }
    return false;
}

} // namespace

SceneTree::SceneTree(GuiContext* context, Vec2I primary_window_size) : context(context) {
    init_focus_manager();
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
    init_focus_manager();
    // In headless mode, we use a generic RenderTarget as the root.
    root = std::make_shared<RenderTarget>(Vec2I{1, 1});
    root->name = "Root";
    root->set_tree_recursive(this);
}

SceneTree::~SceneTree() {
    if (auto* fm = get_focus_manager()) {
        fm->clear_focus();
    }
    if (root) {
        root->set_tree_recursive(nullptr);
        root.reset();
    }
    if (context && fallback_focus_manager_ && context->focus_manager == fallback_focus_manager_.get()) {
        context->focus_manager = nullptr;
    }
}

void SceneTree::init_focus_manager() {
    if (context == nullptr || context->focus_manager == nullptr) {
        fallback_focus_manager_ = std::make_unique<FocusManager>();
        if (context != nullptr) {
            context->focus_manager = fallback_focus_manager_.get();
        }
    }
}

FocusManager* SceneTree::get_focus_manager() const {
    if (context != nullptr && context->focus_manager != nullptr) {
        return context->focus_manager;
    }
    return fallback_focus_manager_.get();
}

const std::vector<Node*>& SceneTree::get_preorder_nodes() const {
    ensure_preorder_cache();
    return preorder_nodes_;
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
        if (child->is_top_level_overlay()) {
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

void SceneTree::dispatch_input_flattened(Node* base, InputEvent& event) {
    if (base == nullptr || base->tree_ != this || !base->get_visibility()) {
        return;
    }

    input_dispatch_buffer_.clear();
    input_work_stack_.clear();
    clipped_events_buffer_.clear();

    // 1. Iterative pre-order LTR pass: evaluate top-down `filter_child_input` clipping and flatten eligible nodes.
    input_work_stack_.push_back({base, -1});

    while (!input_work_stack_.empty()) {
        const InputDispatchItem current = input_work_stack_.back();
        input_work_stack_.pop_back();

        Node* node = current.node;
        input_dispatch_buffer_.push_back(current);

        const InputEvent& active_event =
            (current.event_index < 0) ? event : clipped_events_buffer_[static_cast<size_t>(current.event_index)];

        InputEvent replacement_event;
        const ChildInputFilterResult clip_result =
            node->filter_child_input(context, active_event, replacement_event);

        if (clip_result == ChildInputFilterResult::Block) {
            continue;
        }

        int32_t child_event_index = current.event_index;
        if (clip_result == ChildInputFilterResult::Replace) {
            child_event_index = static_cast<int32_t>(clipped_events_buffer_.size());
            clipped_events_buffer_.push_back(replacement_event);
        }

        // Push children in reverse order so embedded_children then normal children are popped left-to-right.
        node->for_each_child_reversed([this, child_event_index](Node* child) {
            if (!child->get_visibility()) {
                return;
            }
#ifdef VECGUI_USE_WINDOW
            if (child->is_render_target()) {
                return;
            }
#endif
            if (child->is_top_level_overlay()) {
                return;
            }
            input_work_stack_.push_back({child, child_event_index});
        });
    }

    // 2. Flat reverse pass (reverse of pre-order LTR == exact post-order RTL: front-most children before parents).
    // Raw `Node*` lifetime is guaranteed by `in_process_` + `deferred_release_pool_`.
    for (auto it = input_dispatch_buffer_.rbegin(); it != input_dispatch_buffer_.rend(); ++it) {
        Node* node = it->node;
        if (node->tree_ != this || !is_visible_in_subtree(node, base)) {
            continue;
        }

        InputEvent& target_event =
            (it->event_index < 0) ? event : clipped_events_buffer_[static_cast<size_t>(it->event_index)];

        if (!node->is_globally_input_enabled()) {
            if (node->is_ui_node()) {
                auto* ui_node = static_cast<NodeUi*>(node);
                if (ui_node->get_mouse_filter() == MouseFilter::Stop) {
                    if (!target_event.pointer_clipped && target_event.type == InputEventType::MouseMotion &&
                        ui_node->has_point(target_event.args.mouse_motion.position)) {
                        target_event.consumed = true;
                    } else if (!target_event.pointer_clipped && target_event.type == InputEventType::MouseButton &&
                               target_event.args.mouse_button.pressed &&
                               ui_node->has_point(target_event.args.mouse_button.position)) {
                        target_event.consumed = true;
                    }
                }
            }
            continue;
        }

        node->input(target_event);
    }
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

    FocusManager* focus_manager = get_focus_manager();
    if (focus_manager != nullptr) {
        focus_manager->validate_focus();
    }

    // 2. Input dispatch (flattened pre-order clipping + reverse post-order RTL dispatch).
    if (context != nullptr && context->input_server != nullptr) {
        auto& input_queue = context->input_server->input_queue;
        if (!input_queue.empty()) {
            for (auto& event : input_queue) {
                ensure_preorder_cache();
                priority_nodes_buffer_.clear();
                for (auto it = preorder_nodes_.rbegin(); it != preorder_nodes_.rend(); ++it) {
                    Node* node = *it;
                    if (node->is_render_target() || node->is_top_level_overlay()) {
                        priority_nodes_buffer_.push_back(node);
                    }
                }

                const bool is_pointer_press =
                    (event.type == InputEventType::MouseButton && event.args.mouse_button.pressed);
                if (is_pointer_press && focus_manager != nullptr) {
                    focus_manager->begin_pointer_press();
                }

                for (Node* p_node : priority_nodes_buffer_) {
                    if (p_node->tree_ != this || !p_node->get_visibility()) {
                        continue;
                    }
                    if (event.window_index != p_node->get_window_index()) {
                        continue;
                    }

                    dispatch_input_flattened(p_node, event);
                }

                if (is_pointer_press && focus_manager != nullptr) {
                    focus_manager->end_pointer_press(event.window_index);
                }

                if (!event.consumed && focus_manager != nullptr) {
                    ensure_preorder_cache();
                    focus_manager->handle_unhandled_input(this, context->input_server, event);
                }
            }

            ensure_preorder_cache();
        }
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

    if (focus_manager != nullptr) {
        focus_manager->validate_focus();
    }

    in_process_ = false;
    deferred_release_pool_.clear();
}

bool SceneTree::render() const {
    if (root != nullptr) {
        if (context != nullptr && context->render_context != nullptr) {
            auto device = context->render_context->get_device();
            auto queue = context->render_context->get_queue();
            if (device && queue) {
                device->begin_frame();
                queue->begin_frame(device->get_current_frame_index());
            }
        }

        // Collect all render targets in post-order (children before parents, left-to-right among siblings)
        // so offscreen RenderTargets and child windows are rendered before their parent/root target.
        collect_render_targets_postorder(root.get(), render_targets_buffer_, render_target_work_stack_);

        // Draw all targets.
        for (auto* target : render_targets_buffer_) {
            if (!target->get_visibility()) {
                continue;
            }

            // Get all top-level overlays (e.g. PopupMenu) that belong to this target iteratively.
            collect_overlays_iterative(target, overlay_nodes_buffer_, work_stack_);

            target->pre_draw_propagation();

            // Collect renderable objects
            propagate_draw(target);

            // Draw overlays on top
            for (auto* overlay : overlay_nodes_buffer_) {
                if (!overlay->get_visibility()) {
                    continue;
                }

                propagate_draw(overlay);
            }

            // Submit render commands
            target->post_draw_propagation();
        }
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
