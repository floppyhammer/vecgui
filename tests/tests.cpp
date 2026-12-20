#include <cmath>
#include <iostream>
#include <memory>

#include "vecgui/common/signal.h"
#include "vecgui/nodes/node.h"
#include "vecgui/nodes/ui/button/button.h"
#include "vecgui/nodes/ui/button/menu_button.h"
#include "vecgui/nodes/ui/button/option_button.h"
#include "vecgui/nodes/ui/container/box_container.h"
#include "vecgui/nodes/ui/container/collapse_container.h"
#include "vecgui/nodes/ui/container/grid_container.h"
#include "vecgui/nodes/ui/container/margin_container.h"
#include "vecgui/nodes/ui/container/scroll_container.h"
#include "vecgui/nodes/ui/container/tab_container.h"
#include "vecgui/servers/translation_server.h"
#include "vecgui/nodes/ui/label.h"
#include "vecgui/nodes/ui/line_edit.h"
#include "vecgui/nodes/ui/menu_bar.h"
#include "vecgui/nodes/ui/panel.h"
#include "vecgui/nodes/ui/popup.h"
#include "vecgui/nodes/ui/popup_menu.h"
#include "vecgui/nodes/ui/progress_bar.h"
#include "vecgui/nodes/ui/slider.h"
#include "vecgui/nodes/ui/tab_bar.h"
#include "vecgui/nodes/ui/text_edit.h"
#include "vecgui/nodes/ui/texture_rect.h"
#include "vecgui/nodes/ui/tooltip.h"
#include "vecgui/nodes/ui/tree.h"
#include "vecgui/resources/default_resource.h"
#include "vecgui/resources/font.h"
#include "vecgui/resources/opensans_regular_ttf.h"
#include "vecgui/scene_tree.h"
#include "vecgui/servers/text_server.h"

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

void test_multiline_text_edit_and_tree_signals() {
    DefaultResource default_res;
    default_res.set_default_theme(Theme::modern_dark());
    InputServer input_server;
    FocusManager focus_manager;
    TextServer text_server;
    GuiContext ctx;
    ctx.default_resource = &default_res;
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;
    ctx.text_server = &text_server;

    auto font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    EXPECT_TRUE(font != nullptr);

    SceneTree tree(&ctx);

    // Multi-line TextEdit caret line/column & set_text caret reset.
    auto text_edit = std::make_shared<TextEdit>();
    text_edit->set_font(font);
    text_edit->set_size({400, 300});
    tree.get_root()->add_child(text_edit);
    tree.process(0.016);

    text_edit->set_text("hello\nworld");
    text_edit->set_caret_index(8); // "wo|rld" -> line 2, col 3
    uint32_t ln = 0, col = 0;
    text_edit->get_caret_line_column(ln, col);
    EXPECT_EQ(ln, 2u);
    EXPECT_EQ(col, 3u);

    // Switching to shorter text resets caret safely.
    text_edit->set_text("hi");
    EXPECT_EQ(text_edit->get_caret_index(), 0u);
    text_edit->get_caret_line_column(ln, col);
    EXPECT_EQ(ln, 1u);
    EXPECT_EQ(col, 1u);

    // Enter and Tab input in focused multi-line TextEdit emits on_text_changed.
    int changed_count = 0;
    text_edit->on_text_changed.connect([&] { ++changed_count; });
    text_edit->grab_focus();

    InputEvent enter_ev{};
    enter_ev.type = InputEventType::Key;
    enter_ev.args.key.key = KeyCode::Enter;
    enter_ev.args.key.pressed = true;
    input_server.input_queue.push_back(enter_ev);
    tree.process(0.016);
    input_server.clear_events();

    EXPECT_EQ(text_edit->get_text(), "\nhi");
    EXPECT_EQ(changed_count, 1);

    InputEvent tab_ev{};
    tab_ev.type = InputEventType::Key;
    tab_ev.args.key.key = KeyCode::Tab;
    tab_ev.args.key.pressed = true;
    input_server.input_queue.push_back(tab_ev);
    tree.process(0.016);
    input_server.clear_events();

    EXPECT_EQ(text_edit->get_text(), "\n    hi");
    EXPECT_EQ(changed_count, 2);

    // Tree on_item_selected, on_item_collapsed, and clear_children.
    auto ui_tree = std::make_shared<Tree>();
    ui_tree->set_size({240, 200});
    tree.get_root()->add_child(ui_tree);
    tree.process(0.016);

    auto root_item = ui_tree->create_item(nullptr, "root");
    auto child_item = ui_tree->create_item(root_item, "child");
    EXPECT_EQ(root_item->get_text(), "root");
    EXPECT_EQ(child_item->get_text(), "child");
    tree.process(0.016);

    TreeItem *selected_ptr = nullptr;
    ui_tree->on_item_selected.connect([&](TreeItem *item) { selected_ptr = item; });

    InputEvent click_ev{};
    click_ev.type = InputEventType::MouseButton;
    click_ev.args.mouse_button.button = 0;
    click_ev.args.mouse_button.pressed = true;
    click_ev.args.mouse_button.position = {100.0f, ui_tree->get_item_height() * 1.5f};
    input_server.input_queue.push_back(click_ev);
    tree.process(0.016);
    input_server.clear_events();
    EXPECT_EQ(selected_ptr, child_item.get());

    root_item->clear_children();
    EXPECT_EQ(root_item->get_child_count(), 0u);
}

