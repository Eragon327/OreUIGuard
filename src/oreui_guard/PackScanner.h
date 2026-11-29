#pragma once

#include <filesystem>
#include <system_error>
#include <vector>

namespace oreui_guard::pack_scanner {

namespace fs = std::filesystem;

// A pack that can override Ore UI needs a manifest, an hbui folder and a content.zipe marker file.
inline bool looksLikePackRoot(fs::path const& dir) {
    std::error_code ec;
    return fs::is_regular_file(dir / "manifest.json", ec);
}

inline bool looksLikeOreUiOverride(fs::path const& dir) {
    std::error_code ec;
    return fs::is_directory(dir / "hbui", ec) && fs::is_regular_file(dir / "content.zipe", ec);
}

inline std::vector<fs::path> collectCandidates(fs::path const& root, int maxDepth) {
    std::vector<fs::path> result;
    std::error_code       ec;
    if (!fs::is_directory(root, ec)) {
        return result;
    }
    fs::recursive_directory_iterator       it(root, fs::directory_options::skip_permission_denied, ec);
    fs::recursive_directory_iterator const end;
    if (ec) {
        return result;
    }
    for (; it != end; it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        if (it.depth() >= maxDepth) {
            it.disable_recursion_pending();
        }
        auto const& entry = *it;
        if (!entry.is_directory(ec) || ec) {
            ec.clear();
            continue;
        }
        if (looksLikePackRoot(entry.path()) && looksLikeOreUiOverride(entry.path())) {
            result.push_back(entry.path());
            it.disable_recursion_pending();
        }
    }
    return result;
}

} // namespace oreui_guard::pack_scanner
