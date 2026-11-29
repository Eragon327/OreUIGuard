#include "oreui_guard/PackScanner.h"
#include "oreui_guard/UriPolicy.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int gFailures = 0;

static void check(bool ok, std::string const& what) {
    if (!ok) {
        ++gFailures;
        std::cout << "FAIL: " << what << '\n';
    }
}

static void touch(fs::path const& p) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << "x";
}

static void testUri() {
    using namespace oreui_guard::uri_policy;
    std::vector<std::string> const allowed = {"http", "https"};

    std::vector<std::string> const allow = {
        "https://www.minecraft.net",
        "http://example.com/path?q=1",
        "HTTPS://EXAMPLE.COM",
        "  https://example.com",
        "https:/example.com",
    };
    for (auto const& uri : allow) {
        check(isAllowedUri(uri, allowed, true), "should allow: " + uri);
    }

    std::vector<std::string> const block = {
        "file:///C:/Windows/System32/notepad.exe",
        "file:///C:/Windows/System32/cmd.bat",
        "ms-settings:about",
        "ms-calculator://",
        "mailto:someone@example.com",
        "C:\\Windows\\System32\\notepad.exe",
        "javascript:alert(1)",
        "vbscript:msgbox",
        "shell:startup",
        "search-ms:query=secret",
        "cmd:/c calc",
        "powershell:-enc AAAA",
        "\tMS-SETTINGS:about",
        "",
        "no-scheme/path",
        "a:b",
        "://example.com",
        "1http://example.com",
    };
    for (auto const& uri : block) {
        check(!isAllowedUri(uri, allowed, true), "should block: " + uri);
    }

    check(isAllowedUri("file:///tmp/x", allowed, false) == true, "unknown scheme allowed when configured off");
    check(isAllowedUri("ms-settings:about", allowed, false) == true, "guard off allows any scheme");
    check(isAllowedUri("", allowed, false) == true, "guard off allows empty uri");

    check(schemeOf("ms-settings:about") == "ms-settings", "scheme of ms-settings");
    check(schemeOf("HTTPS://x").size() == 5, "scheme of HTTPS");
    check(lowerAscii("Ms-Settings") == "ms-settings", "lower ascii");

    check(isSchemeAllowed("HTTP://x", allowed), "case insensitive allowed scheme");
}

static void testPackScanner() {
    using namespace oreui_guard::pack_scanner;

    auto root = fs::temp_directory_path() / "oreui_guard_test_tree";
    fs::remove_all(root);

    auto malicious = root / "resource_packs" / "evil_pack";
    touch(malicious / "manifest.json");
    touch(malicious / "content.zipe");
    touch(malicious / "hbui" / "index.html");
    touch(malicious / "hbui" / "msg.txt");

    auto noHbui = root / "resource_packs" / "plain_encrypted";
    touch(noHbui / "manifest.json");
    touch(noHbui / "content.zipe");

    auto noZipe = root / "resource_packs" / "ui_pack";
    touch(noZipe / "manifest.json");
    touch(noZipe / "hbui" / "index.html");

    auto nested = root / "cache" / "a" / "b" / "deep_evil";
    touch(nested / "manifest.json");
    touch(nested / "content.zipe");
    touch(nested / "hbui" / "index.html");

    auto found = collectCandidates(root, 8);
    check(found.size() == 2, "expected exactly 2 suspicious packs, got " + std::to_string(found.size()));

    bool hasEvil   = false;
    bool hasNested = false;
    for (auto const& p : found) {
        if (p == malicious) {
            hasEvil = true;
        }
        if (p == nested) {
            hasNested = true;
        }
    }
    check(hasEvil, "top-level malicious pack detected");
    check(hasNested, "nested malicious pack detected");

    check(collectCandidates(root / "missing", 8).empty(), "missing root yields nothing");

    fs::remove_all(root);
}

int main() {
    testUri();
    testPackScanner();
    if (gFailures == 0) {
        std::cout << "all checks passed\n";
        return 0;
    }
    std::cout << gFailures << " check(s) failed\n";
    return 1;
}
