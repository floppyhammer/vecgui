#include "tree.h"

#include <string>

#include "../../common/context.h"
#include "../../common/utils.h"
#include "../../scene_tree.h"
#include "../../servers/vector_server.h"

namespace vecgui {

Tree::Tree() {
    type = NodeType::Tree;
    focus_mode = FocusMode::All;

    auto panel = StyleBox();
    panel.bg_color = ColorU(0, 0, 0, 0);
    panel.corner_radius = 4;
    theme_bg = std::make_optional(panel);
    panel.border_width = 2;
    theme_bg_focused = std::make_optional(panel);
}

void Tree::update(double dt) {
    NodeUi::update(dt);
}

void Tree::draw() {
    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;

    const auto &active_bg = has_focus() ? theme_bg_focused : theme_bg;
    if (active_bg.has_value()) {
        vector_server->draw_style_box(active_bg.value(), get_global_transform(), size);
    }

    float offset_y = 0;
    if (root) {
        root->propagate_draw_(folding_width, 0, offset_y);
    }
}

void Tree::input(InputEvent &event) {
    if (root) {
        root->propagate_input(event, get_global_transform().get_position());
    }

    NodeUi::input(event);
}

void Tree::cancel_input_state() {
    NodeUi::cancel_input_state();
    if (root) {
        root->cancel_input_state();
    }
}

std::shared_ptr<TreeItem> Tree::create_item(const std::shared_ptr<TreeItem> &parent, const std::string &text) {
    auto context = get_context();

    if (parent == nullptr) {
        root = std::make_shared<TreeItem>(context);
        root->set_tree(this);
        root->set_text(text);
        return root;
    }

    auto item = std::make_shared<TreeItem>(context);
    item->set_tree(this);
    item->parent = parent.get();
    item->set_text(text);
    parent->add_child(item);

    return item;
}

void Tree::set_item_height(float new_item_height) {
    item_height = new_item_height;
}

float Tree::get_item_height() {
    return item_height;
}

void Tree::calc_minimum_size() {
    if (!root) {
        return;
    }
    Vec2F minimum_size;
    uint32_t uncollapsed_item_count = 0;
    root->propagate_calc_minimum_size(folding_width, 0, uncollapsed_item_count, minimum_size);

    calculated_minimum_size = {minimum_size.x, item_height * uncollapsed_item_count};
}

void Tree::on_ready() {
    NodeUi::on_ready();

    if (root) {
        root->set_tree(this);
    }
}

TreeItem::TreeItem(GuiContext *context) {
    label = std::make_shared<Label>();
    label->set_container_sizing_v(ContainerSizingFlag::Fill);
    label->set_vertical_alignment(Alignment::Center);

    icon = std::make_shared<TextureRect>();
    icon->set_custom_minimum_size({24, 24});
    icon->set_stretch_mode(TextureRect::StretchMode::KeepAspectCentered);

    if (context) {
        collapsed_tex = std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowRight.svg"));
        expanded_tex = std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowDown.svg"));
    }

    collapse_button = std::make_shared<Button>();
    collapse_button->set_focus_mode(FocusMode::Click);
    collapse_button->set_icon_normal(expanded_tex);
    collapse_button->set_text("");
    collapse_button->set_icon_expand(true);
    collapse_button->set_custom_minimum_size({24, 24});
    collapse_button->set_flat(true);

    auto callback = [this] {
        collapsed = !collapsed;
        if (collapsed) {
            collapse_button->set_icon_normal(collapsed_tex);
        } else {
            collapse_button->set_icon_normal(expanded_tex);
        }

        if (tree) {
            tree->queue_relayout();
        }
    };
    collapse_button->on_triggered.connect(callback);

    container = std::make_shared<HBoxContainer>();
    container->set_separation(0);
    container->add_child(collapse_button);
    container->add_child(icon);
    container->add_child(label);

    collapse_button->set_container_sizing_v(ContainerSizingFlag::Fill);

    theme_selected.bg_color = ColorU(100, 100, 100, 150);
}

uint32_t TreeItem::add_child(const std::shared_ptr<TreeItem> &item) {
    children.push_back(item);

    if (tree) {
        tree->queue_relayout();
    }

    return children.size() - 1;
}

std::shared_ptr<TreeItem> TreeItem::get_child(uint32_t idx) {
    if (idx < children.size()) {
        return children[idx];
    }
    Logger::error("Invalid child index!", "vecgui");
    return nullptr;
}

uint32_t TreeItem::get_child_count() const {
    return children.size();
}

std::vector<std::shared_ptr<TreeItem>> TreeItem::get_children() {
    return children;
}

TreeItem *TreeItem::get_parent() {
    return parent;
}

void TreeItem::propagate_input(InputEvent &event, Vec2F global_position) {
    if (!children.empty()) {
        collapse_button->input(event);
    }

    if (!collapsed) {
        auto it = children.rbegin();
        while (it != children.rend()) {
            (*it)->propagate_input(event, global_position);
            it++;
        }
    }

    input(event, global_position);
}

void TreeItem::propagate_draw_(float folding_width, uint32_t depth, float &offset_y) {
    auto context = tree ? tree->get_context() : nullptr;
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;
    const auto tree_transform = tree->get_global_transform();

    float offset_x = (float)depth * folding_width;

    // Firstly, the item height will be decided by the minimum height of the icon and label.
    float item_height = std::max(label->get_effective_minimum_size().y, icon->get_custom_minimum_size().y);

    // Then the value set by the tree is considered.
    item_height = std::max(tree->get_item_height(), item_height);

    position = {offset_x, offset_y};

    if (tree->selected_item == this) {
        vector_server->draw_style_box(theme_selected,
                                      tree_transform * Transform2::from_translation({0, offset_y}),
                                      {tree->get_size().x, item_height});
    }

    if (children.empty()) {
        // We should make the button invisible by changing the alpha value instead of the visibility.
        // Otherwise, the container layout will change and the intent will be gone.
        collapse_button->modulate = ColorU::transparent_black();

        collapse_button->set_icon_normal(nullptr);
    } else {
        collapse_button->modulate = ColorU::white();
    }

    container->set_position({offset_x, offset_y});
    container->set_size({tree->get_size().x - offset_x, item_height});

    // Flatten container subtree once without recursion and run all passes over the linear array.
    thread_local std::vector<Node *> item_preorder;
    thread_local std::vector<Node *> item_stack;
    build_preorder_ltr(container.get(), item_preorder, item_stack);

    for (auto it = item_preorder.rbegin(); it != item_preorder.rend(); ++it) {
        Node *node = *it;
        if (node->is_ui_node()) {
            static_cast<NodeUi *>(node)->calc_minimum_size();
        }
    }

    for (Node *node : item_preorder) {
        if (node->is_ui_node()) {
            auto *ui_node = static_cast<NodeUi *>(node);
            if (ui_node->is_layout_dirty()) {
                ui_node->apply_anchor();
                ui_node->adjust_layout();
                ui_node->clear_layout_dirty();
            }
        }
    }

    for (Node *node : item_preorder) {
        if (node->is_ui_node()) {
            auto *ui_node = static_cast<NodeUi *>(node);
            Node *parent = ui_node->get_parent();
            if (parent != nullptr && parent->is_ui_node()) {
                ui_node->calc_global_transform(static_cast<NodeUi *>(parent)->get_global_transform());
            } else {
                ui_node->calc_global_transform(tree_transform);
            }
        }
    }

    for (Node *node : item_preorder) {
        node->update(0);
        if (node->is_ui_node()) {
            static_cast<NodeUi *>(node)->clear_layout_dirty();
        }
    }

    propagate_draw(container.get());

    offset_y += item_height;

    if (!collapsed) {
        for (auto &child : children) {
            child->propagate_draw_(folding_width, depth + 1, offset_y);
        }
    }
}

void TreeItem::propagate_calc_minimum_size(float folding_width,
                                           uint32_t depth,
                                           uint32_t &uncollapsed_item_count,
                                           Vec2F &minimum_size) {
    float offset_x = (float)depth * folding_width;

    uncollapsed_item_count++;

    thread_local std::vector<Node *> item_preorder;
    thread_local std::vector<Node *> item_stack;
    build_preorder_ltr(container.get(), item_preorder, item_stack);
    for (auto it = item_preorder.rbegin(); it != item_preorder.rend(); ++it) {
        Node *node = *it;
        if (node->is_ui_node()) {
            auto *ui_node = static_cast<NodeUi *>(node);
            if (ui_node->is_layout_dirty()) {
                ui_node->calc_minimum_size();
            }
        }
    }

    // Firstly, the item height will be decided by the minimum height of the icon and label.
    float item_height = std::max(label->get_effective_minimum_size().y, icon->get_custom_minimum_size().y);

    // Then the value set by the tree is considered.
    item_height = std::max(tree->get_item_height(), item_height);

    float item_width = label->get_effective_minimum_size().x + icon->get_custom_minimum_size().x;
    minimum_size = minimum_size.max({item_width + offset_x, item_height});

    if (!collapsed) {
        auto it = children.rbegin();
        while (it != children.rend()) {
            (*it)->propagate_calc_minimum_size(folding_width, depth + 1, uncollapsed_item_count, minimum_size);
            it++;
        }
    }
}

void TreeItem::input(InputEvent &event, Vec2F global_position) {
    if (tree == nullptr) {
        return;
    }

    float item_height = container->get_effective_minimum_size().y;
    RectF item_local_rect(0.0f, position.y, tree->get_size().x, position.y + item_height);

    if (event.type == InputEventType::MouseButton) {
        const auto &button_event = event.args.mouse_button;

        if (!event.consumed && button_event.pressed) {
            Vec2F local_pos;
            if (tree->try_to_local(button_event.position, local_pos) && item_local_rect.contains_point(local_pos)) {
                selected = true;
                tree->selected_item = this;
                Logger::verbose("Item selected: " + label->get_text(), "vecgui");
            }
        }
    }
}

void TreeItem::set_text(const std::string &text) {
    label->set_text(text);
    if (tree) {
        tree->queue_relayout();
    }
}

void TreeItem::set_icon(const std::shared_ptr<Image> &texture) {
    icon->set_texture(texture);
    if (tree) {
        tree->queue_relayout();
    }
}

void TreeItem::set_tree(Tree *p_tree) {
    tree = p_tree;

    if (tree) {
        auto tree_node = tree->get_tree();
        if (tree_node) {
            container->set_tree_recursive(tree_node);
            container->flush_pending_children();
        }

        auto context = tree->get_context();
        if (context) {
            if (!collapsed_tex) {
                collapsed_tex = std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowRight.svg"));
            }
            if (!expanded_tex) {
                expanded_tex = std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowDown.svg"));
            }

            if (collapsed) {
                collapse_button->set_icon_normal(collapsed_tex);
            } else {
                collapse_button->set_icon_normal(expanded_tex);
            }
        }
    }

    for (auto &child : children) {
        child->set_tree(p_tree);
    }
}

void TreeItem::cancel_input_state() {
    if (collapse_button) {
        collapse_button->cancel_input_state();
        if (collapse_button->has_focus()) {
            collapse_button->release_focus();
        }
    }
    for (auto &child : children) {
        if (child) {
            child->cancel_input_state();
        }
    }
}

} // namespace vecgui
