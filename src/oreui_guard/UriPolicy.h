#pragma once

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace oreui_guard::uri_policy {

inline std::string_view trimLeft(std::string_view text) {
    constexpr std::string_view junk = " \t\r\n";
    while (!text.empty() && junk.find(text.front()) != std::string_view::npos) {
        text.remove_prefix(1);
    }
    return text;
}

inline std::string lowerAscii(std::string_view text) {
    std::string out{text};
    for (auto& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

// Returns the part before ':' if the URI starts with a well-formed scheme, empty view otherwise.
inline std::string_view schemeOf(std::string_view uri) {
    uri = trimLeft(uri);
    if (uri.empty() || !std::isalpha(static_cast<unsigned char>(uri.front()))) {
        return {};
    }
    for (size_t i = 0; i < uri.size(); ++i) {
        auto c = static_cast<unsigned char>(uri[i]);
        if (c == ':') {
            return uri.substr(0, i);
        }
        if (!std::isalnum(c) && c != '+' && c != '-' && c != '.') {
            return {};
        }
    }
    return {};
}

inline bool isSchemeAllowed(std::string_view uri, std::vector<std::string> const& allowedSchemes) {
    auto scheme = schemeOf(uri);
    if (scheme.empty()) {
        return false;
    }
    auto lower = lowerAscii(scheme);
    for (auto const& allowed : allowedSchemes) {
        if (lowerAscii(allowed) == lower) {
            return true;
        }
    }
    return false;
}

inline bool isAllowedUri(
    std::string_view                uri,
    std::vector<std::string> const& allowedSchemes,
    bool                            blockUnknownScheme
) {
    if (!blockUnknownScheme) {
        return true;
    }
    if (schemeOf(uri).empty()) {
        return false;
    }
    return isSchemeAllowed(uri, allowedSchemes);
}

} // namespace oreui_guard::uri_policy
