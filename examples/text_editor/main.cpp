#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "vecgui/app.h"

namespace fs = std::filesystem;
using namespace vecgui;

namespace {

constexpr uintmax_t kMaxEditableFileBytes = 512 * 1024; // 512 KB

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool is_binary_content(const std::string &content) {
    const size_t check_len = std::min<size_t>(content.size(), 4096);
    for (size_t i = 0; i < check_len; ++i) {
        if (content[i] == '\0') {
            return true;
        }
    }
    return false;
}

std::string sanitize_text_for_editor(const std::string &raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        const char c = raw[i];
        if (c == '\r') {
            if (i + 1 < raw.size() && raw[i + 1] == '\n') {
                ++i;
            }
            out.push_back('\n');
        } else if (c == '\t') {
            out.append("    ");
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool directory_has_entries(const fs::path &dir) {
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        return false;
    }
    return it != fs::directory_iterator();
}

std::vector<fs::directory_entry> list_sorted_entries(const fs::path &dir) {
    std::vector<fs::directory_entry> entries;
    std::error_code ec;
    for (const auto &entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
        if (!ec) {
            entries.push_back(entry);
        }
    }

    std::sort(entries.begin(), entries.end(), [](const fs::directory_entry &a, const fs::directory_entry &b) {
        std::error_code ec_a, ec_b;
        const bool a_dir = a.is_directory(ec_a);
        const bool b_dir = b.is_directory(ec_b);
        if (a_dir != b_dir) {
            return a_dir > b_dir;
        }
        return to_lower(a.path().filename().string()) < to_lower(b.path().filename().string());
    });

    return entries;
}

} // namespace

class TextEditorNode : public Node {
public:
    explicit TextEditorNode(fs::path root_dir) : root_dir_(std::move(root_dir)) {
    }

    ~TextEditorNode() override {
        if (auto tree = file_tree_.lock()) {
            tree->on_item_selected.disconnect(tree_select_conn_);
            tree->on_item_collapsed.disconnect(tree_collapse_conn_);
        }
        if (auto edit = editor_.lock()) {
            edit->on_text_changed.disconnect(text_changed_conn_);
            edit->on_caret_moved.disconnect(caret_moved_conn_);
        }
        if (auto btn = refresh_button_.lock()) {
            btn->on_triggered.disconnect(refresh_btn_conn_);
        }
        if (auto mb = menu_bar_.lock()) {
            mb->on_item_selected.disconnect(menu_bar_conn_);
        }
    }

private:
    struct TreeEntry {
        std::weak_ptr<TreeItem> item_weak;
        fs::path path;
        bool is_dir = false;
        bool loaded = false;
        bool is_placeholder = false;
    };

    fs::path root_dir_;
    std::optional<fs::path> current_file_path_;
    bool is_modified_ = false;
    std::string status_message_;

    std::unordered_map<TreeItem *, TreeEntry> tree_entries_;

    std::shared_ptr<VectorImage> folder_icon_;
    std::shared_ptr<VectorImage> file_icon_;

    std::weak_ptr<Tree> file_tree_;
    std::weak_ptr<TextEdit> editor_;
    std::weak_ptr<ScrollContainer> editor_scroll_;
    std::weak_ptr<Label> status_left_label_;
    std::weak_ptr<Label> status_right_label_;
    std::weak_ptr<Label> sidebar_header_label_;
    std::weak_ptr<FileDialog> file_dialog_;

    std::weak_ptr<Button> refresh_button_;
    std::weak_ptr<MenuBar> menu_bar_;
    std::weak_ptr<Panel> sidebar_panel_;
    uint32_t editor_font_size_ = 16;

    SignalConnectionId tree_select_conn_ = 0;
    SignalConnectionId tree_collapse_conn_ = 0;
    SignalConnectionId text_changed_conn_ = 0;
    SignalConnectionId caret_moved_conn_ = 0;
    SignalConnectionId refresh_btn_conn_ = 0;
    SignalConnectionId menu_bar_conn_ = 0;

