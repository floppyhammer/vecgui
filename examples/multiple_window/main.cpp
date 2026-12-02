#include <random>

#include "vecgui/app.h"
#include "vecgui/nodes/proxy_window.h"

using namespace vecgui;

/// fixme: currently not working for Vulkan.
class MyNode : public Node {
public:
    ~MyNode() override {
        if (auto btn = open_window_button_weak_.lock()) {
            btn->on_triggered.disconnect(open_conn_id_);
        }
        open_conn_id_ = 0;
        if (auto btn = close_window_button_weak_.lock()) {
            btn->on_triggered.disconnect(close_conn_id_);
        }
        close_conn_id_ = 0;
    }

private:
    std::weak_ptr<Button> open_window_button_weak_;
    std::weak_ptr<Button> close_window_button_weak_;
    SignalConnectionId open_conn_id_ = 0;
    SignalConnectionId close_conn_id_ = 0;

    void on_ready() override {
        auto open_window_button = std::make_shared<Button>();
        open_window_button->set_text("Show window");
        auto close_window_button = std::make_shared<Button>();
        close_window_button->set_text("Hide window");
        auto container = std::make_shared<HBoxContainer>();
        container->add_child(open_window_button);
        container->add_child(close_window_button);

        add_child(container);

        auto sub_window = std::make_shared<ProxyWindow>(Vec2I{480, 320}, -1);
        add_child(sub_window);

        auto label = std::make_shared<Label>();
        label->set_text("This is a sub-window.");
        sub_window->add_child(label);

        auto sub_window_weak = std::weak_ptr(sub_window);
        auto callback1 = [sub_window_weak] {
            if (auto win = sub_window_weak.lock()) {
                win->set_visibility(true);
            }
        };
        open_window_button_weak_ = open_window_button;
        open_conn_id_ = open_window_button->on_triggered.connect(callback1);

        auto callback2 = [sub_window_weak] {
            if (auto win = sub_window_weak.lock()) {
                win->set_visibility(false);
            }
        };
        close_window_button_weak_ = close_window_button;
        close_conn_id_ = close_window_button->on_triggered.connect(callback2);
    }
};

int main() {
    App app({640, 480});

    app.get_tree_root()->add_child(std::make_shared<MyNode>());

    app.main_loop();

    return EXIT_SUCCESS;
}
