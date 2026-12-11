#include "tree.h"

#include <algorithm>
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

void Tree::draw() {
    NodeUi::draw();

    if (!visible_) {
        return;
    }

    auto context = get_context();
    if (!context) {
        return;
    }

    auto vector_server = context->vector_server;
    const float global_opacity = get_global_opacity();

    const auto &active_bg = has_focus() ? theme_bg_focused : theme_bg;
    if (active_bg.has_value()) {
        vector_server->draw_style_box(active_bg.value(), get_global_transform(), size, global_opacity);
    }

    if (selected_item != nullptr && selected_item->visible_in_tree_ && selected_item->row_height_ > 0.0f) {
        vector_server->draw_style_box(selected_item->theme_selected,
                                      get_global_transform() * Transform2::from_translation({0.0f, selected_item->position.y}),
                                      {size.x, selected_item->row_height_},
                                      global_opacity);
    }
}

void Tree::input(InputEvent &event) {
    if (root && event.type == InputEventType::MouseButton) {
        const auto &button_event = event.args.mouse_button;

        if (!event.consumed && !event.pointer_clipped && button_event.pressed) {
            Vec2F local_pos;
            if (try_to_local(button_event.position, local_pos) &&
                RectF({0.0f, 0.0f}, size).contains_point(local_pos)) {
                TreeItem *hit = find_item_at_local_y(root.get(), local_pos.y);
                if (hit != nullptr) {
                    if (selected_item != nullptr && selected_item != hit) {
                        selected_item->selected = false;
                    }
                    hit->selected = true;
                    selected_item = hit;
                    Logger::verbose("Item selected: " + hit->label->get_text(), "vecgui");
                    on_item_selected.emit(hit);
                }
            }
        }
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
        if (root) {
            if (selected_item) {
                selected_item = nullptr;
            }
            root->detach_from_tree();
        }
        root = std::make_shared<TreeItem>(context);
        root->set_tree(this);
        root->set_text(text);
        sync_item_visibility_recursive(root.get(), true);
        queue_relayout();
        return root;
    }

    auto item = std::make_shared<TreeItem>(context);
    item->set_text(text);
    parent->add_child(item);

    return item;
}

void Tree::set_item_height(float new_item_height) {
    if (item_height == new_item_height) {
        return;
    }
    item_height = new_item_height;
    queue_relayout();
}

float Tree::get_item_height() const {
    return item_height;
}

std::shared_ptr<VectorImage> Tree::get_collapsed_icon() {
    if (!collapsed_tex_) {
        auto context = get_context();
        if (context && context->vector_server) {
            collapsed_tex_ = std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowRight.svg"));
        }
    }
    return collapsed_tex_;
}

std::shared_ptr<VectorImage> Tree::get_expanded_icon() {
    if (!expanded_tex_) {
        auto context = get_context();
        if (context && context->vector_server) {
            expanded_tex_ = std::make_shared<VectorImage>(context, get_asset_dir("icons/ArrowDown.svg"));
        }
    }
    return expanded_tex_;
}

void Tree::calc_item_minimum_size(TreeItem *item, uint32_t depth, Vec2F &min_size) {
    if (item == nullptr) {
        return;
    }

    const float offset_x = static_cast<float>(depth) * folding_width;
    const Vec2F container_min = item->container->get_effective_minimum_size();
    const float row_height = std::max(item_height, container_min.y);

    min_size.x = std::max(min_size.x, offset_x + container_min.x);
    min_size.y += row_height;

    if (!item->collapsed) {
        for (const auto &child : item->children) {
            calc_item_minimum_size(child.get(), depth + 1, min_size);
        }
    }
}

void Tree::calc_minimum_size() {
    if (!root) {
        calculated_minimum_size = {};
        return;
    }

    Vec2F minimum_size{};
    calc_item_minimum_size(root.get(), 0, minimum_size);
    calculated_minimum_size = minimum_size;
}

void Tree::layout_item(TreeItem *item, uint32_t depth, bool visible, float &offset_y) {
    if (item == nullptr) {
        return;
    }

    item->visible_in_tree_ = visible;

    const float offset_x = static_cast<float>(depth) * folding_width;

    if (visible) {
        const float row_height = std::max(item_height, item->container->get_effective_minimum_size().y);
        item->position = {offset_x, offset_y};
        item->row_height_ = row_height;

        item->container->set_visibility(true);
        item->container->set_position({offset_x, offset_y});
        item->container->set_size({std::max(0.0f, size.x - offset_x), row_height});

        offset_y += row_height;
    } else {
        item->row_height_ = 0.0f;
    }

    const bool children_visible = visible && !item->collapsed;
    for (const auto &child : item->children) {
        layout_item(child.get(), depth + 1, children_visible, offset_y);
    }
}

void Tree::adjust_layout() {
    size = get_effective_minimum_size().max(size);

    if (!root) {
        return;
    }

    float offset_y = 0.0f;
    layout_item(root.get(), 0, true, offset_y);
}

void Tree::sync_item_visibility_recursive(TreeItem *item, bool visible) {
    if (item == nullptr) {
        return;
    }

    item->visible_in_tree_ = visible;
    if (visible) {
        if (!item->attached_to_tree_) {
            add_embedded_child(item->container);
            item->attached_to_tree_ = true;
        }
        item->container->set_visibility(true);
    } else if (item->attached_to_tree_) {
        remove_embedded_child(item->container.get());
        item->attached_to_tree_ = false;
    }

    const bool children_visible = visible && !item->collapsed;
    for (const auto &child : item->children) {
        sync_item_visibility_recursive(child.get(), children_visible);
    }
}