    void on_ready() override {
        auto context = get_context();
        if (context) {
            folder_icon_ = std::make_shared<VectorImage>(context, get_asset_dir("icons/Folder.svg"));
            file_icon_ = std::make_shared<VectorImage>(context, get_asset_dir("icons/File.svg"));
        }

        // Root background panel.
        auto root_panel = std::make_shared<Panel>();
        root_panel->set_anchor_flag(AnchorFlag::FullRect);
        {
            StyleBox bg;
            bg.bg_color = ColorU(24, 26, 31, 255);
            bg.border_width = 0;
            bg.corner_radius = 0;
            root_panel->theme_override_bg_ = bg;
        }
        add_child(root_panel);

        auto file_dialog = std::make_shared<FileDialog>();
        file_dialog->set_default_path(root_dir_.string());
        root_panel->add_child(file_dialog);
        file_dialog_ = file_dialog;

        auto main_vbox = std::make_shared<VBoxContainer>();
        main_vbox->set_anchor_flag(AnchorFlag::FullRect);
        main_vbox->set_separation(0);
        root_panel->add_child(main_vbox);

        // --- Top Menu Bar ---
        auto menu_bar = std::make_shared<MenuBar>();
        menu_bar->set_container_sizing_h(ContainerSizingFlag::Fill);
        menu_bar->set_bar_height(30.0f);
        {
            StyleBox mb_bg;
            mb_bg.bg_color = ColorU(28, 31, 38, 255);
            mb_bg.border_color = ColorU(48, 52, 62, 255);
            mb_bg.border_width = 1;
            mb_bg.corner_radius = 0;
            menu_bar->theme_override_bg = mb_bg;
        }
        main_vbox->add_child(menu_bar);
        menu_bar_ = menu_bar;

        auto file_menu = menu_bar->add_menu("File").lock();
        file_menu->create_item("New");
        file_menu->create_item("Open...");
        file_menu->create_item("Save");
        file_menu->create_item("Refresh Tree");

        auto edit_menu = menu_bar->add_menu("Edit").lock();
        edit_menu->create_item("Toggle Read-Only");
        edit_menu->create_item("Clear Editor");

        auto view_menu = menu_bar->add_menu("View").lock();
        view_menu->create_item("Toggle Word Wrap");
        view_menu->create_item("Zoom In");
        view_menu->create_item("Zoom Out");
        view_menu->create_item("Reset Zoom");
        view_menu->create_item("Toggle Sidebar");

        // --- Main Split Area (Left Directory Sidebar | Right Text Editor) ---
        auto split_container = std::make_shared<SplitContainer>();
        split_container->set_container_sizing_h(ContainerSizingFlag::Fill);
        split_container->set_container_sizing_v(ContainerSizingFlag::Fill);
        split_container->set_separation(6);
        split_container->set_size({1280, 650});
        split_container->set_split_ratio(0.24f);
        main_vbox->add_child(split_container);

        // Left Sidebar Panel
        auto sidebar_panel = std::make_shared<Panel>();
        sidebar_panel_ = sidebar_panel;
        sidebar_panel->set_custom_minimum_size({180, 120});
        {
            StyleBox sb_bg;
            sb_bg.bg_color = ColorU(28, 30, 36, 255);
            sb_bg.border_color = ColorU(48, 52, 62, 255);
            sb_bg.border_width = 1;
            sb_bg.corner_radius = 0;
            sidebar_panel->theme_override_bg_ = sb_bg;
        }
        split_container->add_child(sidebar_panel);

        auto sidebar_vbox = std::make_shared<VBoxContainer>();
        sidebar_vbox->set_anchor_flag(AnchorFlag::FullRect);
        sidebar_vbox->set_separation(0);
        sidebar_panel->add_child(sidebar_vbox);

        auto sidebar_header_margin = std::make_shared<MarginContainer>();
        sidebar_header_margin->set_margin({10, 6, 8, 6});
        sidebar_header_margin->set_container_sizing_h(ContainerSizingFlag::Fill);
        sidebar_vbox->add_child(sidebar_header_margin);

        auto sidebar_header_hbox = std::make_shared<HBoxContainer>();
        sidebar_header_hbox->set_separation(6);
        sidebar_header_margin->add_child(sidebar_header_hbox);

        auto sidebar_header_label = std::make_shared<Label>();
        sidebar_header_label->set_text("FILES");
        sidebar_header_label->set_font_size(14);
        sidebar_header_label->set_horizontal_alignment(Alignment::Begin);
        sidebar_header_label->set_vertical_alignment(Alignment::Center);
        sidebar_header_label->set_container_sizing_h(ContainerSizingFlag::Fill);
        sidebar_header_label->set_container_sizing_v(ContainerSizingFlag::Fill);
        sidebar_header_hbox->add_child(sidebar_header_label);
        sidebar_header_label_ = sidebar_header_label;

        auto refresh_btn = std::make_shared<Button>();
        refresh_btn->set_text("Refresh");
        refresh_btn->set_custom_minimum_size({64, 24});
        sidebar_header_hbox->add_child(refresh_btn);
        refresh_button_ = refresh_btn;

        auto tree_scroll = std::make_shared<ScrollContainer>();
        tree_scroll->set_container_sizing_h(ContainerSizingFlag::Fill);
        tree_scroll->set_container_sizing_v(ContainerSizingFlag::Fill);
        sidebar_vbox->add_child(tree_scroll);

        auto file_tree = std::make_shared<Tree>();
        file_tree->set_item_height(28);
        file_tree->folding_width = 18;
        tree_scroll->add_child(file_tree);
        file_tree_ = file_tree;

        // Right Editor Area
        auto editor_scroll = std::make_shared<ScrollContainer>();
        editor_scroll->set_custom_minimum_size({300, 120});
        split_container->add_child(editor_scroll);
        editor_scroll_ = editor_scroll;

        auto editor = std::make_shared<TextEdit>();
        editor->set_vertical_alignment(Alignment::Begin);
        editor->set_word_wrap(false);
        editor->set_font_size(16);
        editor->set_line_spacing(4.0f);
        editor->set_padding(12.0f);
        {
            StyleBox ed_normal;
            ed_normal.bg_color = ColorU(20, 22, 26, 255);
            ed_normal.border_width = 0;
            ed_normal.corner_radius = 0;
            editor->theme_override_normal = ed_normal;

            StyleBox ed_focused = ed_normal;
            ed_focused.border_width = 1;
            ed_focused.border_color = ColorU(65, 130, 210, 180);
            editor->theme_override_focused = ed_focused;

            StyleBox ed_readonly = ed_normal;
            ed_readonly.bg_color = ColorU(26, 26, 30, 255);
            editor->theme_override_uneditable = ed_readonly;

            StyleBox ed_sel;
            ed_sel.bg_color = ColorU(55, 110, 180, 160);
            ed_sel.border_width = 0;
            ed_sel.corner_radius = 0;
            editor->theme_override_selection = ed_sel;
        }
        editor_scroll->add_child(editor);
        editor_ = editor;

        // --- Bottom Status Bar ---
        auto status_panel = std::make_shared<Panel>();
        status_panel->set_container_sizing_h(ContainerSizingFlag::Fill);
        status_panel->set_custom_minimum_size({0, 28});
        {
            StyleBox st_bg;
            st_bg.bg_color = ColorU(30, 42, 62, 255);
            st_bg.border_width = 0;
            st_bg.corner_radius = 0;
            status_panel->theme_override_bg_ = st_bg;
        }
        main_vbox->add_child(status_panel);

        auto status_margin = std::make_shared<MarginContainer>();
        status_margin->set_margin({10, 4, 10, 4});
        status_margin->set_anchor_flag(AnchorFlag::FullRect);
        status_panel->add_child(status_margin);

        auto status_hbox = std::make_shared<HBoxContainer>();
        status_hbox->set_separation(12);
        status_margin->add_child(status_hbox);

        auto status_left = std::make_shared<Label>();
        status_left->set_font_size(14);
        status_left->set_horizontal_alignment(Alignment::Begin);
        status_left->set_vertical_alignment(Alignment::Center);
        status_left->set_container_sizing_h(ContainerSizingFlag::Fill);
        status_left->set_container_sizing_v(ContainerSizingFlag::Fill);
        status_hbox->add_child(status_left);
        status_left_label_ = status_left;

        auto status_right = std::make_shared<Label>();
        status_right->set_font_size(14);
        status_right->set_horizontal_alignment(Alignment::End);
        status_right->set_vertical_alignment(Alignment::Center);
        status_right->set_container_sizing_v(ContainerSizingFlag::Fill);
        status_hbox->add_child(status_right);
        status_right_label_ = status_right;

        // Wire signals using weak_ptr.
        std::weak_ptr<TextEditorNode> self_weak = std::dynamic_pointer_cast<TextEditorNode>(shared_from_this());

        tree_select_conn_ = file_tree->on_item_selected.connect([self_weak](TreeItem *item) {
            if (auto self = self_weak.lock()) {
                self->handle_tree_item_selected(item);
            }
        });

        tree_collapse_conn_ = file_tree->on_item_collapsed.connect([self_weak](TreeItem *item, bool collapsed) {
            if (auto self = self_weak.lock()) {
                self->handle_tree_item_collapsed(item, collapsed);
            }
        });

        text_changed_conn_ = editor->on_text_changed.connect([self_weak] {
            if (auto self = self_weak.lock()) {
                self->handle_editor_text_changed();
            }
        });

        caret_moved_conn_ = editor->on_caret_moved.connect([self_weak](RectF caret_rect) {
            if (auto self = self_weak.lock()) {
                self->handle_caret_moved(caret_rect);
            }
        });

        refresh_btn_conn_ = refresh_btn->on_triggered.connect([self_weak] {
            if (auto self = self_weak.lock()) {
                self->populate_root_directory();
            }
        });

        menu_bar_conn_ = menu_bar->on_item_selected.connect([self_weak](uint32_t menu_idx, uint32_t item_idx) {
            if (auto self = self_weak.lock()) {
                self->handle_menu_item_selected(menu_idx, item_idx);
            }
        });

        // Populate current directory tree & open initial file.
        populate_root_directory();
        open_initial_file_or_welcome();
        update_ui_labels();
    }

