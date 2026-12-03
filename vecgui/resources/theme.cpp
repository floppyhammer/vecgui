#include "theme.h"

#include "../common/context.h"
#include "font.h"

namespace vecgui {

namespace {

struct ThemePalette {
    ColorU accent;
    ColorU text;
    ColorU label_text;
    ColorU text_disabled;

    ColorU btn_bg;
    ColorU btn_bg_hovered;
    ColorU btn_bg_pressed;
    ColorU btn_bg_disabled;
    ColorU btn_border;
    ColorU btn_border_hovered;
    ColorU btn_border_disabled;
    ColorU btn_focused_bg = ColorU::transparent_black();
    ColorU btn_shadow = ColorU::transparent_black();
    float btn_border_width = 1.0f;
    float btn_pressed_border_width = 1.5f;
    float btn_focused_border_width = 1.5f;
    float btn_disabled_border_width = 1.0f;
    float btn_corner_radius = 8.0f;
    float btn_disabled_corner_radius = 8.0f;
    float btn_shadow_size = 0.0f;
    float btn_shadow_size_hovered = 0.0f;

    ColorU panel_bg;
    ColorU panel_border;
    ColorU panel_shadow = ColorU::transparent_black();
    float panel_border_width = 1.0f;
    float panel_corner_radius = 10.0f;
    float panel_shadow_size = 8.0f;

    ColorU collapse_accent = ColorU(86, 170, 114, 255);
    ColorU collapse_bg;
    ColorU collapse_border = ColorU(86, 170, 114, 255);
    float collapse_border_width = 1.0f;

    ColorU tab_bg;
    ColorU tab_bar_bg;
    ColorU tab_btn_normal_bg;
    ColorU tab_btn_pressed_bg;
    ColorU tab_border = ColorU::transparent_black();
    float tab_border_width = 1.0f;
    float tab_corner_radius = 8.0f;
    float tab_button_corner_radius = 6.0f;

    ColorU popup_bg;
    ColorU popup_border;
    ColorU popup_shadow = ColorU::transparent_black();
    ColorU popup_item_hovered;
    float popup_border_width = 1.0f;
    float popup_corner_radius = 10.0f;
    float popup_shadow_size = 14.0f;
    float popup_item_corner_radius = 6.0f;

    ColorU input_bg;
    ColorU input_border = ColorU::transparent_black();
    ColorU input_caret;
    ColorU input_selection;
    float input_border_width = 1.0f;
    float input_focused_border_width = 1.5f;
    float input_caret_width = 2.0f;
    float input_selection_corner_radius = 2.0f;

    ColorU slider_unfilled;
    ColorU slider_grabber_fill;
    ColorU slider_grabber_hovered;
    ColorU slider_grabber_pressed;
    ColorU slider_focused_border;
    float slider_focused_border_width = 1.5f;

    ColorU progress_bg;
    ColorU progress_fill;
    ColorU progress_border = ColorU::transparent_black();
    float progress_border_width = 0.0f;
    float progress_corner_radius = 6.0f;

