#include "render_target.h"

#include "../common/context.h"
#include "../servers/render_server.h"
#include "../servers/vector_server.h"

namespace vecgui {

RenderTarget::RenderTarget(const Vec2I size) {
    type = NodeType::RenderTarget;
    size_ = size;
}

void RenderTarget::on_ready() {
    auto context = get_context();
    if (context && context->render_context && context->render_context->get_device()) {
        if (!vector_target_) {
            vector_target_ = context->render_context->get_device()->create_texture(
                {size_, Pathfinder::TextureFormat::Rgba8Unorm}, "render target texture");
        }
    }
}

void RenderTarget::update(double dt) {
    // Basic RenderTarget doesn't do much in update.
}

void RenderTarget::pre_draw_propagation() {
    if (!visible_ || !vector_target_) {
        return;
    }

    auto context = get_context();
    if (!context || !context->render_context || !context->vector_server) {
        return;
    }

    if (size_ != vector_target_->get_size() && !size_.is_any_zero()) {
        vector_target_ = context->render_context->get_device()->create_texture(
            {size_, Pathfinder::TextureFormat::Rgba8Unorm}, "render target texture");
    }

    auto vector_server = context->vector_server;

    vector_server->set_global_scale(dpi_scale_);
    vector_server->set_canvas_size(vector_target_->get_size());
    vector_server->set_dst_texture(vector_target_);
}

void RenderTarget::post_draw_propagation() {
    auto context = get_context();
    if (!context || !context->vector_server) {
        return;
    }

    // Submit vector commands.
    context->vector_server->submit_and_clear();
}

Vec2I RenderTarget::get_size() const {
    return size_;
}

void RenderTarget::set_size(Vec2I size) {
    if (size_ == size) return;
    size_ = size;
}

} // namespace vecgui