    void on_input(InputEvent &event) override {
        if (event.type == InputEventType::Key && event.args.key.pressed && !event.consumed) {
            const auto &key_args = event.args.key;
            auto *context = get_context();
            auto *input_server = context ? context->input_server : nullptr;
            const bool ctrl_or_cmd = key_args.ctrl || key_args.super ||
                                     (input_server && (input_server->is_ctrl_pressed() || input_server->is_super_pressed()));

            if (ctrl_or_cmd && key_args.key == KeyCode::S) {
                save_current_file();
                event.consumed = true;
            }
        }
    }

    void populate_root_directory() {
        auto tree = file_tree_.lock();
        if (!tree) {
            return;
        }

        tree_entries_.clear();

        std::string root_name = root_dir_.filename().string();
        if (root_name.empty()) {
            root_name = root_dir_.string();
        }

        if (auto hdr = sidebar_header_label_.lock()) {
            hdr->set_text("DIR: " + root_name);
        }

        auto root_item = tree->create_item(nullptr, root_name);
        root_item->set_icon(folder_icon_);
        tree_entries_[root_item.get()] = {root_item, root_dir_, true, false, false};

        populate_directory_item(tree.get(), root_item, root_dir_);
        root_item->set_collapsed(false);
    }

    void populate_directory_item(Tree *tree, const std::shared_ptr<TreeItem> &parent_item, const fs::path &dir_path) {
        if (!tree || !parent_item) {
            return;
        }

        auto it = tree_entries_.find(parent_item.get());
        if (it != tree_entries_.end()) {
            it->second.loaded = true;
        }

        const auto entries = list_sorted_entries(dir_path);
        for (const auto &entry : entries) {
            std::error_code ec;
            const bool is_dir = entry.is_directory(ec);
            const std::string name = entry.path().filename().string();

            auto child_item = tree->create_item(parent_item, name);
            child_item->set_icon(is_dir ? folder_icon_ : file_icon_);
            tree_entries_[child_item.get()] = {child_item, entry.path(), is_dir, !is_dir, false};

            if (is_dir && directory_has_entries(entry.path())) {
                auto placeholder = tree->create_item(child_item, "...");
                tree_entries_[placeholder.get()] = {placeholder, {}, false, true, true};
                child_item->set_collapsed(true);
            }
        }
    }

