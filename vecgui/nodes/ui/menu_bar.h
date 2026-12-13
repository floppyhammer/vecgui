#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../common/signal.h"
#include "../../resources/style_box.h"
#include "node_ui.h"

namespace vecgui {

class Button;
class HBoxContainer;
class PopupMenu;

class MenuBar : public NodeUi {
public:
    MenuBar();
    ~MenuBar() override;

    bool is_container() const override {
        return true;
    }

    void input(InputEvent &event) override;
    void calc_minimum_size() override;
    void adjust_layout() override;
    void draw() override;
    void cancel_input_state() override;

    std::weak_ptr<PopupMenu> add_menu(const std::string &title);
    void remove_menu(uint32_t index);
    void clear_menus();

    size_t get_menu_count() const;
    std::weak_ptr<PopupMenu> get_menu(uint32_t index) const;

    void set_menu_title(uint32_t index, const std::string &title);
    std::string get_menu_title(uint32_t index) const;

    void set_menu_disabled(uint32_t index, bool disabled);
    bool is_menu_disabled(uint32_t index) const;

    void open_menu(uint32_t index);
    void close_active_menu();
    std::optional<uint32_t> get_active_menu_index() const;

    void set_separation(float separation);
    float get_separation() const;

    void set_bar_height(float height);
    void set_min_popup_width(float width);

    std::optional<StyleBox> theme_override_bg;

    /// Signals.
    Signal<uint32_t> on_menu_opened;
    Signal<uint32_t, uint32_t> on_item_selected;

private:
    struct MenuEntry {
        std::shared_ptr<Button> button;
        std::shared_ptr<Node> popup_root;
        std::shared_ptr<PopupMenu> menu;
        bool disabled = false;
        SignalConnectionId pressed_conn_id = 0;
        SignalConnectionId triggered_conn_id = 0;
        SignalConnectionId popup_hide_conn_id = 0;
        SignalConnectionId item_selected_conn_id = 0;
    };

    std::optional<uint32_t> find_menu_index(const Button *button) const;
    void disconnect_entry(MenuEntry &entry);

    std::shared_ptr<HBoxContainer> hbox_container_;
    std::vector<MenuEntry> entries_;
    std::optional<uint32_t> active_menu_index_;

    std::optional<float> custom_bar_height_;
    float separation_ = 2.0f;
    float min_popup_width_ = 140.0f;
};

} // namespace vecgui
