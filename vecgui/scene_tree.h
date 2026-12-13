#pragma once

#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include "common/context.h"
#include "nodes/node.h"
#include "nodes/render_target.h"
#include "nodes/ui/button/button.h"
#include "nodes/ui/tooltip.h"
#include "servers/focus_manager.h"

namespace Pathfinder {
class Window;
}

namespace vecgui {

/// Build a left-to-right preorder node list iteratively using an explicit work stack (zero recursion).
void build_preorder_ltr(Node* base, std::vector<Node*>& out_preorder, std::vector<Node*>& work_stack);

void propagate_draw(Node* base);

/// Processing order: Input -> Update -> Draw.
class SceneTree {
    friend class App;

public:
    SceneTree(GuiContext* context, Vec2I primary_window_size);

    explicit SceneTree(GuiContext* context);

    ~SceneTree();

    void process(double dt);

    bool render() const;

    std::shared_ptr<Node> get_root() const;

    void notify_primary_window_size_changed(Vec2I new_size) const;

    void quit();

    std::shared_ptr<Pathfinder::Window> get_primary_window() const;

    Vec2I get_view_size() const;

    float get_dpi_scale() const;

    GuiContext* get_context() const {
        return context;
    }

    FocusManager* get_focus_manager() const;

    Tooltip* get_tooltip() const {
        return tooltip_.get();
    }

    void set_tooltip_delay(float delay_seconds);

    float get_tooltip_delay() const;

    const std::vector<Node*>& get_preorder_nodes() const;

    void mark_topology_dirty() {
        topology_dirty_ = true;
    }

    void mark_pending_children() {
        has_pending_children_ = true;
    }

    void defer_release(std::shared_ptr<Node> node);

private:
    struct InputDispatchItem {
        Node* node = nullptr;
        int32_t event_index = -1; // -1 refers to the original event; >= 0 indexes into `clipped_events_buffer_`.
    };

    void init_focus_manager();

    void init_tooltip();

    void update_tooltip_for_motion(uint8_t window_index, Vec2F cursor_pos);

    void flush_tree_pending_children();

    void ensure_preorder_cache() const;

    void dispatch_input_flattened(Node* base, InputEvent& event);

    /// Primary render target (can be a window or a generic target)
    std::shared_ptr<RenderTarget> root;

    GuiContext* context = nullptr;

    std::unique_ptr<FocusManager> fallback_focus_manager_;

    std::shared_ptr<Tooltip> tooltip_;

    bool quited = false;

    mutable bool topology_dirty_ = true;
    bool has_pending_children_ = true;
    bool in_process_ = false;

    /// Persistent flattened preorder node list and explicit work stack (zero recursion, reused across passes & frames).
    mutable std::vector<Node*> preorder_nodes_;
    mutable std::vector<Node*> work_stack_;

    /// Reusable scratch buffers to eliminate per-frame heap allocations.
    std::vector<Node*> priority_nodes_buffer_;
    std::vector<std::shared_ptr<Node>> deferred_release_pool_;
    mutable std::vector<RenderTarget*> render_targets_buffer_;
    mutable std::vector<std::pair<Node*, bool>> render_target_work_stack_;
    mutable std::vector<Node*> overlay_nodes_buffer_;
    // Input buffers.
    std::vector<InputDispatchItem> input_dispatch_buffer_;
    std::vector<InputDispatchItem> input_work_stack_;
    std::vector<InputEvent> clipped_events_buffer_;
};

} // namespace vecgui
