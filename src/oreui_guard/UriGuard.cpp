#include "oreui_guard/UriGuard.h"

#include "oreui_guard/OreUIGuard.h"
#include "oreui_guard/UriPolicy.h"

#include "ll/api/memory/Hook.h"
#include "ll/api/memory/Memory.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/deps/application/AppPlatform.h"

#include <chrono>
#include <mutex>
#include <string>
#include <thread>

namespace oreui_guard::uri_guard {

namespace {

// LeviLamina 26.60 no longer exports OreUI::EditorFacet::navigateUri, so the guard is installed on
// AppPlatform::launchUri instead: every Ore UI facet (the editor one included) ends up there
// before Windows gets the URI. It is a virtual function, so it is reached through the live
// object's vtable and needs no imported symbol.
using LaunchUriFn = void (*)(AppPlatform*, std::string const&);

std::mutex  gMutex;
bool        gHooked   = false;
bool        gClosed   = false;
void*       gTarget   = nullptr;
LaunchUriFn gOriginal = nullptr;

bool shouldBlock(std::string_view uri) {
    auto const& cfg = getConfig().uriGuard;
    if (!cfg.enabled) {
        return false;
    }
    return !uri_policy::isAllowedUri(uri, cfg.allowedSchemes, cfg.blockUnknownScheme);
}

void launchUriDetour(AppPlatform* self, std::string const& uri) {
    if (shouldBlock(uri)) {
        if (getConfig().uriGuard.logBlocked) {
            getLogger().warn("Blocked Ore UI URI launch: \"{}\"", uri);
        }
        return;
    }
    if (gOriginal) {
        gOriginal(self, uri);
    }
}

// @return True if the hook is in place, false if the platform object is not available yet.
bool installLocked() {
    if (gHooked) {
        return true;
    }
    if (gClosed || !getConfig().uriGuard.enabled) {
        return false;
    }

    auto platform = ll::service::getAppPlatform();
    if (!platform) {
        return false;
    }

    auto index = ll::memory::getVtableIndex(ll::memory::toFuncPtr(&AppPlatform::launchUri));
    if (!index) {
        getLogger().error("Failed to resolve the vtable slot of AppPlatform::launchUri, URI guard is inactive");
        gClosed = true;
        return false;
    }

    auto** vtable = *reinterpret_cast<void***>(std::addressof(*platform));
    auto*  target = vtable[*index];
    if (target == nullptr) {
        getLogger().error("AppPlatform::launchUri resolved to a null pointer, URI guard is inactive");
        gClosed = true;
        return false;
    }

    gOriginal = reinterpret_cast<LaunchUriFn>(target);
    if (ll::memory::hook(
            target,
            ll::memory::toFuncPtr(&launchUriDetour),
            reinterpret_cast<void**>(&gOriginal),
            ll::memory::HookPriority::Highest
        )
        != 0) {
        getLogger().error("Failed to hook AppPlatform::launchUri, URI guard is inactive");
        gClosed = true;
        return false;
    }

    gTarget = target;
    gHooked = true;
    getLogger().info("URI guard hooked AppPlatform::launchUri (vtable slot {})", *index);
    return true;
}

} // namespace

void enable() {
    if (!getConfig().uriGuard.enabled) {
        return;
    }
    {
        std::lock_guard lock(gMutex);
        gClosed = false;
        if (installLocked() || gClosed) {
            return;
        }
    }

    // The client is not created yet this early; poll until the platform object shows up.
    std::thread([] {
        for (int i = 0; i < 300; ++i) {
            {
                std::lock_guard lock(gMutex);
                if (installLocked() || gClosed) {
                    return;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        getLogger().error("Timed out waiting for AppPlatform, URI guard is inactive");
    }).detach();
}

void disable() {
    std::lock_guard lock(gMutex);
    gClosed = true;
    if (gHooked) {
        ll::memory::unhook(gTarget, ll::memory::toFuncPtr(&launchUriDetour));
        gHooked   = false;
        gTarget   = nullptr;
        gOriginal = nullptr;
    }
}

} // namespace oreui_guard::uri_guard