void test_text_edit_newline_layout_in_container() {
    auto near = [](float a, float b) { return std::abs(a - b) < 1e-3f; };

    DefaultResource default_res;
    default_res.set_default_theme(Theme::modern_dark());
    InputServer input_server;
    FocusManager focus_manager;
    TextServer text_server;
    GuiContext ctx;
    ctx.default_resource = &default_res;
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;
    ctx.text_server = &text_server;

    auto font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    EXPECT_TRUE(font != nullptr);

    SceneTree tree(&ctx);

    auto vbox = std::make_shared<VBoxContainer>();
    vbox->set_size({400.0f, 300.0f});
    tree.get_root()->add_child(vbox);

    auto text_edit = std::make_shared<TextEdit>();
    text_edit->set_font(font);
    text_edit->set_text("hello");
    vbox->add_child(text_edit);

    // Let initial container layout settle.
    tree.process(0.016);
    tree.process(0.016);

    auto margin_container = std::dynamic_pointer_cast<MarginContainer>(text_edit->get_embedded_children_ref()[0]);
    EXPECT_TRUE(margin_container != nullptr);
    auto label = std::dynamic_pointer_cast<Label>(margin_container->get_children_ref()[0]);
    EXPECT_TRUE(label != nullptr);

    const float line_h = static_cast<float>(text_edit->get_font_size());
    EXPECT_TRUE(near(text_edit->get_size().y, line_h + 8.0f));
    EXPECT_TRUE(near(label->get_alignment_shift().y, 0.0f));

    // Press Enter at the end of "hello" -> "hello\n".
    text_edit->grab_focus();
    text_edit->set_caret_index(5);

    InputEvent enter_ev{};
    enter_ev.type = InputEventType::Key;
    enter_ev.args.key.key = KeyCode::Enter;
    enter_ev.args.key.pressed = true;
    input_server.input_queue.push_back(enter_ev);
    tree.process(0.016);
    input_server.clear_events();

    EXPECT_EQ(text_edit->get_text(), "hello\n");
    EXPECT_TRUE(near(text_edit->get_size().y, line_h * 2.0f + 8.0f));
    EXPECT_TRUE(near(label->get_alignment_shift().y, 0.0f));
    {
        const RectF caret_rect = text_edit->get_caret_rect();
        EXPECT_TRUE(caret_rect.min_y() >= 4.0f);
        EXPECT_TRUE(caret_rect.max_y() <= text_edit->get_size().y - 4.0f + 1e-3f);
    }

    // Type "w" on the second line -> "hello\nw".
    // Word-wrapped Label must keep 2-line height immediately instead of reading stale lines_.
    InputEvent text_ev{};
    text_ev.type = InputEventType::Text;
    text_ev.args.text.codepoint = U'w';
    input_server.input_queue.push_back(text_ev);
    tree.process(0.016);
    input_server.clear_events();

    EXPECT_EQ(text_edit->get_text(), "hello\nw");
    EXPECT_EQ(label->get_lines().size(), 2u);
    EXPECT_TRUE(near(text_edit->get_size().y, line_h * 2.0f + 8.0f));
    EXPECT_TRUE(near(label->get_alignment_shift().y, 0.0f));
    {
        const RectF caret_rect = text_edit->get_caret_rect();
        EXPECT_TRUE(caret_rect.min_y() >= 4.0f + line_h - 1e-3f);
        EXPECT_TRUE(caret_rect.max_y() <= text_edit->get_size().y - 4.0f + 1e-3f);
        const auto &glyph_positions = label->get_glyph_positions();
        EXPECT_FALSE(glyph_positions.empty());
        const float line1_y = label->get_position().y + label->get_alignment_shift().y + glyph_positions.front().y;
        const float line2_y = label->get_position().y + label->get_alignment_shift().y + glyph_positions.back().y;
        EXPECT_TRUE(near(line1_y, 4.0f));
        EXPECT_TRUE(near(line2_y, 4.0f + line_h));
        EXPECT_TRUE(line2_y + line_h <= text_edit->get_size().y + 1e-3f);
    }

    // Insert newline in the middle of a single line ("ab" -> "a\nb") inside Container.
    text_edit->set_text("ab");
    tree.process(0.016);
    tree.process(0.016);
    EXPECT_TRUE(near(text_edit->get_size().y, line_h + 8.0f));

    text_edit->set_caret_index(1);
    input_server.input_queue.push_back(enter_ev);
    tree.process(0.016);
    input_server.clear_events();

    EXPECT_EQ(text_edit->get_text(), "a\nb");
    EXPECT_EQ(label->get_lines().size(), 2u);
    EXPECT_TRUE(near(text_edit->get_size().y, line_h * 2.0f + 8.0f));
    EXPECT_TRUE(near(label->get_alignment_shift().y, 0.0f));
    {
        const RectF caret_rect = text_edit->get_caret_rect();
        EXPECT_TRUE(caret_rect.max_y() <= text_edit->get_size().y - 4.0f + 1e-3f);
    }

    // Both default multi-line and single-line TextEdit ("Enter text") inside HBoxContainer
    // must start with 1-line height on the very first layout frame (not 2 lines).
    auto hbox_multi = std::make_shared<HBoxContainer>();
    hbox_multi->set_size({400.0f, 0.0f});
    tree.get_root()->add_child(hbox_multi);
    auto te_multi = std::make_shared<TextEdit>();
    te_multi->set_font(font);
    te_multi->set_container_sizing_h(ContainerSizingFlag::Fill);
    hbox_multi->add_child(te_multi);

    auto hbox_single = std::make_shared<HBoxContainer>();
    hbox_single->set_size({400.0f, 0.0f});
    tree.get_root()->add_child(hbox_single);
    auto le_single = std::make_shared<LineEdit>();
    le_single->set_font(font);
    le_single->set_placeholder_text("Enter text");
    le_single->set_container_sizing_h(ContainerSizingFlag::Fill);
    hbox_single->add_child(le_single);

    tree.process(0.016);
    EXPECT_TRUE(near(te_multi->get_size().y, line_h + 8.0f));
    EXPECT_TRUE(near(hbox_multi->get_size().y, line_h + 8.0f));
    EXPECT_TRUE(near(le_single->get_size().y, line_h + 8.0f));
    EXPECT_TRUE(near(hbox_single->get_size().y, line_h + 8.0f));

    // When container width shrinks so 1-line text wraps into 2 lines, make_layout() updating
    // calculated_minimum_size ensures the parent container grows TextEdit height on the next frame.
    auto shrink_vbox = std::make_shared<VBoxContainer>();
    shrink_vbox->set_size({400.0f, 300.0f});
    tree.get_root()->add_child(shrink_vbox);
    auto te_wrap = std::make_shared<TextEdit>();
    te_wrap->set_font(font);
    te_wrap->set_text("Enter text");
    shrink_vbox->add_child(te_wrap);
    tree.process(0.016);
    tree.process(0.016);
    EXPECT_TRUE(near(te_wrap->get_size().y, line_h + 8.0f));

    shrink_vbox->set_size({80.0f, 300.0f});
    tree.process(0.016);
    tree.process(0.016);
    EXPECT_TRUE(te_wrap->get_size().y >= line_h * 2.0f + 8.0f - 1e-3f);

    // Widening back allows wrapped lines to collapse back to 1-line height.
    shrink_vbox->set_size({400.0f, 300.0f});
    tree.process(0.016);
    tree.process(0.016);
    EXPECT_TRUE(near(te_wrap->get_size().y, line_h + 8.0f));
}

