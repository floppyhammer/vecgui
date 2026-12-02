#include <cmath>
#include <iostream>
#include <memory>

#include "vecgui/common/signal.h"
#include "vecgui/nodes/node.h"
#include "vecgui/nodes/ui/button/button.h"
#include "vecgui/nodes/ui/button/menu_button.h"
#include "vecgui/nodes/ui/container/collapse_container.h"
#include "vecgui/nodes/ui/container/tab_container.h"
#include "vecgui/nodes/ui/label.h"
#include "vecgui/nodes/ui/panel.h"
#include "vecgui/nodes/ui/popup_menu.h"
#include "vecgui/nodes/ui/progress_bar.h"
#include "vecgui/nodes/ui/slider.h"
#include "vecgui/nodes/ui/tab_bar.h"
#include "vecgui/nodes/ui/text_edit.h"
#include "vecgui/nodes/ui/tree.h"
#include "vecgui/resources/default_resource.h"
#include "vecgui/scene_tree.h"

using namespace vecgui;

#define EXPECT_TRUE(cond)                                                                                          \
    do {                                                                                                           \
        if (!(cond)) {                                                                                             \
            std::cerr << "Assertion failed at " << __FILE__ << ":" << __LINE__ << " -> " << #cond << std::endl;   \
            std::abort();                                                                                          \
        }                                                                                                          \
    } while (0)

#define EXPECT_FALSE(cond) EXPECT_TRUE(!(cond))
#define EXPECT_EQ(a, b) EXPECT_TRUE((a) == (b))