    void erase_subtree_entries(TreeItem *item) {
        if (!item) {
            return;
        }
        for (const auto &child : item->get_children()) {
            erase_subtree_entries(child.get());
            tree_entries_.erase(child.get());
        }
    }

    void handle_tree_item_collapsed(TreeItem *item, bool collapsed) {
        if (collapsed || !item) {
            return;
        }

        auto it = tree_entries_.find(item);
        if (it == tree_entries_.end() || !it->second.is_dir || it->second.loaded) {
            return;
        }

        auto item_sp = it->second.item_weak.lock();
        auto tree = file_tree_.lock();
        if (!item_sp || !tree) {
            return;
        }

        const fs::path dir_path = it->second.path;
        erase_subtree_entries(item);
        item->clear_children();
        populate_directory_item(tree.get(), item_sp, dir_path);
    }

    void handle_tree_item_selected(TreeItem *item) {
        if (!item) {
            return;
        }

        auto it = tree_entries_.find(item);
        if (it == tree_entries_.end() || it->second.is_placeholder) {
            return;
        }

        if (it->second.is_dir) {
            status_message_ = "Directory: " + it->second.path.string();
            update_ui_labels();
            return;
        }

        load_file(it->second.path);
    }

    void open_initial_file_or_welcome() {
        const std::vector<std::string> preferred = {"README.md", "CMakeLists.txt"};
        for (const auto &name : preferred) {
            std::error_code ec;
            fs::path candidate = root_dir_ / name;
            if (fs::is_regular_file(candidate, ec)) {
                load_file(candidate);
                return;
            }
        }

        for (const auto &entry : list_sorted_entries(root_dir_)) {
            std::error_code ec;
            if (entry.is_regular_file(ec)) {
                load_file(entry.path());
                return;
            }
        }

        new_file();
        if (auto edit = editor_.lock()) {
            edit->set_text("Welcome to vecgui Text Editor!\nSelect a file from the left sidebar or start typing here.");
            is_modified_ = false;
            status_message_ = "Directory: " + root_dir_.string();
            update_ui_labels();
        }
    }