    ColorU grid_line_color;
    ColorU grid_line_glow_color;
};

std::shared_ptr<Theme> build_theme(const ThemePalette& p) {
    auto theme = std::make_shared<Theme>();
    theme->accent_color = p.accent;

    // Button
    {
        theme->button.text = p.text;
        theme->button.text_disabled = p.text_disabled;

        StyleBox normal;
        normal.bg_color = p.btn_bg;
        normal.border_color = p.btn_border;
        normal.border_width = p.btn_border_width;
        normal.corner_radius = p.btn_corner_radius;
        normal.shadow_color = p.btn_shadow;
        normal.shadow_size = p.btn_shadow_size;
        theme->button.normal = normal;

        {
            StyleBox hovered = normal;
            hovered.bg_color = p.btn_bg_hovered;
            hovered.border_color = p.btn_border_hovered;
            hovered.shadow_size = p.btn_shadow_size_hovered;
            theme->button.hovered = hovered;
        }

        {
            StyleBox pressed = normal;
            pressed.bg_color = p.btn_bg_pressed;
            pressed.border_color = p.accent;
            pressed.border_width = p.btn_pressed_border_width;
            pressed.shadow_size = 0.0f;
            theme->button.pressed = pressed;
        }

        {
            StyleBox focused = normal;
            focused.bg_color = p.btn_focused_bg;
            focused.border_color = p.accent;
            focused.border_width = p.btn_focused_border_width;
            focused.shadow_size = 0.0f;
            theme->button.focused = focused;
        }

        {
            StyleBox disabled = normal;
            disabled.bg_color = p.btn_bg_disabled;
            disabled.border_color = p.btn_border_disabled;
            disabled.border_width = p.btn_disabled_border_width;
            disabled.corner_radius = p.btn_disabled_corner_radius;
            disabled.shadow_size = 0.0f;
            theme->button.disabled = disabled;
        }
    }

    // Label
    theme->label.text = p.label_text;
    theme->label.background = StyleBox::from_empty();

    // Panel
    {
        StyleBox bg;
        bg.bg_color = p.panel_bg;
        bg.border_color = p.panel_border;
        bg.border_width = p.panel_border_width;
        bg.corner_radius = p.panel_corner_radius;
        bg.shadow_color = p.panel_shadow;
        bg.shadow_size = p.panel_shadow_size;
        theme->panel.background = bg;
    }

    // Collapse container
    {
        StyleBox title_bar;
        title_bar.bg_color = p.collapse_accent;
        title_bar.border_width = p.collapse_border_width;
        title_bar.corner_radius = 8.0f;
        theme->collapse_container.title_bar = title_bar;

        StyleBox bg;
        bg.bg_color = p.collapse_bg;
        bg.border_color = p.collapse_border;
        bg.border_width = p.collapse_border_width;
        bg.corner_radius = 8.0f;
        theme->collapse_container.background = bg;
    }

    // Tab container
    {
        StyleBox bg;
        bg.bg_color = p.tab_bg;
        bg.border_color = p.tab_border;
        bg.border_width = p.tab_border_width;
        bg.corner_radius = p.tab_corner_radius;
        theme->tab_container.background = bg;

        StyleBox tab_bg;
        tab_bg.bg_color = p.tab_bar_bg;
        tab_bg.border_width = 0.0f;
        tab_bg.corner_radius = 0.0f;
        theme->tab_container.tab_background = tab_bg;

        StyleBox tab_normal;
        tab_normal.bg_color = p.tab_btn_normal_bg;
        tab_normal.border_width = 0.0f;
        tab_normal.corner_radius = p.tab_button_corner_radius;
        theme->tab_container.tab_button_normal = tab_normal;

        StyleBox tab_pressed;
        tab_pressed.bg_color = p.tab_btn_pressed_bg;
        tab_pressed.border_width = 0.0f;
        tab_pressed.corner_radius = p.tab_button_corner_radius;
        theme->tab_container.tab_button_pressed = tab_pressed;
    }

    // Popup menu
    {
        StyleBox bg;
        bg.bg_color = p.popup_bg;
        bg.border_color = p.popup_border;
        bg.border_width = p.popup_border_width;
        bg.corner_radius = p.popup_corner_radius;
        bg.shadow_color = p.popup_shadow;
        bg.shadow_size = p.popup_shadow_size;
        theme->popup_menu.background = bg;

        StyleBox item_normal;
        item_normal.bg_color = ColorU(255, 255, 255, 0);
        item_normal.border_width = 0.0f;
        item_normal.corner_radius = p.popup_item_corner_radius;
        theme->popup_menu.item_normal = item_normal;

        StyleBox item_hovered;
        item_hovered.bg_color = p.popup_item_hovered;
        item_hovered.border_width = 0.0f;
        item_hovered.corner_radius = p.popup_item_corner_radius;
        theme->popup_menu.item_hovered = item_hovered;
    }

    // Text edit
    {
        StyleBox normal;
        normal.bg_color = p.input_bg;
        normal.border_color = p.input_border;
        normal.border_width = p.input_border_width;
        normal.corner_radius = 8.0f;
        theme->text_edit.normal = normal;

        StyleBox focused;
        focused.bg_color = p.input_bg;
        focused.border_color = p.accent;
        focused.border_width = p.input_focused_border_width;
        focused.corner_radius = 8.0f;
        theme->text_edit.focused = focused;

        theme->text_edit.caret.color = p.input_caret;
        theme->text_edit.caret.width = p.input_caret_width;

        StyleBox selection;
        selection.bg_color = p.input_selection;
        selection.border_width = 0.0f;
        selection.corner_radius = p.input_selection_corner_radius;
        theme->text_edit.selection = selection;
    }

    // Slider
    {
        theme->slider.unfilled = p.slider_unfilled;
        theme->slider.filled = p.accent;
        theme->slider.grabber_border = p.accent;
        theme->slider.grabber_fill = p.slider_grabber_fill;
        theme->slider.grabber_fill_hovered = p.slider_grabber_hovered;
        theme->slider.grabber_fill_pressed = p.slider_grabber_pressed;

        StyleBox focused;
        focused.bg_color = ColorU::transparent_black();
        focused.border_color = p.slider_focused_border;
        focused.border_width = p.slider_focused_border_width;
        focused.corner_radius = 8.0f;
        theme->slider.focused = focused;
    }

    // Progress bar
    {
        StyleBox bg;
        bg.bg_color = p.progress_bg;
        bg.border_width = 0.0f;
        bg.corner_radius = p.progress_corner_radius;
        theme->progress_bar.background = bg;

        StyleBox fill;
        fill.bg_color = p.progress_fill;
        fill.border_width = 0.0f;
        fill.corner_radius = p.progress_corner_radius;
        theme->progress_bar.fill = fill;

        StyleBox fg;
        fg.bg_color = ColorU::transparent_black();
        fg.border_color = p.progress_border;
        fg.border_width = p.progress_border_width;
        fg.corner_radius = p.progress_corner_radius;
        theme->progress_bar.foreground = fg;
    }

    // Grid container
    {
        theme->grid_container.line_color = p.grid_line_color;
        theme->grid_container.line_glow_color = p.grid_line_glow_color;
    }

    return theme;
}

} // namespace

std::shared_ptr<Theme> Theme::default_dark() {
    ThemePalette p;
    p.accent = ColorU(70, 150, 235);
    p.text = ColorU(200, 200, 200);
    p.label_text = ColorU(200, 200, 200);
    p.text_disabled = ColorU(200, 200, 200, 100);

    p.btn_bg = ColorU(32, 32, 32);
    p.btn_bg_hovered = ColorU(41, 41, 41);
    p.btn_bg_pressed = ColorU(45, 45, 45);
    p.btn_bg_disabled = ColorU(32, 32, 32, 100);
    p.btn_border = ColorU(67, 67, 67);
    p.btn_border_hovered = ColorU(67, 67, 67);
    p.btn_border_disabled = ColorU(67, 67, 67, 150);
    p.btn_border_width = 2.0f;
    p.btn_pressed_border_width = 2.0f;
    p.btn_focused_border_width = 2.0f;
    p.btn_disabled_border_width = 0.0f;
    p.btn_disabled_corner_radius = 0.0f;

    p.panel_bg = ColorU(32, 32, 32, 255);
    p.panel_border = ColorU(75, 75, 75, 100);
    p.panel_border_width = 2.0f;
    p.panel_corner_radius = 8.0f;
    p.panel_shadow_size = 0.0f;

    p.collapse_accent = ColorU(86, 170, 114, 255);
    p.collapse_bg = ColorU(32, 32, 32, 255);
    p.collapse_border = ColorU(86, 170, 114, 255);
    p.collapse_border_width = 1.0f;

    p.tab_bg = ColorU(32, 32, 32);
    p.tab_bar_bg = ColorU(40, 40, 40);
    p.tab_btn_normal_bg = ColorU(40, 40, 40);
    p.tab_btn_pressed_bg = ColorU(32, 32, 32);
    p.tab_border_width = 0.0f;
    p.tab_corner_radius = 0.0f;
    p.tab_button_corner_radius = 0.0f;

    p.popup_bg = ColorU(32, 32, 32, 255);
    p.popup_border = ColorU(75, 75, 75, 100);
    p.popup_item_hovered = p.accent;
    p.popup_border_width = 2.0f;
    p.popup_corner_radius = 8.0f;
    p.popup_shadow_size = 0.0f;
    p.popup_item_corner_radius = 0.0f;

    p.input_bg = ColorU(10, 10, 10);
    p.input_caret = ColorU(200, 200, 200);
    p.input_selection = p.accent;
    p.input_border_width = 0.0f;
    p.input_focused_border_width = 2.0f;
    p.input_caret_width = 1.5f;
    p.input_selection_corner_radius = 0.0f;

    p.slider_unfilled = ColorU(85, 85, 85);
    p.slider_grabber_fill = ColorU(200, 200, 200);
    p.slider_grabber_hovered = ColorU(235, 235, 235);
    p.slider_grabber_pressed = ColorU(235, 235, 235, 150);
    p.slider_focused_border = p.accent;
    p.slider_focused_border_width = 2.0f;

    p.progress_bg = ColorU(27, 27, 27, 255);
    p.progress_fill = ColorU(199, 84, 80);
    p.progress_border = ColorU(200, 200, 200, 255);
    p.progress_border_width = 2.0f;
    p.progress_corner_radius = 8.0f;

    p.grid_line_color = ColorU(255, 255, 255, 30);
    p.grid_line_glow_color = ColorU(255, 255, 255, 240);

    return build_theme(p);
}

std::shared_ptr<Theme> Theme::default_light() {
    ThemePalette p;
    p.accent = ColorU(90, 170, 255);
    p.text = ColorU(55, 55, 55);
    p.label_text = ColorU(55, 55, 55);
    p.text_disabled = ColorU(55, 55, 55, 100);

    p.btn_bg = ColorU(223, 223, 223);
    p.btn_bg_hovered = ColorU(210, 210, 210);
    p.btn_bg_pressed = ColorU(210, 210, 210, 255);
    p.btn_bg_disabled = ColorU(223, 223, 223, 100);
    p.btn_border = ColorU(188, 188, 188);
    p.btn_border_hovered = ColorU(188, 188, 188);
    p.btn_border_disabled = ColorU(188, 188, 188, 150);
    p.btn_border_width = 2.0f;
    p.btn_pressed_border_width = 2.0f;
    p.btn_focused_border_width = 2.0f;
    p.btn_disabled_border_width = 0.0f;
    p.btn_disabled_corner_radius = 0.0f;

    p.panel_bg = ColorU(223, 223, 223);
    p.panel_border = ColorU(180, 180, 180, 100);
    p.panel_border_width = 2.0f;
    p.panel_corner_radius = 8.0f;
    p.panel_shadow_size = 0.0f;

    p.collapse_accent = ColorU(86, 170, 114, 255);
    p.collapse_bg = ColorU(223, 223, 223, 255);
    p.collapse_border = ColorU(86, 170, 114, 255);
    p.collapse_border_width = 1.0f;

    p.tab_bg = ColorU(200, 200, 200);
    p.tab_bar_bg = ColorU(230, 230, 230);
    p.tab_btn_normal_bg = ColorU(230, 230, 230);
    p.tab_btn_pressed_bg = ColorU(200, 200, 200);
    p.tab_border_width = 0.0f;
    p.tab_corner_radius = 0.0f;
    p.tab_button_corner_radius = 0.0f;

    p.popup_bg = ColorU(223, 223, 223, 255);
    p.popup_border = ColorU(180, 180, 180, 100);
    p.popup_item_hovered = p.accent;
    p.popup_border_width = 2.0f;
    p.popup_corner_radius = 8.0f;
    p.popup_shadow_size = 0.0f;
    p.popup_item_corner_radius = 0.0f;

    p.input_bg = ColorU(232, 232, 232);
    p.input_caret = ColorU(55, 55, 55);
    p.input_selection = p.accent;
    p.input_border_width = 0.0f;
    p.input_focused_border_width = 2.0f;
    p.input_caret_width = 1.5f;
    p.input_selection_corner_radius = 0.0f;

    p.slider_unfilled = ColorU(170, 170, 170);
    p.slider_grabber_fill = ColorU(220, 220, 220);
    p.slider_grabber_hovered = ColorU(255, 255, 255);
    p.slider_grabber_pressed = ColorU(255, 255, 255, 150);
    p.slider_focused_border = p.accent;
    p.slider_focused_border_width = 2.0f;

    p.progress_bg = ColorU(200, 200, 200, 255);
    p.progress_fill = ColorU(199, 84, 80);
    p.progress_border = ColorU(140, 140, 140, 255);
    p.progress_border_width = 2.0f;
    p.progress_corner_radius = 8.0f;

    p.grid_line_color = ColorU(0, 0, 0, 35);
    p.grid_line_glow_color = ColorU(0, 0, 0, 140);

    return build_theme(p);
}

std::shared_ptr<Theme> Theme::modern_dark() {
    ThemePalette p;
    p.accent = ColorU(96, 165, 250);
    p.text = ColorU(241, 245, 249);
    p.label_text = ColorU(226, 232, 240);
    p.text_disabled = ColorU(148, 163, 184, 115);

    p.btn_bg = ColorU(39, 44, 54);
    p.btn_bg_hovered = ColorU(50, 56, 69);
    p.btn_bg_pressed = ColorU(31, 35, 43);
    p.btn_bg_disabled = ColorU(30, 34, 42, 140);
    p.btn_border = ColorU(63, 71, 86);
    p.btn_border_hovered = ColorU(82, 92, 110);
    p.btn_border_disabled = ColorU(55, 62, 75, 110);
    p.btn_focused_bg = ColorU(96, 165, 250, 18);
    p.btn_shadow = ColorU(0, 0, 0, 40);
    p.btn_shadow_size = 2.0f;
    p.btn_shadow_size_hovered = 4.0f;

    p.panel_bg = ColorU(26, 29, 36);
    p.panel_border = ColorU(52, 58, 70, 180);
    p.panel_shadow = ColorU(0, 0, 0, 70);

    p.collapse_accent = ColorU(59, 130, 246);
    p.collapse_bg = ColorU(26, 29, 36);
    p.collapse_border = ColorU(59, 130, 246, 180);

    p.tab_bg = ColorU(26, 29, 36);
    p.tab_bar_bg = ColorU(19, 22, 27);
    p.tab_btn_normal_bg = ColorU(35, 40, 50);
    p.tab_btn_pressed_bg = ColorU(35, 40, 50);
    p.tab_button_corner_radius = 0;
    p.tab_border = ColorU(52, 58, 70, 160);

    p.popup_bg = ColorU(30, 34, 43);
    p.popup_border = ColorU(66, 74, 90, 200);
    p.popup_shadow = ColorU(0, 0, 0, 110);
    p.popup_item_hovered = ColorU(96, 165, 250, 52);

    p.input_bg = ColorU(17, 19, 24);
    p.input_border = ColorU(52, 58, 70);
    p.input_caret = p.accent;
    p.input_selection = ColorU(96, 165, 250, 90);

    p.slider_unfilled = ColorU(58, 65, 79);
    p.slider_grabber_fill = ColorU(241, 245, 249);
    p.slider_grabber_hovered = ColorU(255, 255, 255);
    p.slider_grabber_pressed = ColorU(219, 234, 254);
    p.slider_focused_border = ColorU(96, 165, 250, 180);

    p.progress_bg = ColorU(39, 44, 54);
    p.progress_fill = p.accent;

    p.grid_line_color = ColorU(148, 163, 184, 38);
    p.grid_line_glow_color = ColorU(96, 165, 250, 210);

    return build_theme(p);
}

std::shared_ptr<Theme> Theme::modern_light() {
    ThemePalette p;
    p.accent = ColorU(37, 99, 235);
    p.text = ColorU(15, 23, 42);
    p.label_text = ColorU(30, 41, 59);
    p.text_disabled = ColorU(100, 116, 139, 130);

    p.btn_bg = ColorU(255, 255, 255);
    p.btn_bg_hovered = ColorU(248, 250, 252);
    p.btn_bg_pressed = ColorU(241, 245, 249);
    p.btn_bg_disabled = ColorU(241, 245, 249, 180);
    p.btn_border = ColorU(203, 213, 225);
    p.btn_border_hovered = ColorU(148, 163, 184);
    p.btn_border_disabled = ColorU(226, 232, 240, 180);
    p.btn_focused_bg = ColorU(37, 99, 235, 14);
    p.btn_shadow = ColorU(15, 23, 42, 16);
    p.btn_shadow_size = 2.0f;
    p.btn_shadow_size_hovered = 4.0f;

    p.panel_bg = ColorU(248, 250, 252);
    p.panel_border = ColorU(226, 232, 240);
    p.panel_shadow = ColorU(15, 23, 42, 20);

    p.collapse_accent = ColorU(59, 130, 246);
    p.collapse_bg = ColorU(255, 255, 255);
    p.collapse_border = ColorU(59, 130, 246, 180);

    p.tab_bg = ColorU(255, 255, 255);
    p.tab_bar_bg = ColorU(241, 245, 249);
    p.tab_btn_normal_bg = ColorU(255, 255, 255);
    p.tab_btn_pressed_bg = ColorU(255, 255, 255);
    p.tab_button_corner_radius = 0;
    p.tab_border = ColorU(226, 232, 240);

    p.popup_bg = ColorU(255, 255, 255);
    p.popup_border = ColorU(226, 232, 240);
    p.popup_shadow = ColorU(15, 23, 42, 32);
    p.popup_item_hovered = ColorU(37, 99, 235, 28);

    p.input_bg = ColorU(255, 255, 255);
    p.input_border = ColorU(203, 213, 225);
    p.input_caret = p.accent;
    p.input_selection = ColorU(37, 99, 235, 65);

    p.slider_unfilled = ColorU(203, 213, 225);
    p.slider_grabber_fill = ColorU(255, 255, 255);
    p.slider_grabber_hovered = ColorU(248, 250, 252);
    p.slider_grabber_pressed = ColorU(219, 234, 254);
    p.slider_focused_border = ColorU(37, 99, 235, 180);

    p.progress_bg = ColorU(226, 232, 240);
    p.progress_fill = p.accent;

    p.grid_line_color = ColorU(15, 23, 42, 32);
    p.grid_line_glow_color = ColorU(37, 99, 235, 160);

    return build_theme(p);
}

void Theme::load_font(const GuiContext* context, const std::string& font_path) {
    const auto new_font = Font::from_file(context, get_asset_dir(font_path));
    if (new_font) {
        font = new_font;
    } else {
        Logger::warn("Font not found: " + font_path, "vecgui");
    }
}

} // namespace vecgui
