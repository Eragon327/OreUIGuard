#include "oreui_guard/OreUIGuard.h"

#include "ll/api/mod/RegisterHelper.h"

namespace oreui_guard {

OreUIGuard& OreUIGuard::getInstance() {
    static OreUIGuard instance;
    return instance;
}

bool OreUIGuard::load() {
    getSelf().getLogger().debug("Loading...");
    // Code for loading the mod goes here.
    return true;
}

bool OreUIGuard::enable() {
    getSelf().getLogger().debug("Enabling...");
    // Code for enabling the mod goes here.
    return true;
}

bool OreUIGuard::disable() {
    getSelf().getLogger().debug("Disabling...");
    // Code for disabling the mod goes here.
    return true;
}

} // namespace oreui_guard

LL_REGISTER_MOD(oreui_guard::OreUIGuard, oreui_guard::OreUIGuard::getInstance());