void test_modern_themes() {
    auto verify_theme = [](const std::shared_ptr<Theme> &theme) {
        EXPECT_TRUE(theme != nullptr);
        EXPECT_TRUE(theme->button.normal.corner_radius > 0.0f);
        EXPECT_TRUE(theme->button.text.is_visible());
        EXPECT_TRUE(theme->label.text.is_visible());
        EXPECT_TRUE(theme->panel.background.bg_color.is_visible());
        EXPECT_TRUE(theme->text_edit.caret.width > 0.0f);
        EXPECT_TRUE(theme->progress_bar.fill.bg_color.is_visible());
        EXPECT_TRUE(theme->grid_container.line_color.is_visible());
        EXPECT_TRUE(theme->grid_container.line_glow_color.is_visible());
    };

    auto dark = Theme::modern_dark();
    auto light = Theme::modern_light();
    verify_theme(dark);
    verify_theme(light);

    DefaultResource default_res;
    default_res.set_default_theme(dark);
    EXPECT_EQ(default_res.get_default_theme(), dark);
    default_res.set_default_theme(light);
    EXPECT_EQ(default_res.get_default_theme(), light);
}

void test_tree_virtualization() {
    SceneTree tree(nullptr);

    auto ui_tree = std::make_shared<Tree>();
    ui_tree->set_item_height(20.0f);
    tree.get_root()->add_child(ui_tree);
    tree.process(0.016);

    auto root_item = ui_tree->create_item(nullptr, "Root");
    auto branch = ui_tree->create_item(root_item, "Branch");
    for (int i = 0; i < 10; ++i) {
        ui_tree->create_item(branch, "Leaf " + std::to_string(i));
    }

    // Collapsing detaches hidden descendants from embedded_children.
    branch->set_collapsed(true);
    tree.process(0.016);
    EXPECT_EQ(ui_tree->get_embedded_children_ref().size(), 2u);

    // Expanding re-attaches them.
    branch->set_collapsed(false);
    tree.process(0.016);
    EXPECT_EQ(ui_tree->get_embedded_children_ref().size(), 12u);
}

void test_container_relayout_and_translation_safety() {
    SceneTree tree(nullptr);

    auto margin = std::make_shared<MarginContainer>();
    auto panel = std::make_shared<Panel>();
    panel->set_custom_minimum_size({40.0f, 30.0f});
    margin->add_child(panel);
    tree.get_root()->add_child(margin);
    tree.process(0.016);

    margin->clear_layout_dirty();
    margin->set_margin_all(10.0f);
    EXPECT_TRUE(margin->is_layout_dirty());
    tree.process(0.016);
    EXPECT_EQ(margin->get_size().x, 60.0f);

    auto vbox = std::make_shared<VBoxContainer>();
    auto p1 = std::make_shared<Panel>();
    auto p2 = std::make_shared<Panel>();
    p1->set_custom_minimum_size({20.0f, 10.0f});
    p2->set_custom_minimum_size({20.0f, 10.0f});
    vbox->add_child(p1);
    vbox->add_child(p2);
    tree.get_root()->add_child(vbox);
    tree.process(0.016);

    vbox->clear_layout_dirty();
    vbox->set_separation(15.0f);
    EXPECT_TRUE(vbox->is_layout_dirty());

    auto grid = std::make_shared<GridContainer>();
    tree.get_root()->add_child(grid);
    tree.process(0.016);
    grid->clear_layout_dirty();
    grid->set_column_limit(3);
    EXPECT_TRUE(grid->is_layout_dirty());

    auto scroll = std::make_shared<ScrollContainer>();
    tree.get_root()->add_child(scroll);
    tree.process(0.016);
    scroll->clear_layout_dirty();
    scroll->set_size({300.0f, 200.0f});
    EXPECT_TRUE(scroll->is_layout_dirty());

    // TranslationServer safely handles missing/empty files without unsigned underflow.
    TranslationServer ts;
    ts.load_translations("/nonexistent/path/to/translations.csv");
    EXPECT_EQ(ts.get_translation("hello"), "hello");
}

void test_render_target_postorder_scheduling() {
    class RecordingRenderTarget final : public RenderTarget {
    public:
        RecordingRenderTarget(std::string label, std::vector<std::string>& log)
            : RenderTarget(Vec2I{64, 64}), label_(std::move(label)), log_(log) {}

        void pre_draw_propagation() override {
            log_.push_back(label_ + ":pre");
        }

        void draw() override {
            log_.push_back(label_ + ":draw");
        }

        void post_draw_propagation() override {
            log_.push_back(label_ + ":post");
        }

    private:
        std::string label_;
        std::vector<std::string>& log_;
    };

    class RecordingOverlay final : public Node {
    public:
        RecordingOverlay(std::string label, std::vector<std::string>& log)
            : label_(std::move(label)), log_(log) {}

        bool is_top_level_overlay() const override {
            return true;
        }

        void draw() override {
            log_.push_back(label_ + ":overlay");
        }

    private:
        std::string label_;
        std::vector<std::string>& log_;
    };

    class RecordingNode final : public Node {
    public:
        RecordingNode(std::string label, std::vector<std::string>& log)
            : label_(std::move(label)), log_(log) {}

        void draw() override {
            log_.push_back(label_ + ":draw");
        }

    private:
        std::string label_;
        std::vector<std::string>& log_;
    };

    std::vector<std::string> log;
    SceneTree tree(nullptr);

    auto rt_a = std::make_shared<RecordingRenderTarget>("rt_a", log);
    auto rt_b = std::make_shared<RecordingRenderTarget>("rt_b", log);
    auto overlay_b = std::make_shared<RecordingOverlay>("overlay_b", log);
    auto container = std::make_shared<RecordingNode>("container", log);
    auto rt_c = std::make_shared<RecordingRenderTarget>("rt_c", log);
    auto root_child = std::make_shared<RecordingNode>("root_child", log);

    rt_b->add_child(overlay_b);
    rt_a->add_child(rt_b);
    container->add_child(rt_c);
    tree.get_root()->add_child(rt_a);
    tree.get_root()->add_child(container);
    tree.get_root()->add_child(root_child);

    tree.process(0.016);
    tree.render();

    const std::vector<std::string> expected = {
        "rt_b:pre",
        "rt_b:draw",
        "overlay_b:overlay",
        "rt_b:post",
        "rt_a:pre",
        "rt_a:draw",
        "rt_a:post",
        "rt_c:pre",
        "rt_c:draw",
        "rt_c:post",
        "container:draw",
        "root_child:draw",
    };
    EXPECT_EQ(log, expected);
}

