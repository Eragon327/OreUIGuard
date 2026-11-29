#include "oreui_guard/UriGuard.h"

#include "oreui_guard/OreUIGuard.h"
#include "oreui_guard/UriPolicy.h"

#include "ll/api/memory/Hook.h"

#include "mc/client/gui/oreui/binding/facets/vanilla_editor/EditorFacet.h"

#include <string>

namespace oreui_guard::uri_guard {

namespace {

bool shouldBlock(std::string_view uri) {
    auto const& cfg = getConfig().uriGuard;
    if (!cfg.enabled) {
        return false;
    }
    return !uri_policy::isAllowedUri(uri, cfg.allowedSchemes, cfg.blockUnknownScheme);
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    EditorFacetNavigateUriHook,
    HookPriority::Highest,
    OreUI::EditorFacet,
    &OreUI::EditorFacet::navigateUri,
    void,
    std::string const& uri
) {
    if (shouldBlock(uri)) {
        if (getConfig().uriGuard.logBlocked) {
            getLogger().warn("Blocked Ore UI navigateUri: \"{}\"", uri);
        }
        return;
    }
    return origin(uri);
}

bool gHooked = false;

void enable() {
    if (!getConfig().uriGuard.enabled) {
        return;
    }
    gHooked = EditorFacetNavigateUriHook::hook() == 0;
    if (!gHooked) {
        getLogger().error("Failed to hook OreUI::EditorFacet::navigateUri, URI guard is inactive");
    }
}

void disable() {
    if (gHooked) {
        EditorFacetNavigateUriHook::unhook();
        gHooked = false;
    }
}

} // namespace oreui_guard::uri_guard
