#include "offscreen_app.h"

#include "nodes/render_target.h"
#include "resources/default_resource.h"
#include "servers/engine.h"
#include "servers/input_server.h"
#include "servers/render_server.h"
#include "servers/text_server.h"
#include "servers/vector_server.h"

namespace vecgui {

OffscreenApp::OffscreenApp(std::shared_ptr<Pathfinder::Device> device,
                           std::shared_ptr<Pathfinder::Queue> queue,
                           Vec2I size) {
    // Initialize Servers.
    engine = std::make_unique<Engine>();
    vector_server = std::make_unique<VectorServer>();
    text_server = std::make_unique<TextServer>();
    input_server = std::make_unique<InputServer>();
    render_context = std::make_unique<RenderContext>();
    default_resource = std::make_unique<DefaultResource>();
    translation_server = std::make_unique<TranslationServer>();
    focus_manager = std::make_unique<FocusManager>();

    // Fill the context container.
    context.engine = engine.get();
    context.vector_server = vector_server.get();
    context.text_server = text_server.get();
    context.input_server = input_server.get();
    context.render_context = render_context.get();
    context.default_resource = default_resource.get();
    context.translation_server = translation_server.get();
    context.focus_manager = focus_manager.get();

    render_context->init(nullptr, device, queue);
    vector_server->init(size, device, queue, Pathfinder::RenderMode::Hybrid);

    // Initialize resources.
    default_resource->init(&context);

    // Create a SceneTree with a generic RenderTarget as root.
    tree = std::make_unique<SceneTree>(&context);

    // Ensure root has correct initial size.
    auto root = std::dynamic_pointer_cast<RenderTarget>(tree->get_root());
    root->set_size(size);
    root->when_parent_size_changed(size.to_f32());
}

OffscreenApp::~OffscreenApp() {
    blit_.reset();
    blit_render_pass_.reset();
    tree.reset();
    vector_server->destroy();
    render_context->destroy();
}

void OffscreenApp::update(double dt) {
    // Engine processing.
    engine->tick();

    // Update the scene tree.
    tree->process(dt);

    input_server->clear_events();
}

void OffscreenApp::render(std::shared_ptr<Pathfinder::Texture> target_texture) {
    tree->render();

    auto root_target = std::dynamic_pointer_cast<RenderTarget>(tree->get_root());
    if (!target_texture || !root_target || !root_target->get_vector_target()) {
        return;
    }

    auto device = render_context->get_device();
    auto queue = render_context->get_queue();
    if (!blit_) {
        blit_ = std::make_shared<Pathfinder::Blit>(device, queue, target_texture->get_format());
        blit_render_pass_ = device->create_render_pass(
            target_texture->get_format(), Pathfinder::AttachmentLoadOp::Load, "blit render pass load");
    }

    auto encoder = device->create_command_encoder("blit encoder");
    encoder->begin_render_pass(blit_render_pass_, target_texture, ColorF());
    encoder->set_viewport({{0, 0}, target_texture->get_size()});
    blit_->set_texture(root_target->get_vector_target());
    blit_->draw(encoder);
    encoder->end_render_pass();

    queue->submit(encoder, nullptr);
}

void OffscreenApp::set_render_target_size(Vec2I size) {
    auto root = std::dynamic_pointer_cast<RenderTarget>(tree->get_root());
    root->set_size(size);
    root->when_parent_size_changed(size.to_f32());
}

std::shared_ptr<Node> OffscreenApp::get_tree_root() const {
    return tree->get_root();
}

void OffscreenApp::register_fallback_font(Script script, const std::shared_ptr<Font> &font) {
    text_server->register_fallback_font(script, font);
}

} // namespace vecgui
