#include "input_server.h"

#include <pathfinder/prelude.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "render_server.h"

#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    #define GLFW_INCLUDE_NONE
    #include <GLFW/glfw3.h>
#endif

namespace vecgui {

std::string cpp11_codepoint_to_utf8(char32_t codepoint) {
    std::string result;
    uint32_t cp = static_cast<uint32_t>(codepoint);
    if (cp <= 0x7F) {
        result.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        result.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        result.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        result.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        result.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        // Skip or handle invalid codepoint
    }
    return result;
}

namespace {

struct BoundWindow {
    std::weak_ptr<Pathfinder::WindowBuilder> window_builder_weak;
    std::weak_ptr<Pathfinder::Window> pf_window_weak;
};

} // namespace

struct GlfwData {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    bool cursors_initialized = false;
    GLFWcursor *arrow_cursor = nullptr;
    GLFWcursor *ibeam_cursor = nullptr;
    GLFWcursor *crosshair_cursor = nullptr;
    GLFWcursor *hand_cursor = nullptr;
    GLFWcursor *resize_cursor_h = nullptr;
    GLFWcursor *resize_cursor_v = nullptr;
    GLFWcursor *resize_tlbr_cursor = nullptr;
    GLFWcursor *resize_trbl_cursor = nullptr;
    std::unordered_map<GLFWwindow *, BoundWindow> bound_windows;