void test_filter_child_input_preserves_drag_coordinates() {
    DefaultResource default_res;
    default_res.set_default_theme(Theme::modern_dark());
    InputServer input_server;
    FocusManager focus_manager;
    TextServer text_server;
    GuiContext ctx;
    ctx.default_resource = &default_res;
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;
    ctx.text_server = &text_server;

    auto font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    EXPECT_TRUE(font != nullptr);

    SceneTree tree(&ctx);

    auto dispatch = [&](const InputEvent& ev) {
        input_server.input_queue.push_back(ev);
        tree.process(0.016);
        input_server.clear_events();
    };

    // 1. TextEdit inside ScrollContainer: dragging outside the ScrollContainer viewport must preserve
    // real pointer coordinates instead of rewriting them to {-99999, -99999} (which jumped selection to line 0).
    auto scroll = std::make_shared<ScrollContainer>();
    scroll->set_position({0.0f, 0.0f});
    scroll->set_size({200.0f, 120.0f});

    auto text_edit = std::make_shared<TextEdit>();
    text_edit->set_font(font);
    text_edit->set_text("line1_abc\nline2_def\nline3_ghi");
    text_edit->set_size({400.0f, 200.0f});
    scroll->add_child(text_edit);
    tree.get_root()->add_child(scroll);
    tree.process(0.016);

    // Press inside ScrollContainer on line 2 (around y = 30, x = 20).
    InputEvent press_ev{};
    press_ev.type = InputEventType::MouseButton;
    press_ev.args.mouse_button = {0, true, {20.0f, 30.0f}};
    dispatch(press_ev);

    const uint32_t start_caret = text_edit->get_caret_index();
    EXPECT_TRUE(start_caret > 0);

    // Drag horizontally outside the right edge of ScrollContainer (x = 260, y = 30).
    InputEvent drag_ev{};
    drag_ev.type = InputEventType::MouseMotion;
    drag_ev.args.mouse_motion = {{240.0f, 0.0f}, {260.0f, 30.0f}};
    dispatch(drag_ev);

    // Selection must extend rightward on line 2, NOT jump back to index 0 (line 1).
    EXPECT_TRUE(text_edit->get_caret_index() > start_caret);

    // Release outside ScrollContainer.
    InputEvent release_ev{};
    release_ev.type = InputEventType::MouseButton;
    release_ev.args.mouse_button = {0, false, {260.0f, 30.0f}};
    dispatch(release_ev);

    const uint32_t caret_after_release = text_edit->get_caret_index();
    EXPECT_TRUE(caret_after_release > start_caret);

    // Subsequent MouseMotion must not alter caret since release cleared is_pressed_inside.
    InputEvent post_move_ev{};
    post_move_ev.type = InputEventType::MouseMotion;
    post_move_ev.args.mouse_motion = {{-200.0f, -20.0f}, {60.0f, 10.0f}};
    dispatch(post_move_ev);
    EXPECT_EQ(text_edit->get_caret_index(), caret_after_release);

    // 2. Button inside ScrollContainer: hover/release in clipped area must exit hover and not trigger.
    auto btn_scroll = std::make_shared<ScrollContainer>();
    btn_scroll->set_position({300.0f, 0.0f});
    btn_scroll->set_size({100.0f, 50.0f});

    auto btn = std::make_shared<Button>();
    btn->set_size({100.0f, 120.0f}); // Extends below btn_scroll's bottom edge (y=50..120 is clipped).
    int press_count = 0;
    int trigger_count = 0;
    int exit_count = 0;
    btn->on_pressed.connect([&press_count] { press_count++; });
    btn->on_triggered.connect([&trigger_count] { trigger_count++; });
    btn->on_cursor_exited.connect([&exit_count] { exit_count++; });
    btn_scroll->add_child(btn);
    tree.get_root()->add_child(btn_scroll);
    tree.process(0.016);

    // Move into visible portion of button.
    InputEvent btn_hover{};
    btn_hover.type = InputEventType::MouseMotion;
    btn_hover.args.mouse_motion = {{0.0f, 0.0f}, {350.0f, 25.0f}};
    dispatch(btn_hover);

    // Press in visible portion of button.
    InputEvent btn_press{};
    btn_press.type = InputEventType::MouseButton;
    btn_press.args.mouse_button = {0, true, {350.0f, 25.0f}};
    dispatch(btn_press);
    EXPECT_EQ(press_count, 1);

    // Move into clipped portion of button (still inside btn's unclipped rect, outside btn_scroll).
    InputEvent btn_leave{};
    btn_leave.type = InputEventType::MouseMotion;
    btn_leave.args.mouse_motion = {{0.0f, 55.0f}, {350.0f, 80.0f}};
    dispatch(btn_leave);
    EXPECT_EQ(exit_count, 1);

    // Release in clipped portion must not trigger.
    InputEvent btn_release{};
    btn_release.type = InputEventType::MouseButton;
    btn_release.args.mouse_button = {0, false, {350.0f, 80.0f}};
    dispatch(btn_release);
    EXPECT_EQ(trigger_count, 0);
}

