#include "translation_server.h"

#include <pathfinder/prelude.h>
#include <rapidcsv.h>

#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "../common/utils.h"

namespace vecgui {

TranslationServer::TranslationServer() = default;

void TranslationServer::set_locale(const std::string& locale) {
    current_locale_ = locale;
}

std::string TranslationServer::get_translation(std::string tag) {
    const auto& locale_map = db_[current_locale_];

    // Fallback
    if (!locale_map.contains(tag)) {
        return tag;
    }

    return locale_map.at(tag);
}

void TranslationServer::load_translations(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        Logger::error("Failed to open translation file: " + filename, "vecgui");
        return;
    }

    rapidcsv::SeparatorParams sepParams;
    sepParams.mQuotedLinebreaks = true;

    rapidcsv::Document doc(file, rapidcsv::LabelParams(), sepParams);

    const size_t col_count = doc.GetColumnCount();
    if (col_count < 2) {
        return;
    }

    const size_t row_count = doc.GetRowCount();
    const size_t locale_count = col_count - 1;
    auto locale_names = doc.GetColumnNames();

    for (size_t row_idx = 0; row_idx < row_count; row_idx++) {
        auto row = doc.GetRow<std::string>(row_idx);
        if (row.empty()) {
            continue;
        }

        const auto& tag = row[0];
        for (size_t i = 0; i < locale_count && (1 + i) < row.size(); i++) {
            const auto& locale = locale_names[1 + i];
            db_[locale][tag] = row[1 + i];
        }
    }
}

} // namespace vecgui
