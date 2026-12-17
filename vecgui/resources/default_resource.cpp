#include "default_resource.h"

#include <filesystem>

#include "font.h"
#include "opensans_regular_ttf.h"
#include "vecgui/servers/engine.h"
#include "vecgui/servers/text_server.h"

#if defined(__APPLE__)
    #include <TargetConditionals.h>
#endif

namespace vecgui {

namespace {

std::shared_ptr<Font> load_optional_font(GuiContext* context, const std::string& rel_path) {
    const auto path = get_asset_dir(rel_path);
#ifndef __ANDROID__
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return nullptr;
    }
#endif
    return Font::from_file(context, path);
}

} // namespace

void DefaultResource::init(GuiContext* context, const std::shared_ptr<Theme>& theme) {
    default_theme = theme ? theme : Theme::modern_dark();

    default_font = Font::from_memory(std::vector<char>(std::begin(DEFAULT_FONT_DATA), std::end(DEFAULT_FONT_DATA)));
    assert(default_font);

    // We load fallback fonts differently on iOS and headless Android OffscreenApp.
#if !(defined(__APPLE__) && TARGET_OS_IPHONE)
#ifdef __ANDROID__
    if (context->engine->asset_manager != nullptr) {
#endif
    auto text_server = context->text_server;

    struct FallbackEntry {
        Script script;
        const char* path;
    };
    constexpr FallbackEntry fallback_entries[] = {
        { Script::Common, "fonts/NotoSans-Regular.ttf" },
        { Script::Arabic, "fonts/NotoSansArabic-Regular.ttf" },
        { Script::Armenian, "fonts/NotoSansArmenian-Regular.ttf" },
        { Script::Hangul, "fonts/NotoSansKR-Regular.ttf" },
        { Script::Han, "fonts/NotoSansSC-Regular.ttf" },
        { Script::Bengali, "fonts/NotoSansBengali-Regular.ttf" },
        { Script::Thai, "fonts/NotoSansThai-Regular.ttf" },
    };
    for (const auto& entry : fallback_entries) {
        text_server->register_fallback_font(entry.script, load_optional_font(context, entry.path));
    }

    auto jp = load_optional_font(context, "fonts/NotoSansJP-Regular.ttf");
    text_server->register_fallback_font(Script::Hiragana, jp);
    text_server->register_fallback_font(Script::Katakana, jp);

    // Emoji.
    text_server->register_emoji_font(load_optional_font(context, "fonts/NotoColorEmoji-Regular.ttf"));
#ifdef __ANDROID__
    }
#endif
#endif
}

} // namespace vecgui