void test_popup_hierarchy_and_input_blocking() {
    auto menu = std::make_shared<PopupMenu>();
    EXPECT_EQ(menu->get_node_type(), NodeType::PopupMenu);
    EXPECT_TRUE(std::dynamic_pointer_cast<Popup>(menu) != nullptr);
    EXPECT_TRUE(menu->is_top_level_overlay());
    EXPECT_FALSE(menu->get_visibility());

    DefaultResource default_res;
    default_res.set_default_theme(std::make_shared<Theme>());
    InputServer input_server;
    FocusManager focus_manager;

    GuiContext ctx;
    ctx.default_resource = &default_res;
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;

    SceneTree tree(&ctx);
    tree.notify_primary_window_size_changed({600, 400});

    auto underlying_btn = std::make_shared<Button>();
    underlying_btn->set_position({10.0f, 10.0f});
    underlying_btn->set_size({120.0f, 40.0f});
    int underlying_press_count = 0;
    int underlying_hover_count = 0;
    underlying_btn->on_pressed.connect([&underlying_press_count] { underlying_press_count++; });
    underlying_btn->on_cursor_entered.connect([&underlying_hover_count] { underlying_hover_count++; });
    tree.get_root()->add_child(underlying_btn);

    auto popup = std::make_shared<Popup>();
    EXPECT_EQ(popup->get_node_type(), NodeType::Popup);
    EXPECT_TRUE(popup->is_top_level_overlay());
    EXPECT_FALSE(popup->get_visibility());
    popup->set_position({200.0f, 100.0f});
    popup->set_size({150.0f, 120.0f});
    int hide_count = 0;
    popup->on_popup_hide.connect([&hide_count] { hide_count++; });

    auto inside_btn = std::make_shared<Button>();
    inside_btn->set_position({10.0f, 10.0f});
    inside_btn->set_size({80.0f, 30.0f});
    int inside_press_count = 0;
    inside_btn->on_pressed.connect([&inside_press_count] { inside_press_count++; });
    popup->add_child(inside_btn);

    tree.get_root()->add_child(popup);
    tree.process(0.016);

    auto dispatch = [&](const InputEvent &ev) {
        input_server.input_queue.push_back(ev);
        tree.process(0.016);
        input_server.input_queue.clear();
    };

    // Show popup.
    popup->popup();
    EXPECT_TRUE(popup->get_visibility());
    tree.process(0.016);

    // 1. MouseMotion outside popup over underlying_btn must be blocked (no hover).
    InputEvent motion_outside{};
    motion_outside.type = InputEventType::MouseMotion;
    motion_outside.args.mouse_motion = {{0.0f, 0.0f}, {50.0f, 25.0f}};
    dispatch(motion_outside);
    EXPECT_EQ(underlying_hover_count, 0);

    // 2. Clicking inside popup's child button triggers child and keeps popup visible.
    InputEvent press_inside{};
    press_inside.type = InputEventType::MouseButton;
    press_inside.args.mouse_button = {0, true, {230.0f, 120.0f}};
    dispatch(press_inside);
    EXPECT_EQ(inside_press_count, 1);
    EXPECT_TRUE(popup->get_visibility());

    InputEvent release_inside{};
    release_inside.type = InputEventType::MouseButton;
    release_inside.args.mouse_button = {0, false, {230.0f, 120.0f}};
    dispatch(release_inside);

    // 3. Clicking outside popup over underlying_btn hides popup and does NOT trigger underlying_btn.
    InputEvent press_outside{};
    press_outside.type = InputEventType::MouseButton;
    press_outside.args.mouse_button = {0, true, {50.0f, 25.0f}};
    dispatch(press_outside);
    EXPECT_FALSE(popup->get_visibility());
    EXPECT_EQ(hide_count, 1);
    EXPECT_EQ(underlying_press_count, 0);

    InputEvent release_outside{};
    release_outside.type = InputEventType::MouseButton;
    release_outside.args.mouse_button = {0, false, {50.0f, 25.0f}};
    dispatch(release_outside);

    // 4. Now that popup is hidden, clicking underlying_btn works normally.
    dispatch(press_outside);
    EXPECT_EQ(underlying_press_count, 1);
    dispatch(release_outside);

    // 5. Escape hides popup.
    popup->popup();
    tree.process(0.016);
    InputEvent esc_ev{};
    esc_ev.type = InputEventType::Key;
    esc_ev.args.key = {KeyCode::Escape, true, false, false};
    dispatch(esc_ev);
    EXPECT_FALSE(popup->get_visibility());
    EXPECT_EQ(hide_count, 2);

    // 6. Exclusive popup stays visible on outside click, still blocks underlying_btn.
    popup->set_exclusive(true);
    popup->popup();
    tree.process(0.016);
    dispatch(press_outside);
    EXPECT_TRUE(popup->get_visibility());
    EXPECT_EQ(underlying_press_count, 1);
}

void test_option_button_and_menu_button() {
    auto option_btn = std::make_shared<OptionButton>();
    EXPECT_EQ(option_btn->get_node_type(), NodeType::OptionButton);
    EXPECT_EQ(option_btn->get_item_count(), 0);
    EXPECT_FALSE(option_btn->get_selected_item_index().has_value());

    int selected_count = 0;
    uint32_t last_selected = 999;
    option_btn->on_item_selected.connect([&](uint32_t idx) {
        selected_count++;
        last_selected = idx;
    });

    // First item auto-selects index 0 without emitting on_item_selected.
    option_btn->add_item("Apple", "fruit_a");
    option_btn->add_item("Banana", "fruit_b");
    EXPECT_EQ(option_btn->get_item_count(), 2);
    EXPECT_TRUE(option_btn->get_selected_item_index().has_value());
    EXPECT_EQ(option_btn->get_selected_item_index().value(), 0u);
    EXPECT_EQ(option_btn->get_text(), "Apple");
    EXPECT_EQ(option_btn->get_selected_item_text(), "Apple");
    EXPECT_EQ(option_btn->get_selected_item_meta(), "fruit_a");
    EXPECT_EQ(selected_count, 0);

    // Explicit select_item updates text, selection, and emits signal.
    option_btn->select_item(1);
    EXPECT_EQ(option_btn->get_selected_item_index().value(), 1u);
    EXPECT_EQ(option_btn->get_text(), "Banana");
    EXPECT_EQ(option_btn->get_selected_item_meta(), "fruit_b");
    EXPECT_EQ(selected_count, 1);
    EXPECT_EQ(last_selected, 1u);

    // Selecting from embedded PopupMenu updates OptionButton.
    option_btn->get_popup_menu().lock()->on_item_selected.emit(0);
    EXPECT_EQ(option_btn->get_selected_item_index().value(), 0u);
    EXPECT_EQ(option_btn->get_text(), "Apple");
    EXPECT_EQ(selected_count, 2);
    EXPECT_EQ(last_selected, 0u);

    option_btn->clear_items();
    EXPECT_EQ(option_btn->get_item_count(), 0);
    EXPECT_FALSE(option_btn->get_selected_item_index().has_value());
    EXPECT_EQ(option_btn->get_text(), "");

    // MenuButton keeps its own label text when a menu item is triggered.
    auto menu_btn = std::make_shared<MenuButton>();
    EXPECT_EQ(menu_btn->get_node_type(), NodeType::MenuButton);
    menu_btn->set_text("File");
    auto menu = menu_btn->get_popup_menu().lock();
    menu->create_item("Open");
    int about_to_popup_count = 0;
    menu_btn->on_about_to_popup.connect([&] { about_to_popup_count++; });
    menu_btn->trigger();
    EXPECT_EQ(about_to_popup_count, 1);
    EXPECT_TRUE(menu->get_visibility());
    menu->on_item_selected.emit(0);
    EXPECT_EQ(menu_btn->get_text(), "File");
}