namespace {

void test_node_ownership_reparent_and_pending() {
    auto parent_a = std::make_shared<Node>();
    auto parent_b = std::make_shared<Node>();
    auto child = std::make_shared<Node>();

    // Same-frame add_child to two parents only attaches to the first flushed parent
    parent_a->add_child(child);
    parent_b->add_child(child);
    parent_a->flush_pending_children();
    parent_b->flush_pending_children();
    EXPECT_EQ(child->get_parent(), parent_a.get());
    EXPECT_EQ(parent_a->get_children_ref().size(), 1u);
    EXPECT_TRUE(parent_b->get_children_ref().empty());

    // Direct add_child on already-parented node is rejected
    parent_b->add_child(child);
    parent_b->flush_pending_children();
    EXPECT_EQ(child->get_parent(), parent_a.get());
    EXPECT_TRUE(parent_b->get_children_ref().empty());

    // Cycle is rejected
    child->add_child(parent_a);
    child->flush_pending_children();
    EXPECT_TRUE(child->get_children_ref().empty());

    // Explicit reparent works and rejects cycles/null/self/embedded
    EXPECT_FALSE(parent_a->reparent(child));
    EXPECT_FALSE(child->reparent(child));
    EXPECT_FALSE(child->reparent(nullptr));
    EXPECT_TRUE(child->reparent(parent_b));
    EXPECT_TRUE(parent_a->get_children_ref().empty());
    parent_b->flush_pending_children();
    EXPECT_EQ(child->get_parent(), parent_b.get());

    // remove_child(shared_ptr) and remove_all_children() handle pending_children
    auto pending_node = std::make_shared<Node>();
    parent_a->add_child(pending_node);
    EXPECT_TRUE(parent_a->remove_child(pending_node));
    parent_a->flush_pending_children();
    EXPECT_TRUE(parent_a->get_children_ref().empty());

    parent_a->add_child(pending_node);
    parent_a->remove_all_children();
    parent_a->flush_pending_children();
    EXPECT_TRUE(parent_a->get_children_ref().empty());

    // detach() on committed node
    child->detach();
    EXPECT_EQ(child->get_parent(), nullptr);
    EXPECT_TRUE(parent_b->get_children_ref().empty());

    // when_subtree_changed / on_subtree_changed propagates branch -> root
    auto root = std::make_shared<Node>();
    auto mid = std::make_shared<Node>();
    auto leaf = std::make_shared<Node>();
    int root_hits = 0;
    int mid_hits = 0;
    SignalConnectionId c1 = root->on_subtree_changed.connect([&] { ++root_hits; });
    SignalConnectionId c2 = mid->on_subtree_changed.connect([&] { ++mid_hits; });

    root->add_child(mid);
    root->flush_pending_children();
    EXPECT_EQ(root_hits, 1);
    mid->add_child(leaf);
    root->flush_pending_children();
    EXPECT_EQ(root_hits, 2);
    EXPECT_EQ(mid_hits, 1);
    EXPECT_TRUE(mid->remove_child(leaf));
    EXPECT_EQ(root_hits, 3);
    EXPECT_EQ(mid_hits, 2);

    root->on_subtree_changed.disconnect(c1);
    mid->on_subtree_changed.disconnect(c2);
}

void test_signal_and_widget_lifetimes() {
    Signal<int> sig;
    int sum = 0;

    EXPECT_EQ(sig.connect(nullptr), 0u);
    EXPECT_FALSE(sig.disconnect(0));

    SignalConnectionId conn_id = sig.connect([&](int v) { sum += v; });
    EXPECT_TRUE(conn_id != 0u);
    EXPECT_EQ(sig.slot_count(), 1u);
    sig(4);
    EXPECT_EQ(sum, 4);
    EXPECT_TRUE(sig.disconnect(conn_id));
    EXPECT_FALSE(sig.disconnect(conn_id));
    EXPECT_TRUE(sig.empty());
    sig.emit(10);
    EXPECT_EQ(sum, 4);

    // Mid-emit disconnect_all / connect safely works via slots snapshot
    Signal<> snap_sig;
    int calls = 0;
    SignalConnectionId id1 = 0;
    SignalConnectionId id2 = 0;
    id1 = snap_sig.connect([&] {
        ++calls;
        snap_sig.disconnect(id1);
        id2 = snap_sig.connect([&] { ++calls; });
    });
    snap_sig.emit();
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(snap_sig.slot_count(), 1u);
    snap_sig.emit();
    EXPECT_EQ(calls, 2);
    snap_sig.disconnect_all();
    EXPECT_TRUE(snap_sig.empty());

    // Widgets & TreeItem survive child outliving parent without UAF
    std::shared_ptr<Button> tab_btn;
    {
        auto tab_bar = std::make_shared<TabBar>();
        tab_bar->add_tab("A");
        tab_bar->flush_pending_children();
        tab_btn = std::dynamic_pointer_cast<Button>(
            tab_bar->get_embedded_children_ref()[0]->get_children_ref()[0]->get_child(0));
    }
    tab_btn->on_toggled.emit(true);

    std::shared_ptr<PopupMenu> menu;
    {
        auto menu_btn = std::make_shared<MenuButton>();
        menu = menu_btn->get_popup_menu().lock();
        menu->create_item("Item");
    }
    menu->on_item_selected.emit(0);

    std::shared_ptr<TabBar> tab_bar;
    {
        auto tab_container = std::make_shared<TabContainer>();
        tab_bar = tab_container->get_tab_bar();
    }
    tab_bar->on_tab_changed.emit(0);

    std::shared_ptr<Node> collapse_btn;
    {
        DefaultResource default_res;
        default_res.set_default_theme(std::make_shared<Theme>());
        GuiContext ctx;
        ctx.default_resource = &default_res;
        SceneTree tree(&ctx);
        auto collapse = std::make_shared<CollapseContainer>(CollapseButtonType::Default);
        tree.get_root()->add_child(collapse);
        tree.process(0.016);
        collapse_btn = collapse->get_embedded_children_ref()[0];
    }
    std::dynamic_pointer_cast<Button>(collapse_btn)->on_toggled.emit(true);

    SceneTree tree(nullptr);
    auto ui_tree = std::make_shared<Tree>();
    tree.get_root()->add_child(ui_tree);
    tree.process(0.016);

    auto r1 = ui_tree->create_item(nullptr, "R1");
    auto c1 = ui_tree->create_item(r1, "C1");
    ui_tree->selected_item = c1.get();
    tree.process(0.016);
    auto r1_btn = std::dynamic_pointer_cast<Button>(ui_tree->get_embedded_children_ref()[0]->get_child(0));
    auto r2 = ui_tree->create_item(nullptr, "R2");
    EXPECT_EQ(ui_tree->selected_item, nullptr);
    r1.reset();
    c1.reset();
    r1_btn->on_triggered.emit();
}

void test_opacity_propagation() {
    auto near = [](float a, float b) { return std::abs(a - b) < 1e-5f; };

    SceneTree tree(nullptr);

    auto root_panel = std::make_shared<Panel>();
    EXPECT_TRUE(near(root_panel->get_opacity(), 1.0f));
    EXPECT_TRUE(near(root_panel->get_global_opacity(), 1.0f));

    // Opacity is clamped to [0.0f, 1.0f].
    root_panel->set_opacity(-0.5f);
    EXPECT_TRUE(near(root_panel->get_opacity(), 0.0f));
    root_panel->set_opacity(1.5f);
    EXPECT_TRUE(near(root_panel->get_opacity(), 1.0f));

    root_panel->set_opacity(0.5f);
    tree.get_root()->add_child(root_panel);
    tree.process(0.016);

    // Root UI node (parent is RenderTarget, not a UI node) preserves its own opacity.
    EXPECT_TRUE(near(root_panel->get_opacity(), 0.5f));
    EXPECT_TRUE(near(root_panel->get_global_opacity(), 0.5f));

    // Child UI node multiplies with parent UI node's opacity.
    auto child_btn = std::make_shared<Button>();
    child_btn->set_opacity(0.5f);
    root_panel->add_child(child_btn);
    tree.process(0.016);

    EXPECT_TRUE(near(child_btn->get_opacity(), 0.5f));
    EXPECT_TRUE(near(child_btn->get_global_opacity(), 0.25f));

    // Embedded child (Button -> MarginContainer -> HBoxContainer -> Label) inherits Button's global opacity.
    auto label = std::dynamic_pointer_cast<Label>(
        child_btn->get_embedded_children_ref()[0]->get_children_ref()[0]->get_children_ref()[1]);
    EXPECT_TRUE(label != nullptr);
    EXPECT_TRUE(near(label->get_opacity(), 1.0f));
    EXPECT_TRUE(near(label->get_global_opacity(), 0.25f));

    // Non-UI Node breaks UI opacity inheritance (e.g. MenuButton -> Node -> PopupMenu).
    auto non_ui = std::make_shared<Node>();
    auto isolated_panel = std::make_shared<Panel>();
    isolated_panel->set_opacity(0.75f);
    root_panel->add_child(non_ui);
    non_ui->add_child(isolated_panel);
    tree.process(0.016);
    EXPECT_TRUE(near(isolated_panel->get_global_opacity(), 0.75f));
}

} // namespace

int main() {
    test_node_ownership_reparent_and_pending();
    test_signal_and_widget_lifetimes();
    test_opacity_propagation();
    std::cout << "All ownership and signal lifecycle tests passed!" << std::endl;
    return 0;
}
