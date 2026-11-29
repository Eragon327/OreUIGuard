#pragma once

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"

#include "oreui_guard/Config.h"

#include <filesystem>
#include <optional>

namespace oreui_guard {

class OreUIGuard {

public:
    static OreUIGuard& getInstance();

    OreUIGuard() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    [[nodiscard]] std::filesystem::path getConfigPath() const;

    [[nodiscard]] Config&       config() { return *mConfig; }
    [[nodiscard]] Config const& config() const { return *mConfig; }

    /// @return True if the mod is loaded successfully.
    bool load();

    /// @return True if the mod is enabled successfully.
    bool enable();

    /// @return True if the mod is disabled successfully.
    bool disable();

    /// @return True if the mod is unloaded successfully.
    bool unload();

private:
    bool loadConfig();

    bool saveConfig();

    ll::mod::NativeMod&   mSelf;
    std::optional<Config> mConfig;
};

Config& getConfig();

ll::io::Logger& getLogger();

} // namespace oreui_guard