void test_tooltip_lifecycle_and_clamping() {
    DefaultResource default_res;
    auto theme = Theme::modern_dark();
    theme->font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    default_res.set_default_theme(theme);

    InputServer input_server;
    FocusManager focus_manager;
    TextServer text_server;

    GuiContext ctx;
    ctx.default_resource = &default_res;
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;
    ctx.text_server = &text_server;

    SceneTree tree(&ctx);
    static_cast<RenderTarget *>(tree.get_root().get())->set_size({800, 600});
    tree.set_tooltip_delay(0.4f);
    EXPECT_EQ(tree.get_tooltip_delay(), 0.4f);

    Tooltip *tooltip = tree.get_tooltip();
    EXPECT_TRUE(tooltip != nullptr);
    EXPECT_EQ(tooltip->get_node_type(), NodeType::Tooltip);
    EXPECT_TRUE(tooltip->is_top_level_overlay());
    EXPECT_FALSE(tooltip->get_visibility());

    auto btn_a = std::make_shared<Button>();
    btn_a->set_position({20.0f, 20.0f});
    btn_a->set_size({120.0f, 40.0f});
    btn_a->set_tooltip_text("Save document");
    int btn_a_pressed = 0;
    btn_a->on_pressed.connect([&btn_a_pressed] { btn_a_pressed++; });
    EXPECT_EQ(btn_a->get_tooltip_text(), "Save document");

    auto btn_b = std::make_shared<Button>();
    btn_b->set_position({200.0f, 20.0f});
    btn_b->set_size({120.0f, 40.0f});
    btn_b->set_tooltip_text("Open document");

    auto edge_btn = std::make_shared<Button>();
    edge_btn->set_position({700.0f, 560.0f});
    edge_btn->set_size({90.0f, 35.0f});
    edge_btn->set_tooltip_text("Near viewport edge");

    tree.get_root()->add_child(btn_a);
    tree.get_root()->add_child(btn_b);
    tree.get_root()->add_child(edge_btn);
    tree.process(0.016);

    auto dispatch_motion = [&](Vec2F pos, double dt = 0.016) {
        InputEvent ev{};
        ev.type = InputEventType::MouseMotion;
        ev.args.mouse_motion = {{0.0f, 0.0f}, pos};
        input_server.input_queue.push_back(ev);
        tree.process(dt);
        input_server.input_queue.clear();
    };

    // 1. Hovering btn_a starts delay timer; tooltip remains hidden before 0.4s.
    dispatch_motion({50.0f, 35.0f}, 0.15);
    EXPECT_FALSE(tooltip->get_visibility());

    // Minor mouse movement within btn_a does not reset the timer.
    dispatch_motion({55.0f, 38.0f}, 0.15);
    EXPECT_FALSE(tooltip->get_visibility());

    // After remaining delay elapses, tooltip becomes visible with btn_a's text.
    tree.process(0.15);
    EXPECT_TRUE(tooltip->get_visibility());
    EXPECT_EQ(tooltip->get_text(), "Save document");
    EXPECT_TRUE(tooltip->get_size().x > 0.0f && tooltip->get_size().y > 0.0f);

    // 2. Clicking hides tooltip immediately and still triggers btn_a (tooltip does not block input).
    InputEvent press{};
    press.type = InputEventType::MouseButton;
    press.args.mouse_button = {0, true, {55.0f, 38.0f}};
    input_server.input_queue.push_back(press);
    tree.process(0.016);
    input_server.input_queue.clear();
    EXPECT_FALSE(tooltip->get_visibility());
    EXPECT_EQ(btn_a_pressed, 1);

    InputEvent release{};
    release.type = InputEventType::MouseButton;
    release.args.mouse_button = {0, false, {55.0f, 38.0f}};
    input_server.input_queue.push_back(release);
    tree.process(0.016);
    input_server.input_queue.clear();

    // 3. Moving to btn_b schedules btn_b's tooltip.
    dispatch_motion({240.0f, 35.0f}, 0.016);
    EXPECT_FALSE(tooltip->get_visibility());
    tree.process(0.45);
    EXPECT_TRUE(tooltip->get_visibility());
    EXPECT_EQ(tooltip->get_text(), "Open document");
    const float short_height = tooltip->get_size().y;

    // 4. Disabling input on btn_b hides its active tooltip.
    btn_b->set_input_enabled(false);
    tree.process(0.016);
    EXPECT_FALSE(tooltip->get_visibility());
    btn_b->set_input_enabled(true);

    // 5. Moving to empty space hides tooltip.
    dispatch_motion({240.0f, 35.0f}, 0.45);
    EXPECT_TRUE(tooltip->get_visibility());
    dispatch_motion({500.0f, 300.0f}, 0.016);
    EXPECT_FALSE(tooltip->get_visibility());

    // 6. Switching from short tooltip to long tooltip wraps on the very first visible frame (no single-line flash).
    auto long_btn = std::make_shared<Button>();
    long_btn->set_position({400.0f, 20.0f});
    long_btn->set_size({120.0f, 40.0f});
    long_btn->set_tooltip_text(
        "This is a very long tooltip message that must wrap cleanly on the very first frame without flashing as a "
        "single wide line.");
    tree.get_root()->add_child(long_btn);
    tree.process(0.016);

    dispatch_motion({450.0f, 35.0f}, 0.016);
    tree.process(0.45);
    EXPECT_TRUE(tooltip->get_visibility());
    EXPECT_TRUE(tooltip->get_size().x <= tooltip->get_max_width() + 24.0f);
    EXPECT_TRUE(tooltip->get_size().y > short_height);

    // 7. Viewport clamping near bottom-right corner keeps tooltip inside 800x600.
    dispatch_motion({780.0f, 585.0f}, 0.016);
    tree.process(0.45);
    EXPECT_TRUE(tooltip->get_visibility());
    EXPECT_EQ(tooltip->get_text(), "Near viewport edge");
    const Vec2F tip_pos = tooltip->get_position();
    const Vec2F tip_size = tooltip->get_size();
    EXPECT_TRUE(tip_pos.x >= 0.0f && tip_pos.x + tip_size.x <= 800.0f);
    EXPECT_TRUE(tip_pos.y >= 0.0f && tip_pos.y + tip_size.y <= 600.0f);
}

