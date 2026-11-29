#pragma once

#include <string>
#include <vector>

namespace oreui_guard {

struct UriGuardConfig {
    bool                     enabled            = true;
    bool                     blockUnknownScheme = true;
    std::vector<std::string> allowedSchemes     = {"http", "https"};
    bool                     logBlocked         = true;
};

struct PackGuardConfig {
    bool                     enabled          = true;
    bool                     removeAtRuntime  = true;
    bool                     scanAtStartup    = true;
    bool                     quarantineOnDisk = false;
    int                      scanDepth        = 8;
    std::vector<std::string> extraScanRoots   = {};
};

struct Config {
    int             version = 1;
    UriGuardConfig  uriGuard{};
    PackGuardConfig packGuard{};
};

} // namespace oreui_guard