    void new_file() {
        auto edit = editor_.lock();
        if (!edit) {
            return;
        }

        current_file_path_.reset();
        is_modified_ = false;
        edit->set_editable(true);
        edit->set_text("");
        edit->grab_focus();
        if (auto scroll = editor_scroll_.lock()) {
            scroll->set_hscroll(0);
            scroll->set_vscroll(0);
        }
        status_message_ = "New untitled buffer";
        update_ui_labels();
    }

    void open_file_via_dialog() {
        auto dialog = file_dialog_.lock();
        if (!dialog) {
            return;
        }

        const auto selected = dialog->open();
        if (selected.has_value()) {
            load_file(fs::path(selected.value()));
        }
    }

    void load_file(const fs::path &path) {
        auto edit = editor_.lock();
        if (!edit) {
            return;
        }

        std::error_code ec;
        if (!fs::exists(path, ec) || !fs::is_regular_file(path, ec)) {
            status_message_ = "Cannot open: " + path.string();
            update_ui_labels();
            return;
        }

        const uintmax_t file_size = fs::file_size(path, ec);
        if (!ec && file_size > kMaxEditableFileBytes) {
            current_file_path_ = path;
            is_modified_ = false;
            edit->set_editable(false);
            edit->set_text("[File is too large to preview in editor: " + std::to_string(file_size / 1024) + " KB]");
            status_message_ = "Read-only (file exceeds 512 KB limit)";
            update_ui_labels();
            return;
        }

        std::ifstream ifs(path, std::ios::binary);
        if (!ifs.is_open()) {
            status_message_ = "Failed to open file: " + path.string();
            update_ui_labels();
            return;
        }

        std::ostringstream ss;
        ss << ifs.rdbuf();
        const std::string raw = ss.str();

        if (is_binary_content(raw)) {
            current_file_path_ = path;
            is_modified_ = false;
            edit->set_editable(false);
            edit->set_text("[Binary file cannot be displayed as text]");
            status_message_ = "Read-only (binary file)";
            update_ui_labels();
            return;
        }

        current_file_path_ = path;
        is_modified_ = false;
        edit->set_editable(true);
        edit->set_text(sanitize_text_for_editor(raw));
        edit->grab_focus();

        if (auto scroll = editor_scroll_.lock()) {
            scroll->set_hscroll(0);
            scroll->set_vscroll(0);
        }

        status_message_ = path.string();
        update_ui_labels();
    }

