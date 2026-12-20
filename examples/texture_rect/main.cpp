#include "vecgui/app.h"

#include <array>
#include <utility>
#include <vector>

using namespace vecgui;

class MyNode : public Node {
    std::vector<std::shared_ptr<TextureRect>> texture_rects_;

    void on_ready() override {
        auto context = get_context();
        auto raster_image = std::make_shared<RasterImage>(get_asset_dir("duck.png"));
        auto vector_image = std::make_shared<VectorImage>(context, get_asset_dir("icons/Node_Button.svg"));

        constexpr float label_x = 24.0f;
        constexpr float label_width = 160.0f;
        constexpr float vector_col_x = 200.0f;
        constexpr float raster_col_x = 440.0f;
        constexpr float col_width = 200.0f;
        constexpr float tint_bar_y = 16.0f;
        constexpr float header_y = 60.0f;
        constexpr float header_height = 36.0f;
        constexpr float start_y = 104.0f;
        constexpr float row_height = 96.0f;
        constexpr float row_stride = 104.0f;

        auto tint_bar = std::make_shared<HBoxContainer>();
        tint_bar->set_position({label_x, tint_bar_y});
        tint_bar->set_separation(8);
        add_child(tint_bar);

        auto tint_label = std::make_shared<Label>();
        tint_label->set_text("Tint:");
        tint_label->set_font_size(14);
        tint_label->set_vertical_alignment(Alignment::Center);
        tint_bar->add_child(tint_label);

        const std::array<std::pair<const char *, ColorU>, 6> tint_presets = {{
            {"White", ColorU::white()},
            {"Red", ColorU(255, 100, 100, 255)},
            {"Green", ColorU(100, 230, 130, 255)},
            {"Blue", ColorU(100, 160, 255, 255)},
            {"Amber", ColorU(255, 195, 70, 255)},
            {"50% Alpha", ColorU(255, 255, 255, 128)},
        }};

        for (const auto &[preset_name, preset_color] : tint_presets) {
            auto btn = std::make_shared<Button>();
            btn->set_text(preset_name);
            btn->set_container_sizing_h(ContainerSizingFlag::ShrinkStart);
            btn->on_triggered.connect([this, color = preset_color]() {
                for (const auto &rect : texture_rects_) {
                    rect->set_tint(color);
                }
            });
            tint_bar->add_child(btn);
        }

        auto make_title = [&](const std::string &title, float x) {
            auto label = std::make_shared<Label>();
            label->set_text(title);
            label->set_font_size(20);
            label->set_position({x, header_y});
            label->set_size({col_width, header_height});
            label->set_horizontal_alignment(Alignment::Center);
            label->set_vertical_alignment(Alignment::Center);
            add_child(label);
        };

        make_title("Vector Image", vector_col_x);
        make_title("Raster Image", raster_col_x);

        constexpr std::array<std::pair<TextureRect::StretchMode, const char *>, 6> stretch_modes = {{
            {TextureRect::StretchMode::Keep, "Keep"},
            {TextureRect::StretchMode::KeepCentered, "KeepCentered"},
            {TextureRect::StretchMode::Scale, "Scale"},
            {TextureRect::StretchMode::KeepAspect, "KeepAspect"},
            {TextureRect::StretchMode::KeepAspectCentered, "KeepAspectCentered"},
            {TextureRect::StretchMode::KeepCovered, "KeepCovered"},
        }};

        for (size_t i = 0; i < stretch_modes.size(); i++) {
            const float row_y = start_y + static_cast<float>(i) * row_stride;
            const auto [mode, mode_name] = stretch_modes[i];

            auto mode_label = std::make_shared<Label>();
            mode_label->set_text(mode_name);
            mode_label->set_font_size(14);
            mode_label->set_position({label_x, row_y});
            mode_label->set_size({label_width, row_height});
            mode_label->set_horizontal_alignment(Alignment::End);
            mode_label->set_vertical_alignment(Alignment::Center);
            add_child(mode_label);

            auto make_rect = [&](const std::shared_ptr<Image> &image, float x) {
                auto rect = std::make_shared<TextureRect>();
                rect->set_texture(image);
                rect->set_stretch_mode(mode);
                rect->set_position({x, row_y});
                rect->set_size({col_width, row_height});
                rect->debug_box = StyleBox::simple_outline();
                add_child(rect);
                texture_rects_.push_back(rect);
            };

            make_rect(vector_image, vector_col_x);
            make_rect(raster_image, raster_col_x);
        }
    }
};

int main() {
    App app({720, 760});

    app.get_tree_root()->add_child(std::make_shared<MyNode>());

    app.main_loop();

    return EXIT_SUCCESS;
}