TreeItem *Tree::find_item_at_local_y(TreeItem *item, float local_y) const {
    if (item == nullptr || !item->visible_in_tree_) {
        return nullptr;
    }

    if (local_y >= item->position.y && local_y < item->position.y + item->row_height_) {
        return item;
    }

    if (!item->collapsed) {
        for (const auto &child : item->children) {
            if (TreeItem *hit = find_item_at_local_y(child.get(), local_y)) {
                return hit;
            }
        }
    }

    return nullptr;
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
    label->set_mouse_filter(MouseFilter::Ignore);

    icon = std::make_shared<TextureRect>();
    icon->set_custom_minimum_size({24, 24});
    icon->set_stretch_mode(TextureRect::StretchMode::KeepAspectCentered);
    icon->set_mouse_filter(MouseFilter::Ignore);

    collapse_button = std::make_shared<Button>();
    collapse_button->set_focus_mode(FocusMode::None);
    collapse_button->set_mouse_filter(MouseFilter::Ignore);
    collapse_button->set_text("");
    collapse_button->set_icon_expand(true);
    collapse_button->set_custom_minimum_size({24, 24});
    collapse_button->set_flat(true);
    collapse_button->set_opacity(0.0f);

    auto callback = [this] {
        collapsed = !collapsed;
        update_collapse_button_state();

        if (tree) {
            tree->on_item_collapsed.emit(this, collapsed);
            tree->sync_item_visibility_recursive(this, visible_in_tree_);
            tree->queue_relayout();
        }
    };
    collapse_button_conn_id_ = collapse_button->on_triggered.connect(callback);

    container = std::make_shared<HBoxContainer>();
    container->set_separation(0);
    container->set_mouse_filter(MouseFilter::Ignore);
    container->add_child(collapse_button);
    container->add_child(icon);
    container->add_child(label);

    collapse_button->set_container_sizing_v(ContainerSizingFlag::Fill);

    theme_selected.bg_color = ColorU(100, 100, 100, 150);
}

TreeItem::~TreeItem() {
    if (collapse_button) {
        collapse_button->on_triggered.disconnect(collapse_button_conn_id_);
    }
    collapse_button_conn_id_ = 0;
}

void TreeItem::update_collapse_button_state() {
    if (children.empty()) {
        // Keep button layout slot while making it non-interactive and invisible.
        collapse_button->set_opacity(0.0f);
        collapse_button->set_icon_normal(nullptr);
        collapse_button->set_mouse_filter(MouseFilter::Ignore);
        collapse_button->set_focus_mode(FocusMode::None);
        if (collapse_button->has_focus()) {
            collapse_button->release_focus();
        }
        collapse_button->cancel_input_state();
    } else {
        collapse_button->set_opacity(1.0f);
        collapse_button->set_icon_normal(collapsed ? collapsed_tex : expanded_tex);
        collapse_button->set_mouse_filter(MouseFilter::Stop);
        collapse_button->set_focus_mode(FocusMode::Click);
    }
}

uint32_t TreeItem::add_child(const std::shared_ptr<TreeItem> &item) {
    assert(item && item.get() != this && item->parent == nullptr);

    item->parent = this;
    children.push_back(item);
    update_collapse_button_state();

    if (tree) {
        item->set_tree(tree);
        tree->sync_item_visibility_recursive(item.get(), visible_in_tree_ && !collapsed);
        tree->queue_relayout();
    }

    return static_cast<uint32_t>(children.size() - 1);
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

void TreeItem::set_text(const std::string &text) {
    label->set_text(text);
    if (tree) {
        tree->queue_relayout();
    }
}

std::string TreeItem::get_text() const {
    return label ? label->get_text() : "";
}

void TreeItem::set_icon(const std::shared_ptr<Image> &texture) {
    icon->set_texture(texture);
    if (tree) {
        tree->queue_relayout();
    }
}

void TreeItem::set_collapsed(bool new_collapsed) {
    if (collapsed == new_collapsed) {
        return;
    }
    collapsed = new_collapsed;
    update_collapse_button_state();
    if (tree) {
        tree->sync_item_visibility_recursive(this, visible_in_tree_);
        tree->queue_relayout();
    }
}

bool TreeItem::is_collapsed() const {
    return collapsed;
}

void TreeItem::clear_children() {
    for (auto &child : children) {
        if (child) {
            child->parent = nullptr;
            child->detach_from_tree();
        }
    }
    children.clear();
    update_collapse_button_state();
    if (tree) {
        tree->queue_relayout();
    }
}

void TreeItem::set_tree(Tree *p_tree) {
    tree = p_tree;

    if (tree) {
        if (!collapsed_tex) {
            collapsed_tex = tree->get_collapsed_icon();
        }
        if (!expanded_tex) {
            expanded_tex = tree->get_expanded_icon();
        }

        if (visible_in_tree_ && !attached_to_tree_) {
            tree->add_embedded_child(container);
            attached_to_tree_ = true;
        }

        update_collapse_button_state();
    } else {
        attached_to_tree_ = false;
    }

    for (auto &child : children) {
        child->set_tree(p_tree);
    }
}

void TreeItem::detach_from_tree() {
    if (tree) {
        if (tree->selected_item == this) {
            selected = false;
            tree->selected_item = nullptr;
        }
        if (attached_to_tree_) {
            tree->remove_embedded_child(container.get());
            attached_to_tree_ = false;
        }
    }
    tree = nullptr;
    for (auto &child : children) {
        if (child) {
            child->detach_from_tree();
        }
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