    void save_current_file() {
        auto edit = editor_.lock();
        if (!edit || !edit->is_editable()) {
            return;
        }

        if (!current_file_path_.has_value()) {
            status_message_ = "Cannot save untitled buffer (open a file from the directory first)";
            update_ui_labels();
            return;
        }

        std::ofstream ofs(*current_file_path_, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            status_message_ = "Failed to save: " + current_file_path_->string();
            update_ui_labels();
            return;
        }

        const std::string content = edit->get_text();
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        ofs.close();

        is_modified_ = false;
        status_message_ = "Saved: " + current_file_path_->string();
        update_ui_labels();
    }

    void set_word_wrap(bool enabled) {
        auto edit = editor_.lock();
        auto scroll = editor_scroll_.lock();
        if (edit) {
            edit->set_word_wrap(enabled);
        }
        if (scroll) {
            scroll->enable_hscroll(!enabled);
            if (enabled) {
                scroll->set_hscroll(0);
            }
        }
    }

    void handle_menu_item_selected(uint32_t menu_idx, uint32_t item_idx) {
        auto edit = editor_.lock();
        if (menu_idx == 0) {
            // File
            if (item_idx == 0) {
                new_file();
            } else if (item_idx == 1) {
                open_file_via_dialog();
            } else if (item_idx == 2) {
                save_current_file();
            } else if (item_idx == 3) {
                populate_root_directory();
                status_message_ = "Refreshed file tree.";
                update_ui_labels();
            }
        } else if (menu_idx == 1) {
            // Edit
            if (item_idx == 0 && edit) {
                const bool next_editable = !edit->is_editable();
                edit->set_editable(next_editable);
                status_message_ = next_editable ? "Editor: Editable" : "Editor: Read-Only";
                update_ui_labels();
            } else if (item_idx == 1 && edit) {
                edit->set_text("");
                is_modified_ = true;
                status_message_ = "Cleared editor content.";
                update_ui_labels();
            }
        } else if (menu_idx == 2) {
            // View
            if (item_idx == 0 && edit) {
                const bool next_wrap = !edit->get_word_wrap();
                set_word_wrap(next_wrap);
                status_message_ = next_wrap ? "Word Wrap: ON" : "Word Wrap: OFF";
                update_ui_labels();
            } else if (item_idx == 1 && edit) {
                editor_font_size_ = std::min<uint32_t>(32, editor_font_size_ + 2);
                edit->set_font_size(editor_font_size_);
                status_message_ = "Font Size: " + std::to_string(editor_font_size_);
                update_ui_labels();
            } else if (item_idx == 2 && edit) {
                editor_font_size_ = std::max<uint32_t>(10, editor_font_size_ - 2);
                edit->set_font_size(editor_font_size_);
                status_message_ = "Font Size: " + std::to_string(editor_font_size_);
                update_ui_labels();
            } else if (item_idx == 3 && edit) {
                editor_font_size_ = 16;
                edit->set_font_size(editor_font_size_);
                status_message_ = "Font Size reset to 16";
                update_ui_labels();
            } else if (item_idx == 4) {
                if (auto sidebar = sidebar_panel_.lock()) {
                    const bool next_vis = !sidebar->get_visibility();
                    sidebar->set_visibility(next_vis);
                    status_message_ = next_vis ? "Sidebar: Shown" : "Sidebar: Hidden";
                    update_ui_labels();
                }
            }
        }
    }