    void ensure_cursors() {
        if (cursors_initialized) {
            return;
        }
        cursors_initialized = true;
        // All remaining cursors are destroyed when glfwTerminate is called.
        arrow_cursor = glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
        ibeam_cursor = glfwCreateStandardCursor(GLFW_IBEAM_CURSOR);
        crosshair_cursor = glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
        hand_cursor = glfwCreateStandardCursor(GLFW_HAND_CURSOR);
        resize_cursor_h = glfwCreateStandardCursor(GLFW_HRESIZE_CURSOR);
        resize_cursor_v = glfwCreateStandardCursor(GLFW_VRESIZE_CURSOR);
        resize_tlbr_cursor = glfwCreateStandardCursor(GLFW_RESIZE_NWSE_CURSOR);
        resize_trbl_cursor = glfwCreateStandardCursor(GLFW_RESIZE_NESW_CURSOR);
    }
#endif
};

InputServer::InputServer() {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    glfw_data_ = std::make_shared<GlfwData>();
#endif
}

InputServer::~InputServer() {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    if (glfw_data_) {
        for (auto &[glfw_window, bound] : glfw_data_->bound_windows) {
            if (!glfw_window) {
                continue;
            }
            auto window_builder = bound.window_builder_weak.lock();
            auto pf_window = bound.pf_window_weak.lock();
            if (!window_builder || !pf_window || pf_window->get_glfw_handle() != glfw_window) {
                continue;
            }
            if (pf_window->get_user_pointer() == this) {
                glfwSetCursorPosCallback(glfw_window, nullptr);
                glfwSetMouseButtonCallback(glfw_window, nullptr);
                glfwSetScrollCallback(glfw_window, nullptr);
                glfwSetKeyCallback(glfw_window, nullptr);
                glfwSetCharCallback(glfw_window, nullptr);
                pf_window->set_user_pointer(nullptr);
            }
        }
        glfw_data_->bound_windows.clear();
    }
#endif
}

void InputServer::initialize_window_callbacks(RenderContext *render_context, uint8_t window_index) {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    if (!render_context || !glfw_data_) return;
    auto window_builder = render_context->get_window_builder();
    if (!window_builder) return;
    auto pf_window_sp = window_builder->get_window(window_index).lock();
    if (!pf_window_sp) return;
    auto window = static_cast<GLFWwindow *>(pf_window_sp->get_glfw_handle());
    if (!window) return;

    glfw_data_->ensure_cursors();
    pf_window_sp->set_user_pointer(this);
    glfw_data_->bound_windows[window] = {window_builder, pf_window_sp};

    // A lambda function that doesn't capture anything can be implicitly converted to a regular function pointer.
    auto cursor_position_callback = [](GLFWwindow *window, double x_pos, double y_pos) {
        // Mouse position is under the logical coordinates instead of the physical ones.
        auto *pf_window = static_cast<Pathfinder::Window *>(glfwGetWindowUserPointer(window));
        if (!pf_window) return;
        auto *input_server = static_cast<InputServer *>(pf_window->get_user_pointer());
        if (!input_server) return;

    #if defined(__linux__) || defined(_WIN32)
        // Get DPI scale.
        float dpi_scale_x, dpi_scale_y;
        glfwGetWindowContentScale(window, &dpi_scale_x, &dpi_scale_y);
        assert(dpi_scale_x == dpi_scale_y);
        x_pos /= dpi_scale_x;
        y_pos /= dpi_scale_x;
    #endif

        InputEvent input_event{};
        input_event.type = InputEventType::MouseMotion;
        input_event.window_index = pf_window->window_index;
        input_event.args.mouse_motion.position = {(float)x_pos, (float)y_pos};
        input_server->last_cursor_position = input_server->cursor_position;
        input_server->cursor_position = {(float)x_pos, (float)y_pos};
        input_event.args.mouse_motion.relative = input_server->cursor_position - input_server->last_cursor_position;
        input_server->input_queue.push_back(input_event);
    };
    glfwSetCursorPosCallback(window, cursor_position_callback);

    auto cursor_button_callback = [](GLFWwindow *window, int button, int action, int mods) {
        auto *pf_window = static_cast<Pathfinder::Window *>(glfwGetWindowUserPointer(window));
        if (!pf_window) return;
        auto *input_server = static_cast<InputServer *>(pf_window->get_user_pointer());
        if (!input_server) return;

        InputEvent input_event{};
        input_event.type = InputEventType::MouseButton;
        input_event.window_index = pf_window->window_index;
        input_event.args.mouse_button.button = button;
        input_event.args.mouse_button.pressed = action == GLFW_PRESS;
        input_event.args.mouse_button.position = input_server->cursor_position;
        input_server->input_queue.push_back(input_event);
    };
    glfwSetMouseButtonCallback(window, cursor_button_callback);

    auto cursor_scroll_callback = [](GLFWwindow *window, double x_offset, double y_offset) {
        auto *pf_window = static_cast<Pathfinder::Window *>(glfwGetWindowUserPointer(window));
        if (!pf_window) return;
        auto *input_server = static_cast<InputServer *>(pf_window->get_user_pointer());
        if (!input_server) return;

        InputEvent input_event{};
        input_event.type = InputEventType::MouseScroll;
        input_event.window_index = pf_window->window_index;
        input_event.args.mouse_scroll.x_delta = x_offset;
        input_event.args.mouse_scroll.y_delta = y_offset;

        input_server->input_queue.push_back(input_event);
    };
    glfwSetScrollCallback(window, cursor_scroll_callback);

    auto key_callback = [](GLFWwindow *window, int key, int scancode, int action, int mods) {
        auto *pf_window = static_cast<Pathfinder::Window *>(glfwGetWindowUserPointer(window));
        if (!pf_window) return;
        auto *input_server = static_cast<InputServer *>(pf_window->get_user_pointer());
        if (!input_server) return;

        InputEvent input_event{};
        input_event.type = InputEventType::Key;
        input_event.window_index = pf_window->window_index;

        auto &key_args = input_event.args.key;
        key_args.pressed = action == GLFW_PRESS;
        key_args.repeated = action == GLFW_REPEAT;
        key_args.shift = (mods & GLFW_MOD_SHIFT) != 0;
        key_args.ctrl = (mods & GLFW_MOD_CONTROL) != 0;
        key_args.super = (mods & GLFW_MOD_SUPER) != 0;

        switch (key) {
            case GLFW_KEY_BACKSPACE: {
                key_args.key = KeyCode::Backspace;
            } break;
            case GLFW_KEY_DELETE: {
                key_args.key = KeyCode::Delete;
            } break;
            case GLFW_KEY_LEFT: {
                key_args.key = KeyCode::Left;
            } break;
            case GLFW_KEY_RIGHT: {
                key_args.key = KeyCode::Right;
            } break;
            case GLFW_KEY_UP: {
                key_args.key = KeyCode::Up;
            } break;
            case GLFW_KEY_DOWN: {
                key_args.key = KeyCode::Down;
            } break;
            case GLFW_KEY_HOME: {
                key_args.key = KeyCode::Home;
            } break;
            case GLFW_KEY_END: {
                key_args.key = KeyCode::End;
            } break;
            case GLFW_KEY_PAGE_UP: {
                key_args.key = KeyCode::PageUp;
            } break;
            case GLFW_KEY_PAGE_DOWN: {
                key_args.key = KeyCode::PageDown;
            } break;
            case GLFW_KEY_LEFT_CONTROL: {
                key_args.key = KeyCode::LeftControl;
            } break;
            case GLFW_KEY_RIGHT_CONTROL: {
                key_args.key = KeyCode::RightControl;
            } break;
            case GLFW_KEY_LEFT_SHIFT: {
                key_args.key = KeyCode::LeftShift;
            } break;
            case GLFW_KEY_RIGHT_SHIFT: {
                key_args.key = KeyCode::RightShift;
            } break;
            case GLFW_KEY_LEFT_SUPER: {
                key_args.key = KeyCode::LeftSuper;
            } break;
            case GLFW_KEY_RIGHT_SUPER: {
                key_args.key = KeyCode::RightSuper;
            } break;
            case GLFW_KEY_TAB: {
                key_args.key = KeyCode::Tab;
            } break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER: {
                key_args.key = KeyCode::Enter;
            } break;
            case GLFW_KEY_SPACE: {
                key_args.key = KeyCode::Space;
            } break;
            case GLFW_KEY_ESCAPE: {
                key_args.key = KeyCode::Escape;
            } break;
            case GLFW_KEY_A: {
                key_args.key = KeyCode::A;
            } break;
            case GLFW_KEY_C: {
                key_args.key = KeyCode::C;
            } break;
            case GLFW_KEY_S: {
                key_args.key = KeyCode::S;
            } break;
            case GLFW_KEY_V: {
                key_args.key = KeyCode::V;
            } break;
            case GLFW_KEY_X: {
                key_args.key = KeyCode::X;
            } break;
            case GLFW_KEY_R: {
                key_args.key = KeyCode::R;
            } break;
            case GLFW_KEY_Z: {
                key_args.key = KeyCode::Z;
            } break;
            case GLFW_KEY_F5: {
                key_args.key = KeyCode::F5;
            } break;
            case GLFW_KEY_F10: {
                key_args.key = KeyCode::F10;
            } break;
            case GLFW_KEY_F11: {
                key_args.key = KeyCode::F11;
            } break;
            default: {
                key_args.key = KeyCode::Unknown;
            }
        }

        if (key_args.pressed) {
            input_server->keys_pressed.insert(key_args.key);
        } else if (key_args.repeated) {
        } else {
            input_server->keys_pressed.erase(key_args.key);
        }

        input_server->input_queue.push_back(input_event);
    };
    glfwSetKeyCallback(window, key_callback);

    auto character_callback = [](GLFWwindow *window, unsigned int codepoint) {
        auto *pf_window = static_cast<Pathfinder::Window *>(glfwGetWindowUserPointer(window));
        if (!pf_window) return;
        auto *input_server = static_cast<InputServer *>(pf_window->get_user_pointer());
        if (!input_server) return;

        InputEvent input_event{};
        input_event.type = InputEventType::Text;
        input_event.window_index = pf_window->window_index;
        input_event.args.text.codepoint = codepoint;
        input_server->input_queue.push_back(input_event);
    };

    glfwSetCharCallback(window, character_callback);
#endif
}

void InputServer::clear_events() {
    input_queue.clear();
}

std::string InputServer::get_clipboard() {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    const char *chars = glfwGetClipboardString(nullptr);
    if (!chars) {
        return "";
    }
    return std::string(chars);
#else
    return "";
#endif
}

void InputServer::set_clipboard(const std::string &text) {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    glfwSetClipboardString(nullptr, text.c_str());
#endif
}

void InputServer::set_cursor(RenderContext *render_context, uint8_t window_index, CursorShape shape) {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    if (!render_context || !glfw_data_) return;
    auto window_builder = render_context->get_window_builder();
    if (!window_builder) return;
    auto pf_window = window_builder->get_window(window_index).lock();
    if (!pf_window) return;
    auto window = static_cast<GLFWwindow *>(pf_window->get_glfw_handle());
    if (!window) return;

    glfw_data_->ensure_cursors();

    GLFWcursor *current_cursor{};

    switch (shape) {
        case CursorShape::Arrow: {
            current_cursor = glfw_data_->arrow_cursor;
        } break;
        case CursorShape::IBeam: {
            current_cursor = glfw_data_->ibeam_cursor;
        } break;
        case CursorShape::Crosshair: {
            current_cursor = glfw_data_->crosshair_cursor;
        } break;
        case CursorShape::Hand: {
            current_cursor = glfw_data_->hand_cursor;
        } break;
        case CursorShape::ResizeH: {
            current_cursor = glfw_data_->resize_cursor_h;
        } break;
        case CursorShape::ResizeV: {
            current_cursor = glfw_data_->resize_cursor_v;
        } break;
        case CursorShape::ResizeTlbr: {
            current_cursor = glfw_data_->resize_tlbr_cursor;
        } break;
        case CursorShape::ResizeTrbl: {
            current_cursor = glfw_data_->resize_trbl_cursor;
        } break;
    }

    glfwSetCursor(window, current_cursor);
#endif
}

bool InputServer::is_key_pressed(KeyCode code) const {
    return keys_pressed.find(code) != keys_pressed.end();
}

bool InputServer::is_shift_pressed() const {
    return is_key_pressed(KeyCode::LeftShift) || is_key_pressed(KeyCode::RightShift);
}

bool InputServer::is_ctrl_pressed() const {
    return is_key_pressed(KeyCode::LeftControl) || is_key_pressed(KeyCode::RightControl);
}

bool InputServer::is_super_pressed() const {
    return is_key_pressed(KeyCode::LeftSuper) || is_key_pressed(KeyCode::RightSuper);
}

void InputServer::set_key_pressed(KeyCode code, bool pressed) {
    if (pressed) {
        keys_pressed.insert(code);
    } else {
        keys_pressed.erase(code);
    }
}

void InputServer::set_cursor_captured(RenderContext *render_context, uint8_t window_index, bool captured) {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    if (!render_context) return;
    auto window_builder = render_context->get_window_builder();
    if (!window_builder) return;
    auto pf_window = window_builder->get_window(window_index).lock();
    if (!pf_window) return;
    auto window = static_cast<GLFWwindow *>(pf_window->get_glfw_handle());
    if (!window) return;

    glfwSetInputMode(window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
#endif
}

void InputServer::hide_cursor(RenderContext *render_context, uint8_t window_index) {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    if (!render_context) return;
    auto window_builder = render_context->get_window_builder();
    if (!window_builder) return;
    auto pf_window = window_builder->get_window(window_index).lock();
    if (!pf_window) return;
    auto window = static_cast<GLFWwindow *>(pf_window->get_glfw_handle());
    if (!window) return;

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
#endif
}

void InputServer::restore_cursor(RenderContext *render_context, uint8_t window_index) {
#if !defined(ANDROID) && defined(VECGUI_USE_WINDOW)
    if (!render_context) return;
    auto window_builder = render_context->get_window_builder();
    if (!window_builder) return;
    auto pf_window = window_builder->get_window(window_index).lock();
    if (!pf_window) return;
    auto window = static_cast<GLFWwindow *>(pf_window->get_glfw_handle());
    if (!window) return;

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
#endif
}

} // namespace vecgui