void test_line_edit_features() {
    DefaultResource default_resource;
    default_resource.set_default_theme(Theme::modern_dark());
    InputServer input_server;
    FocusManager focus_manager;
    TextServer text_server;
    GuiContext ctx{};
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;
    ctx.text_server = &text_server;
    ctx.default_resource = &default_resource;

    auto font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    EXPECT_TRUE(font != nullptr);
    SceneTree tree(&ctx);

    auto line_edit = std::make_shared<LineEdit>();
    line_edit->set_font(font);
    line_edit->set_size({120.0f, 32.0f});
    line_edit->set_placeholder_text("Search...");
    tree.get_root()->add_child(line_edit);
    tree.process(0.016);

    auto label = std::dynamic_pointer_cast<Label>(line_edit->get_embedded_children_ref()[0]);
    EXPECT_TRUE(label != nullptr);
    EXPECT_EQ(line_edit->get_text(), "");
    EXPECT_EQ(label->get_text(), "Search...");

    // Single-line enforcement & Enter submission.
    line_edit->set_text("hello\nworld");
    EXPECT_EQ(line_edit->get_text(), "helloworld");
    EXPECT_EQ(label->get_text(), "helloworld");

    std::string submitted;
    line_edit->on_text_submitted.connect([&](const std::string &text) { submitted = text; });
    line_edit->grab_focus();

    InputEvent enter_ev{};
    enter_ev.type = InputEventType::Key;
    enter_ev.args.key.key = KeyCode::Enter;
    enter_ev.args.key.pressed = true;
    input_server.input_queue.push_back(enter_ev);
    tree.process(0.016);
    input_server.clear_events();
    EXPECT_EQ(submitted, "helloworld");
    EXPECT_EQ(line_edit->get_text(), "helloworld");

    // Secret masking & clipboard protection.
    line_edit->set_secret(true);
    tree.process(0.016);
    EXPECT_EQ(line_edit->get_text(), "helloworld");
    EXPECT_EQ(label->get_text(), "**********");

    line_edit->select_all();
    InputEvent copy_ev{};
    copy_ev.type = InputEventType::Key;
    copy_ev.args.key.key = KeyCode::C;
    copy_ev.args.key.ctrl = true;
    copy_ev.args.key.pressed = true;
    input_server.input_queue.push_back(copy_ev);
    tree.process(0.016);
    input_server.clear_events();
    EXPECT_TRUE(input_server.get_clipboard() != "helloworld");

    InputEvent cut_ev{};
    cut_ev.type = InputEventType::Key;
    cut_ev.args.key.key = KeyCode::X;
    cut_ev.args.key.ctrl = true;
    cut_ev.args.key.pressed = true;
    input_server.input_queue.push_back(cut_ev);
    tree.process(0.016);
    input_server.clear_events();
    EXPECT_EQ(line_edit->get_text(), "helloworld");

    line_edit->set_secret(false);
    input_server.input_queue.push_back(cut_ev);
    tree.process(0.016);
    input_server.clear_events();
    EXPECT_EQ(line_edit->get_text(), "");
    line_edit->set_text("helloworld");

    // Max length & numbers-only filtering.
    line_edit->set_max_length(5);
    EXPECT_EQ(line_edit->get_text(), "hello");
    line_edit->set_numbers_only(true);
    line_edit->set_text("a1b2c3d456");
    EXPECT_EQ(line_edit->get_text(), "12345");

    // Horizontal scrolling without wrapping or expanding LineEdit width.
    line_edit->set_numbers_only(false);
    line_edit->set_max_length(0);
    line_edit->set_text("abcdefghijklmnopqrstuvwxyz0123456789");
    tree.process(0.016);
    EXPECT_TRUE(std::abs(line_edit->get_size().x - 120.0f) < 1e-3f);
    EXPECT_TRUE(std::abs(line_edit->get_scroll_offset_x()) < 1e-3f);

    InputEvent end_ev{};
    end_ev.type = InputEventType::Key;
    end_ev.args.key.key = KeyCode::End;
    end_ev.args.key.pressed = true;
    input_server.input_queue.push_back(end_ev);
    tree.process(0.016);
    input_server.clear_events();

    EXPECT_TRUE(line_edit->get_scroll_offset_x() > 0.0f);
    const RectF caret_end = line_edit->get_caret_rect();
    EXPECT_TRUE(caret_end.min_x() >= 0.0f && caret_end.max_x() <= 120.0f);

    InputEvent home_ev{};
    home_ev.type = InputEventType::Key;
    home_ev.args.key.key = KeyCode::Home;
    home_ev.args.key.pressed = true;
    input_server.input_queue.push_back(home_ev);
    tree.process(0.016);
    input_server.clear_events();
    EXPECT_TRUE(std::abs(line_edit->get_scroll_offset_x()) < 1e-3f);
}