    void handle_editor_text_changed() {
        is_modified_ = true;
        update_ui_labels();
    }

    void handle_caret_moved(RectF caret_rect) {
        auto scroll = editor_scroll_.lock();
        if (scroll) {
            const Vec2F view_size = scroll->get_size();
            const float pad = 24.0f;

            float vscroll = static_cast<float>(scroll->get_vscroll());
            if (caret_rect.min_y() - pad < vscroll) {
                vscroll = std::max(0.0f, caret_rect.min_y() - pad);
            } else if (caret_rect.max_y() + pad > vscroll + view_size.y) {
                vscroll = caret_rect.max_y() + pad - view_size.y;
            }
            scroll->set_vscroll(static_cast<int32_t>(vscroll));

            float hscroll = static_cast<float>(scroll->get_hscroll());
            if (caret_rect.min_x() - pad < hscroll) {
                hscroll = std::max(0.0f, caret_rect.min_x() - pad);
            } else if (caret_rect.max_x() + pad > hscroll + view_size.x) {
                hscroll = caret_rect.max_x() + pad - view_size.x;
            }
            scroll->set_hscroll(static_cast<int32_t>(hscroll));
        }

        update_ui_labels();
    }

    void update_ui_labels() {
        std::string file_name = "Untitled";
        if (current_file_path_.has_value()) {
            file_name = current_file_path_->filename().string();
        }
        if (is_modified_) {
            file_name += " *";
        }

        if (auto left = status_left_label_.lock()) {
            const std::string detail = status_message_.empty() ? root_dir_.string() : status_message_;
            left->set_text(file_name + "  |  " + detail);
        }

        if (auto right = status_right_label_.lock()) {
            uint32_t line = 1;
            uint32_t col = 1;
            size_t chars = 0;
            bool editable = true;
            if (auto edit = editor_.lock()) {
                edit->get_caret_line_column(line, col);
                chars = edit->get_text().size();
                editable = edit->is_editable();
            }
            std::string right_text = "Ln " + std::to_string(line) + ", Col " + std::to_string(col) +
                                     "  |  " + std::to_string(chars) + " bytes";
            if (!editable) {
                right_text += "  |  Read-Only";
            } else if (is_modified_) {
                right_text += "  |  Modified";
            }
            right->set_text(right_text);
        }
    }
};

int main(int argc, char **argv) {
    fs::path target_dir = fs::current_path();
    if (argc > 1) {
        std::error_code ec;
        fs::path arg_path = fs::weakly_canonical(fs::path(argv[1]), ec);
        if (!ec && fs::is_directory(arg_path, ec)) {
            target_dir = arg_path;
        }
    }

    App app({1280, 720});
    app.set_window_title("vecgui Text Editor - " + target_dir.string());
    app.get_tree_root()->add_child(std::make_shared<TextEditorNode>(target_dir));

    app.main_loop();

    return EXIT_SUCCESS;
}
