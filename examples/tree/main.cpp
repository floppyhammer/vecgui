#include <random>

#include "vecgui/app.h"

using namespace vecgui;

using Pathfinder::Vec2;
using Pathfinder::Vec3;

class MyNode : public Node {
    void on_ready() override {
        auto collapse = std::make_shared<CollapseContainer>(CollapseButtonType::Default);
        collapse->set_position({100, 100});
        collapse->set_size({400, 300});
        add_child(collapse);

        auto tree = std::make_shared<Tree>();
        tree->set_anchor_flag(AnchorFlag::FullRect);
        collapse->add_child(tree);

        // Set up tree items.
        {
            auto context = get_context();
            auto tree_root = tree->create_item(nullptr, "Root");
            auto child_0 = tree->create_item(tree_root, "Child 0");
            auto grandchild_0 = tree->create_item(child_0, "Grandchild 0");
            auto grandchild_1 = tree->create_item(child_0, "Grandchild 1");
            auto child_1 = tree->create_item(tree_root, "Child 1");
            auto child_2 = tree->create_item(tree_root, "child 2");
        }
    }
};

int main() {
    App app({640, 480});

    app.get_tree_root()->add_child(std::make_shared<MyNode>());

    app.main_loop();

    return EXIT_SUCCESS;
}