void test_menu_bar_hover_switching_and_signals() {
    DefaultResource default_res;
    auto theme = Theme::modern_dark();
    theme->font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    default_res.set_default_theme(theme);

    InputServer input_server;
    FocusManager focus_manager;
    TextServer text_server;

    GuiContext ctx;
    ctx.default_resource = &default_res;
    ctx.input_server = &input_server;
    ctx.focus_manager = &focus_manager;
    ctx.text_server = &text_server;

    SceneTree tree(&ctx);
    tree.notify_primary_window_size_changed({800, 600});

    auto menu_bar = std::make_shared<MenuBar>();
    EXPECT_EQ(menu_bar->get_node_type(), NodeType::MenuBar);
    menu_bar->set_position({0.0f, 0.0f});
    menu_bar->set_size({800.0f, 36.0f});

    auto file_menu = menu_bar->add_menu("File").lock();
    auto edit_menu = menu_bar->add_menu("Edit").lock();
    auto view_menu = menu_bar->add_menu("View").lock();
    EXPECT_EQ(menu_bar->get_menu_count(), 3u);
    EXPECT_EQ(menu_bar->get_menu_title(0), "File");
    EXPECT_EQ(menu_bar->get_menu_title(1), "Edit");
    EXPECT_EQ(menu_bar->get_menu_title(2), "View");

    file_menu->create_item("New");
    file_menu->create_item("Open");
    edit_menu->create_item("Undo");
    edit_menu->create_item("Redo");
    view_menu->create_item("Zoom In");

    int opened_count = 0;
    uint32_t last_opened_menu = 999;
    menu_bar->on_menu_opened.connect([&](uint32_t idx) {
        opened_count++;
        last_opened_menu = idx;
    });

    int selected_count = 0;
    uint32_t selected_menu = 999;
    uint32_t selected_item = 999;
    menu_bar->on_item_selected.connect([&](uint32_t m_idx, uint32_t i_idx) {
        selected_count++;
        selected_menu = m_idx;
        selected_item = i_idx;
    });

    tree.get_root()->add_child(menu_bar);
    tree.process(0.016);
    tree.process(0.016);

    auto dispatch = [&](const InputEvent &ev) {
        input_server.input_queue.push_back(ev);
        tree.process(0.016);
        input_server.clear_events();
    };

    // Compute approximate center of each menu button from embedded HBoxContainer children.
    auto hbox = std::dynamic_pointer_cast<HBoxContainer>(menu_bar->get_embedded_children()[0]);
    EXPECT_TRUE(hbox != nullptr);
    EXPECT_EQ(hbox->get_children_ref().size(), 3u);
    auto file_btn = std::static_pointer_cast<NodeUi>(hbox->get_children_ref()[0]);
    auto edit_btn = std::static_pointer_cast<NodeUi>(hbox->get_children_ref()[1]);
    auto view_btn = std::static_pointer_cast<NodeUi>(hbox->get_children_ref()[2]);

    const Vec2F file_center = file_btn->get_global_transform().get_position() + file_btn->get_size() * 0.5f;
    const Vec2F edit_center = edit_btn->get_global_transform().get_position() + edit_btn->get_size() * 0.5f;
    const Vec2F view_center = view_btn->get_global_transform().get_position() + view_btn->get_size() * 0.5f;

    // 1. Hovering before any menu is open does NOT open menus.
    InputEvent hover_edit{};
    hover_edit.type = InputEventType::MouseMotion;
    hover_edit.args.mouse_motion = {file_center, edit_center};
    dispatch(hover_edit);
    EXPECT_FALSE(menu_bar->get_active_menu_index().has_value());
    EXPECT_FALSE(edit_menu->get_visibility());

    // 2. Pressing File opens File menu immediately.
    InputEvent press_file{};
    press_file.type = InputEventType::MouseButton;
    press_file.args.mouse_button = {0, true, file_center};
    dispatch(press_file);
    EXPECT_TRUE(menu_bar->get_active_menu_index().has_value());
    EXPECT_EQ(*menu_bar->get_active_menu_index(), 0u);
    EXPECT_TRUE(file_menu->get_visibility());
    EXPECT_EQ(opened_count, 1);
    EXPECT_EQ(last_opened_menu, 0u);

    InputEvent release_file{};
    release_file.type = InputEventType::MouseButton;
    release_file.args.mouse_button = {0, false, file_center};
    dispatch(release_file);
    EXPECT_TRUE(file_menu->get_visibility());

    // 3. Hovering over Edit while File is open switches directly to Edit!
    dispatch(hover_edit);
    EXPECT_TRUE(menu_bar->get_active_menu_index().has_value());
    EXPECT_EQ(*menu_bar->get_active_menu_index(), 1u);
    EXPECT_FALSE(file_menu->get_visibility());
    EXPECT_TRUE(edit_menu->get_visibility());
    EXPECT_EQ(opened_count, 2);
    EXPECT_EQ(last_opened_menu, 1u);

    // 4. Disabled menu does not open on hover.
    menu_bar->set_menu_disabled(2, true);
    InputEvent hover_view{};
    hover_view.type = InputEventType::MouseMotion;
    hover_view.args.mouse_motion = {edit_center, view_center};
    dispatch(hover_view);
    EXPECT_EQ(*menu_bar->get_active_menu_index(), 1u);
    EXPECT_TRUE(edit_menu->get_visibility());
    EXPECT_FALSE(view_menu->get_visibility());

    // Re-enable View and hover it -> switches to View.
    menu_bar->set_menu_disabled(2, false);
    dispatch(hover_view);
    EXPECT_EQ(*menu_bar->get_active_menu_index(), 2u);
    EXPECT_TRUE(view_menu->get_visibility());
    EXPECT_FALSE(edit_menu->get_visibility());

    // 5. Left/Right arrow keys navigate adjacent menus.
    InputEvent right_key{};
    right_key.type = InputEventType::Key;
    right_key.args.key = {KeyCode::Right, true, false, false};
    dispatch(right_key);
    EXPECT_EQ(*menu_bar->get_active_menu_index(), 0u);
    EXPECT_TRUE(file_menu->get_visibility());

    InputEvent left_key{};
    left_key.type = InputEventType::Key;
    left_key.args.key = {KeyCode::Left, true, false, false};
    dispatch(left_key);
    EXPECT_EQ(*menu_bar->get_active_menu_index(), 2u);
    EXPECT_TRUE(view_menu->get_visibility());

    // 6. Item selection forwards menu_index and item_index.
    view_menu->on_item_selected.emit(0);
    EXPECT_EQ(selected_count, 1);
    EXPECT_EQ(selected_menu, 2u);
    EXPECT_EQ(selected_item, 0u);

    // 7. Clicking active menu button closes it; Escape also closes active menu.
    menu_bar->open_menu(0);
    EXPECT_TRUE(file_menu->get_visibility());
    dispatch(press_file);
    dispatch(release_file);
    EXPECT_FALSE(file_menu->get_visibility());
    EXPECT_FALSE(menu_bar->get_active_menu_index().has_value());

    menu_bar->open_menu(1);
    EXPECT_TRUE(edit_menu->get_visibility());
    InputEvent esc_ev{};
    esc_ev.type = InputEventType::Key;
    esc_ev.args.key = {KeyCode::Escape, true, false, false};
    dispatch(esc_ev);
    EXPECT_FALSE(edit_menu->get_visibility());
    EXPECT_FALSE(menu_bar->get_active_menu_index().has_value());

    // 8. remove_menu and clear_menus work cleanly.
    menu_bar->remove_menu(1);
    EXPECT_EQ(menu_bar->get_menu_count(), 2u);
    EXPECT_EQ(menu_bar->get_menu_title(1), "View");
    menu_bar->clear_menus();
    EXPECT_EQ(menu_bar->get_menu_count(), 0u);
}

void test_texture_rect_tint_and_scene_modulate() {
    auto rect = std::make_shared<TextureRect>();
    EXPECT_EQ(rect->get_tint(), ColorU::white());

    const ColorU accent(64, 128, 255, 200);
    rect->set_tint(accent);
    EXPECT_EQ(rect->get_tint(), accent);

    // ColorU::modulate behavior
    EXPECT_EQ(ColorU::white().modulate(accent), accent);
    EXPECT_EQ(accent.modulate(ColorU::white()), accent);
    EXPECT_EQ(ColorU::red().modulate(ColorU::green()), ColorU::black());

    // Pathfinder::Scene::append_scene modulates paints in the appended scene.
    Pathfinder::Scene subscene(1, Pathfinder::RectF({0.0f, 0.0f}, {16.0f, 16.0f}));
    const uint32_t sub_paint_id = subscene.push_paint(Pathfinder::Paint::from_color(ColorU::white()));
    Pathfinder::DrawPath draw_path;
    draw_path.paint = sub_paint_id;
    subscene.push_draw_path(draw_path);

    Pathfinder::Scene main_scene(2, Pathfinder::RectF({0.0f, 0.0f}, {32.0f, 32.0f}));
    main_scene.append_scene(subscene, Transform2(), accent);
    EXPECT_EQ(main_scene.get_paint(0).get_base_color(), accent);
}

} // namespace

int main() {
    test_node_ownership_reparent_and_pending();
    test_signal_and_widget_lifetimes();
    test_opacity_propagation();
    test_multiline_text_edit_and_tree_signals();
    test_text_edit_newline_layout_in_container();
    test_modern_themes();
    test_tree_virtualization();
    test_container_relayout_and_translation_safety();
    test_render_target_postorder_scheduling();
    test_filter_child_input_preserves_drag_coordinates();
    test_popup_hierarchy_and_input_blocking();
    test_option_button_and_menu_button();
    test_tooltip_lifecycle_and_clamping();
    test_line_edit_features();
    test_menu_bar_hover_switching_and_signals();
    test_texture_rect_tint_and_scene_modulate();
    std::cout << "All ownership and signal lifecycle tests passed!" << std::endl;
    return 0;
}
