#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "../../common/geometry.h"
#include "../../resources/font.h"
#include "../../resources/style_box.h"
#include "../../resources/vector_image.h"
#include "button/button.h"
#include "container/box_container.h"
#include "node_ui.h"

namespace vecgui {

class Tree;

class TreeItem {
    friend class Tree;

public:
    explicit TreeItem(GuiContext *context);
    ~TreeItem();

    uint32_t add_child(const std::shared_ptr<TreeItem> &item);

    std::shared_ptr<TreeItem> get_child(uint32_t idx);

    uint32_t get_child_count() const;

    std::vector<std::shared_ptr<TreeItem>> get_children();

    TreeItem *get_parent();

    void set_text(const std::string &text);

    std::string get_text() const;

    void set_icon(const std::shared_ptr<Image> &image);

    void set_collapsed(bool new_collapsed);

    bool is_collapsed() const;

    void clear_children();

    void set_tree(Tree *p_tree);

    void cancel_input_state();

private:
    void update_collapse_button_state();

    void detach_from_tree();

    bool collapsed = false;
    bool selected = false;
    bool visible_in_tree_ = true;
    bool attached_to_tree_ = false;

    // Local position and computed row height in the tree.
    Vec2F position{};
    float row_height_ = 0.0f;

    std::shared_ptr<Button> collapse_button;
    SignalConnectionId collapse_button_conn_id_ = 0;
    std::shared_ptr<VectorImage> collapsed_tex, expanded_tex;

    std::shared_ptr<TextureRect> icon;

    std::shared_ptr<Label> label;

    std::shared_ptr<HBoxContainer> container;

    std::vector<std::shared_ptr<TreeItem>> children;
    TreeItem *parent = nullptr;

    Tree *tree = nullptr;

    StyleBox theme_selected;
};

class Tree : public NodeUi {
public:
    Tree();

    bool ignore_mouse_input_outside_rect() const override {
        return true;
    }

    void input(InputEvent &event) override;

    void cancel_input_state() override;

    void draw() override;

    std::shared_ptr<VectorImage> get_collapsed_icon();
    std::shared_ptr<VectorImage> get_expanded_icon();

    float folding_width = 24;

    std::shared_ptr<TreeItem> create_item(const std::shared_ptr<TreeItem> &parent, const std::string &text = "item");

    TreeItem *selected_item{};

    void set_item_height(float new_item_height);

    float get_item_height() const;

    void calc_minimum_size() override;

    void adjust_layout() override;

    void sync_item_visibility_recursive(TreeItem *item, bool visible);

    /// Signals.
    Signal<TreeItem *> on_item_selected;
    Signal<TreeItem *, bool> on_item_collapsed;

protected:
    void on_ready() override;

private:
    void calc_item_minimum_size(TreeItem *item, uint32_t depth, Vec2F &min_size);

    void layout_item(TreeItem *item, uint32_t depth, bool visible, float &offset_y);

    TreeItem *find_item_at_local_y(TreeItem *item, float local_y) const;

    float item_height = 32;

    std::shared_ptr<TreeItem> root;
    std::optional<StyleBox> theme_bg;
    std::optional<StyleBox> theme_bg_focused;
    std::shared_ptr<VectorImage> collapsed_tex_;
    std::shared_ptr<VectorImage> expanded_tex_;
};

} // namespace vecgui
