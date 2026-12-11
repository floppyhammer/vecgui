#pragma once

#include <pathfinder/prelude.h>

#include <cstdint>
#include <vector>

#include "../common/geometry.h"

namespace Pathfinder {
class Window;
}

namespace vecgui {

class RenderContext;

enum class InputEventType {
    MouseButton = 0,
    MouseMotion,
    MouseScroll,
    Key,
    Text,
    Max,
};

enum class KeyCode {
    Unknown = 0,
    LeftControl,
    RightControl,
    LeftShift,
    RightShift,
    LeftSuper,
    RightSuper,
    Tab,
    Enter,
    Space,
    Escape,
    A,
    C,
    S,
    V,
    X,
    R,
    Z,
    Backspace,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    PageUp,
    PageDown,
    Delete,
    F5,
    F10,
    F11,
};

class InputEvent {
public:
    InputEventType type = InputEventType::Max;
    uint8_t window_index = 0;

    union Args {
        struct {
            KeyCode key;
            bool pressed;
            bool repeated;
            bool shift;
            bool ctrl;
            bool super;
        } key{};
        struct {
            uint8_t button;
            bool pressed;
            Vec2F position;
        } mouse_button;
        struct {
            float x_delta;
            float y_delta;
        } mouse_scroll;
        struct {
            Vec2F relative;
            Vec2F position;
        } mouse_motion;
        struct {
            uint32_t codepoint;
        } text;
    } args{};

    bool consumed = false;

    /// True when an ancestor clipping container (`filter_child_input`) determined the pointer is outside its viewport.
    bool pointer_clipped = false;
};

/// Unicode codepoint to UTF8 string.
std::string cpp11_codepoint_to_utf8(char32_t codepoint);

/// wstring to UTF8 string.
std::string ws_to_utf8(std::wstring const& s);

/// UTF8 string to wstring.
std::wstring utf8_to_ws(std::string const& utf8);

enum class CursorShape {
    // The regular arrow cursor.
    Arrow,
    // The text input I-beam cursor shape.
    IBeam,
    // The crosshair shape.
    Crosshair,
    // The hand shape.
    Hand,
    // The horizontal resize arrow shape.
    ResizeH,
    // The vertical resize arrow shape.
    ResizeV,
    ResizeTlbr,
    ResizeTrbl,
};

struct GlfwData;

class InputServer {
public:
    InputServer();
    ~InputServer();

    InputServer(const InputServer&) = delete;
    InputServer& operator=(const InputServer&) = delete;

    void initialize_window_callbacks(RenderContext* render_context, uint8_t window_index);

    void clear_events();

    std::string get_clipboard();
    void set_clipboard(const std::string& text);

    Vec2F cursor_position;
    Vec2F last_cursor_position;

    std::vector<InputEvent> input_queue;

    void set_cursor_captured(RenderContext* render_context, uint8_t window_index, bool captured);

    void hide_cursor(RenderContext* render_context, uint8_t window_index);

    void restore_cursor(RenderContext* render_context, uint8_t window_index);

    void set_cursor(RenderContext* render_context, uint8_t window_index, CursorShape shape);

    bool is_key_pressed(KeyCode code) const;

    bool is_shift_pressed() const;

    bool is_ctrl_pressed() const;

    bool is_super_pressed() const;

    void set_key_pressed(KeyCode code, bool pressed);

private:
    std::shared_ptr<GlfwData> glfw_data_;

    CursorShape target_cursor_shape = CursorShape::Arrow;
    CursorShape current_cursor_shape = CursorShape::Arrow;

    std::set<KeyCode> keys_pressed;
};

} // namespace vecgui
