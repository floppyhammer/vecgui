#include "scene_tree.h"

#include <algorithm>
#include <execution>
#include <future>

#include "nodes/proxy_window.h"
#include "nodes/ui/popup_menu.h"
#include "servers/render_server.h"

namespace vecgui {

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

void propagate_input(GuiContext* context, Node* node, InputEvent& event) {
    if (!node->get_visibility()) {
        return;
    }

    for (auto& child : node->get_all_children_reversed()) {
#ifdef VECGUI_USE_WINDOW
        if (dynamic_cast<RenderTarget*>(child.get())) {
            continue;
        }
#endif
        if (!node->get_visibility()) {
            continue;
        }

        // Do not propagate out-of-bounds mouse input events if they are explicitly ignored.
        if (node->is_ui_node()) {
            auto ui_node = dynamic_cast<NodeUi*>(node);

            if (ui_node->get_node_type() == NodeType::ScrollContainer) {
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
                            propagate_input(context, child.get(), dummy_event);
                            continue;
                        }
                    } break;
                    default:
                        break;
                }
            }
        }

        propagate_input(context, child.get(), event);
    }

    node->input(event);
}

void input_system(GuiContext* context, Node* root, std::vector<InputEvent>& input_queue) {
    std::vector<Node*> priority_nodes;
    {
        std::vector<Node*> nodes;
        dfs_postorder_rtl_traversal(root, nodes);

        for (auto& node : nodes) {
            if (dynamic_cast<RenderTarget*>(node)) {
                priority_nodes.push_back(node);
                continue;
            }

            if (typeid(*node) == typeid(PopupMenu)) {
                priority_nodes.push_back(node);
                continue;
            }
        }
    }

    for (auto& p_node : priority_nodes) {
        if (!p_node->get_visibility()) {
            continue;
        }

        for (auto& event : input_queue) {
            if (event.window_index != p_node->get_window_index()) {
                continue;
            }

            propagate_input(context, p_node, event);
        }
    }
}

void propagate_transform(NodeUi* node, const Transform2& parent_global_transform) {
    if (node == nullptr) {
        return;
    }

    node->calc_global_transform(parent_global_transform);

    for (auto& child : node->get_all_children()) {
        if (child->is_ui_node()) {
            auto ui_child = dynamic_cast<NodeUi*>(child.get());
            propagate_transform(ui_child, node->get_global_transform());
        }
    }
}

void transform_system(Node* base) {
    if (base == nullptr) {
        return;
    }

    std::vector<Node*> nodes;
    dfs_preorder_ltr_traversal(base, nodes);

    // Collect all orphan UI nodes.
    std::vector<NodeUi*> orphan_ui_nodes;
    for (auto& node : nodes) {
        if (node->is_ui_node()) {
            // Has no parent or no UI parent.
            if (node->get_parent() == nullptr || !node->get_parent()->is_ui_node()) {
                auto ui_node = dynamic_cast<NodeUi*>(node);
                orphan_ui_nodes.push_back(ui_node);
            }
        }
    }

// There's no transform dependency between orphan UI nodes.
#if defined(__APPLE__) || defined(__ANDROID__)
    std::ranges::for_each(orphan_ui_nodes,
                          [](NodeUi* ui_node) { propagate_transform(ui_node, Pathfinder::Transform2()); });
#else
    std::for_each(std::execution::par, orphan_ui_nodes.begin(), orphan_ui_nodes.end(), [](NodeUi* ui_node) {
        propagate_transform(ui_node, Pathfinder::Transform2());
    });
#endif
}

void propagate_draw(Node* base) {
    if (base == nullptr) {
        return;
    }

    base->draw();

    base->pre_draw_children();

    for (auto& child : base->get_all_children()) {
        if (!child->get_visibility()) {
            continue;
        }
        // Don't propagate to RenderTargets (Sub-windows) as we'll handle them differently.
        if (dynamic_cast<RenderTarget*>(child.get())) {
            continue;
        }
        if (dynamic_cast<PopupMenu*>(child.get())) {
            continue;
        }

        propagate_draw(child.get());
    }

    base->post_draw_children();
}

void calc_minimum_size(Node* base) {
    std::vector<Node*> nodes;
    dfs_postorder_ltr_traversal(base, nodes);

    for (auto& node : nodes) {
        if (node->is_ui_node()) {
            auto ui_node = dynamic_cast<NodeUi*>(node);
            if (ui_node->is_layout_dirty()) {
                ui_node->calc_minimum_size();
            }
        }
    }
}

void layout_system(Node* base) {
    std::vector<Node*> nodes;
    dfs_preorder_ltr_traversal(base, nodes);

    for (auto& node : nodes) {
        if (node->is_ui_node()) {
            auto ui_node = dynamic_cast<NodeUi*>(node);
            if (ui_node->is_layout_dirty()) {
                ui_node->apply_anchor();
                ui_node->adjust_layout();
                ui_node->clear_layout_dirty();
            }
        }
    }
}

void SceneTree::process(double dt) {
    if (root == nullptr) {
        return;
    }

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

    // Get pending children ready.
    root->flush_pending_children();

    // OpenGL calls in input callbacks cannot be made from another thread.
    input_system(context, root.get(), context->input_server->input_queue);

    // Update from-back-to-front.
    std::vector<Node*> nodes;
    dfs_preorder_ltr_traversal(root.get(), nodes);
    for (auto& node : nodes) {
        if (!node->ready_) {
            continue;
        }
        node->update(dt);
    }

    // Run calc_minimum_size() depth-first.
    calc_minimum_size(root.get());

    // Adjust container layouts.
    layout_system(root.get());

    // Update global transform for each node.
    transform_system(root.get());

    for (auto& node : nodes) {
        if (!node->ready_) {
            continue;
        }
        node->after_update(dt);
    }
}

bool SceneTree::render() const {
    // Collect all render targets.
    std::vector<RenderTarget*> sub_targets;
    {
        std::vector<Node*> nodes;
        dfs_preorder_ltr_traversal(root.get(), nodes);
        for (auto& node : nodes) {
            if (auto rt = dynamic_cast<RenderTarget*>(node)) {
                sub_targets.push_back(rt);
            }
        }
    }

    // Draw all targets.
    for (const auto& target : sub_targets) {
        if (!target->get_visibility()) {
            continue;
        }

        // Get all pop menus that belong to this target.
        std::vector<PopupMenu*> popup_menus;
        {
            std::vector<Node*> nodes;
            dfs_preorder_ltr_traversal(target, nodes);
            for (auto& node : nodes) {
                if (typeid(*node) == typeid(PopupMenu)) {
                    auto popup_menu = dynamic_cast<PopupMenu*>(node);
                    popup_menus.push_back(popup_menu);
                }
            }
        }

        target->pre_draw_propagation();

        // Collect renderable objects
        propagate_draw(target);

        // Draw popup menus
        for (const auto& m : popup_menus) {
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
