# VecGui

**VecGui** is a high-performance, GPU-accelerated vector GUI framework for C++, heavily inspired by the Godot Engine's UI architecture.

[![CMake](https://github.com/floppyhammer/vecgui/actions/workflows/cmake.yml/badge.svg?branch=master)](https://github.com/floppyhammer/vecgui/actions/workflows/cmake.yml)
[![Android](https://github.com/floppyhammer/vecgui/actions/workflows/android.yml/badge.svg?branch=master)](https://github.com/floppyhammer/vecgui/actions/workflows/android.yml)
[![Format](https://github.com/floppyhammer/vecgui/actions/workflows/format.yml/badge.svg?branch=master)](https://github.com/floppyhammer/vecgui/actions/workflows/format.yml)
![License](https://img.shields.io/badge/license-MIT-blue)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS%20%7C%20Android%20%7C%20iOS%20%7C%20Web-lightgrey)
![Backend](https://img.shields.io/badge/backend-Vulkan%20%7C%20Metal%20%7C%20OpenGL-red)

> **Note:** This project is currently under heavy development and APIs are subject to change.

---

## Why VecGui?

Most C++ GUI frameworks are either immediate-mode (like ImGui) which can be hard to manage for complex layouts, or bitmap-based which suffer from blurriness on HiDPI screens. **VecGui** offers a middle ground:

- **Godot-like Workflow**: If you've used Godot, you'll feel right at home. It uses a Node-based scene tree, signals, and a powerful container-based layout system.
- **Pure Vector Rendering**: Powered by [Pathfinder](https://github.com/floppyhammer/pathfinder-cpp), every UI element is rendered as a vector shape on the GPU. This means perfect antialiasing and infinite scalability without any loss in quality.
- **Modern C++**: Built with C++20, utilizing smart pointers and modern memory management practices.

## Features

- **Node-based Scene Management**: Everything is a `Node`. Manage your UI hierarchy intuitively.
- **Advanced Layout Containers**: Includes `HBoxContainer`, `VBoxContainer`, `GridContainer`, and `SplitContainer` with flexible sizing flags (Fill, Shrink, Expand).
- **High-Quality Rendering**: Support for gradients, complex paths, and subpixel text positioning via Pathfinder.
- **Multi-Window & HiDPI**: Native support for multiple windows and arbitrary display scaling.
- **Internationalization (i18n)**: Built-in `TranslationServer` for localized applications.
- **Cross-platform**: Works on Windows, Linux, macOS, Android, iOS, and Web.

## Quick Start

Creating a simple UI with a button in a horizontal container:

```cpp
#include "vecgui/app.h"

using namespace vecgui;

class MyScene : public Node {
    void on_ready() override {
        // 1. Create a container
        auto hbox = std::make_shared<HBoxContainer>();
        hbox->set_separation(10);
        hbox->set_position({100, 100});
        add_child(hbox);

        // 2. Add a button
        auto button = std::make_shared<Button>();
        button->set_text("Click Me!");
        button->set_container_sizing_h(ContainerSizingFlag::Fill);
        hbox->add_child(button);
    }
};

int main() {
    // Initialize App with 1280x720 window
    App app({1280, 720}); 
    
    // Add your scene to the tree
    app.get_tree_root()->add_child(std::make_shared<MyScene>());
    
    // Start the main loop
    app.main_loop();
    
    return 0;
}
```

## Gallery

|                  Buttons                   |                  Widgets                   |
|:------------------------------------------:|:------------------------------------------:|
| ![Example 0](screenshots/screenshot_0.png) | ![Example 1](screenshots/screenshot_1.png) |

|               Layout System                |                Text & i18n                 |
|:------------------------------------------:|:------------------------------------------:|
| ![Example 2](screenshots/screenshot_2.png) | ![Example 3](screenshots/screenshot_3.png) |

## Building

VecGui uses CMake (C++20 required) and depends on the `pathfinder-cpp` git submodule.

### Prerequisites

Clone the repository with submodules:

```bash
git clone --recursive https://github.com/floppyhammer/vecgui.git
cd vecgui
```

On **Linux**, install the required system packages:

```bash
sudo apt-get update
sudo apt-get install -y --no-install-recommends xorg-dev libgl1-mesa-dev libtbb-dev
```

When using the Vulkan backend on Linux or Windows, you also need the Vulkan SDK (Headers and Loader).

### Configure, Build, and Test

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DVECGUI_BUILD_EXAMPLES=ON -DVECGUI_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build --output-on-failure -C Release
```

### CMake Options

| Option | Default | Description |
| --- | :---: | --- |
| `VECGUI_VULKAN` | `ON` | Use Vulkan instead of OpenGL |
| `VECGUI_WINDOW` | `ON` | Build with GLFW dependency and window management |
| `VECGUI_BUILD_EXAMPLES` | `OFF` | Build native examples |
| `VECGUI_BUILD_TESTS` | `OFF` | Build unit tests |
| `VECGUI_BUNDLE_ALL_FONTS` | `ON` | Bundle all fallback and emoji fonts from `assets/fonts` |
| `VECGUI_FONTS` | `""` | Font filenames under `assets/fonts` to bundle when `VECGUI_BUNDLE_ALL_FONTS` is `OFF` |

### Android

The Android example project is located under `examples/android`:

```bash
cd examples/android
./gradlew assembleDebug
```

## License

VecGui is licensed under the [MIT License](LICENSE).

---
*Inspired by Godot. Powered by Pathfinder.*
