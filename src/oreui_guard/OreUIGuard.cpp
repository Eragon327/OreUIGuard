#include "oreui_guard/OreUIGuard.h"

#include "ll/api/Config.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/utils/ErrorUtils.h"

#include "ll/api/event/client/ClientJoinLevelEvent.h"

#include "oreui_guard/PackGuard.h"
#include "oreui_guard/UriGuard.h"

#include <thread>

namespace oreui_guard {

OreUIGuard& OreUIGuard::getInstance() {
    static OreUIGuard instance;
    return instance;
}

std::filesystem::path OreUIGuard::getConfigPath() const { return getSelf().getConfigDir() / u8"config.json"; }

bool OreUIGuard::loadConfig() {
    mConfig.emplace();
    bool res{};
    try {
        res = ll::config::loadConfig(*mConfig, getConfigPath());
    } catch (...) {
        ll::error_utils::printCurrentException(getLogger());
        res = false;
    }
    if (!res) {
        res = ll::config::saveConfig(*mConfig, getConfigPath());
    }
    return res;
}

bool OreUIGuard::saveConfig() { return ll::config::saveConfig(*mConfig, getConfigPath()); }

bool OreUIGuard::load() {
    if (!loadConfig()) {
        return false;
    }
    return true;
}

bool OreUIGuard::enable() {
    if (!mConfig) {
        loadConfig();
    }

    uri_guard::enable();
    pack_guard::enable();

    if (config().packGuard.enabled && config().packGuard.scanAtStartup) {
        std::thread([] { pack_guard::scanDisk(); }).detach();
    }

#ifdef LL_PLAT_C
    ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientJoinLevelEvent>(
        [](auto&) { pack_guard::purgeNow(); }
    );
#endif

    return true;
}

bool OreUIGuard::disable() {
    uri_guard::disable();
    pack_guard::disable();
    saveConfig();
    return true;
}

bool OreUIGuard::unload() { return true; }

Config& getConfig() { return OreUIGuard::getInstance().config(); }

ll::io::Logger& getLogger() { return OreUIGuard::getInstance().getSelf().getLogger(); }

} // namespace oreui_guard

LL_REGISTER_MOD(oreui_guard::OreUIGuard, oreui_guard::OreUIGuard::getInstance());
