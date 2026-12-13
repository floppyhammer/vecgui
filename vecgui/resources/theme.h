#pragma once

#include <memory>

#include "style_box.h"
#include "../common/context.h"

namespace vecgui {

class Font;

class Theme {
public:
    Theme() = default;

    static std::shared_ptr<Theme> modern_dark();

    static std::shared_ptr<Theme> modern_light();

    void load_font(const GuiContext* context, const std::string& font_path);

    std::shared_ptr<Font> font;

    uint32_t font_size = 24;

    ColorU accent_color;

    struct {
        ColorU text;
        ColorU text_disabled;
        StyleBox normal;
        StyleBox hovered;
        StyleBox pressed;
        StyleBox focused;
        StyleBox disabled;
    } button;

    struct {
        ColorU text;
        StyleBox background;
    } label;

    struct {
        StyleBox background;
    } panel;

    struct {
        StyleBox background;
        StyleBox tab_background;
        StyleBox tab_button_normal;
        StyleBox tab_button_pressed;
    } tab_container;

    struct {
        StyleBox background;
    } collapse_container;

    struct {
        StyleBox background;
        StyleBox item_normal;
        StyleBox item_hovered;
    } popup_menu;

    struct {
        StyleBox background;
        StyleBox item_normal;
        StyleBox item_hovered;
        StyleBox item_pressed;
    } menu_bar;

    struct {
        StyleBox normal;
        StyleBox focused;
        StyleBox selection;
        StyleLine caret;
    } text_edit;

    struct {
        ColorU unfilled;
        ColorU filled;
        ColorU grabber_border;
        ColorU grabber_fill;
        ColorU grabber_fill_hovered;
        ColorU grabber_fill_pressed;
        StyleBox focused;
    } slider;

    struct {
        StyleBox background;
        StyleBox fill;
        StyleBox foreground;
    } progress_bar;

    struct {
        ColorU line_color;
        ColorU line_glow_color;
    } grid_container;

    struct {
        ColorU text;
        StyleBox background;
        uint32_t font_size = 18;
        float padding_h = 10.0f;
        float padding_v = 6.0f;
        float max_width = 360.0f;
    } tooltip;
};

} // namespace vecgui
