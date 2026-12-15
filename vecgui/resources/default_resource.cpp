#include "default_resource.h"

#include "font.h"
#include "opensans_regular_ttf.h"
#include "vecgui/servers/engine.h"
#include "vecgui/servers/text_server.h"

#if defined(__APPLE__)
    #include <TargetConditionals.h>
#endif

namespace vecgui {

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
    auto ns = Font::from_file(context, get_asset_dir("fonts/NotoSans-Regular.ttf"));
    text_server->register_fallback_font(Script::Common, ns);
    text_server->register_fallback_font(Script::Arabic,
                                        Font::from_file(context, get_asset_dir("fonts/NotoSansArabic-Regular.ttf")));
    text_server->register_fallback_font(Script::Armenian,
                                        Font::from_file(context, get_asset_dir("fonts/NotoSansArmenian-Regular.ttf")));
    text_server->register_fallback_font(Script::Hangul,
                                        Font::from_file(context, get_asset_dir("fonts/NotoSansKR-Regular.ttf")));
    text_server->register_fallback_font(Script::Han,
                                        Font::from_file(context, get_asset_dir("fonts/NotoSansSC-Regular.ttf")));
    auto jp = Font::from_file(context, get_asset_dir("fonts/NotoSansJP-Regular.ttf"));
    text_server->register_fallback_font(Script::Hiragana, jp);
    text_server->register_fallback_font(Script::Katakana, jp);
    text_server->register_fallback_font(Script::Bengali,
                                        Font::from_file(context, get_asset_dir("fonts/NotoSansBengali-Regular.ttf")));
    text_server->register_fallback_font(Script::Thai,
                                        Font::from_file(context, get_asset_dir("fonts/NotoSansThai-Regular.ttf")));

    // text_server->register_fallback_font(Script::Georgian,
    //                                 Font::from_file(context, get_asset_dir("fonts/NotoSansGeorgian-Regular.ttf")));
    // text_server->register_fallback_font(Script::Gujarati,
    //                                     Font::from_file(context,
    //                                     get_asset_dir("fonts/NotoSansGujarati-Regular.ttf")));
    // text_server->register_fallback_font(Script::Kannada,
    //                                 Font::from_file(context, get_asset_dir("fonts/NotoSansKannada-Regular.ttf")));
    // text_server->register_fallback_font(Script::Khmer,
    //                                     Font::from_file(context, get_asset_dir("fonts/NotoSansKhmer-Regular.ttf")));
    // text_server->register_fallback_font(Script::Malayalam,
    //                                 Font::from_file(context, get_asset_dir("fonts/NotoSansMalayalam-Regular.ttf")));
    // text_server->register_fallback_font(Script::Tamil,
    //                                     Font::from_file(context, get_asset_dir("fonts/NotoSansTamil-Regular.ttf")));
    // text_server->register_fallback_font(Script::Ethiopic,
    //                                 Font::from_file(context, get_asset_dir("fonts/NotoSansEthiopic-Regular.ttf")));

    // Emoji.
    text_server->register_emoji_font(Font::from_file(context, get_asset_dir("fonts/NotoColorEmoji-Regular.ttf")));
#ifdef __ANDROID__
    }
#endif
#endif
}

} // namespace vecgui
