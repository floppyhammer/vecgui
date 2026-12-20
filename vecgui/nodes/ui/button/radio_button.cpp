#include "radio_button.h"

#include "../../../resources/resource.h"
#include "../../../resources/vector_image.h"

namespace vecgui {

RadioButton::RadioButton() {
    type = NodeType::RadioButton;

    toggle_mode = true;
    icon_tint_mode_ = IconTintMode::FollowAccent;

    label->set_text("Radio Button");
}

void RadioButton::on_ready() {
    Button::on_ready();

    auto context = get_context();
    if (!context) {
        return;
    }

    if (!icon_normal_) {
        icon_normal_ = std::make_shared<VectorImage>(context, get_asset_dir("icons/RadioButton_Unchecked.svg"));
    }
    if (!icon_pressed_) {
        icon_pressed_ = std::make_shared<VectorImage>(context, get_asset_dir("icons/RadioButton_Checked.svg"));
    }
}

} // namespace vecgui
