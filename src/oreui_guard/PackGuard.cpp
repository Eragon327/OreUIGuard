#include "oreui_guard/PackGuard.h"

#include "oreui_guard/OreUIGuard.h"
#include "oreui_guard/PackScanner.h"

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/utils/StringUtils.h"
#include "ll/api/utils/SystemUtils.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/deps/core/file/Path.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/resource/ResourcePackStackType.h"
#include "mc/resources/Pack.h"
#include "mc/resources/PackInstance.h"
#include "mc/resources/ResourcePack.h"
#include "mc/resources/ResourcePackManager.h"
#include "mc/resources/ResourcePackStack.h"
#include "mc/scripting/modules/PackManifest.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace oreui_guard::pack_guard {

namespace {

namespace fs = std::filesystem;

// A pack that ships hbui/ is mounted over the game's own Ore UI files, so it is exactly the
// resource-pack RCE. Both markers are needed for the pack to be mounted there.
bool hasOreUiOverride(ResourcePack& pack, int subpackIndex) {
    return pack.hasResource(Core::PathView{"content.zipe"}, subpackIndex)
        && pack.hasResource(Core::PathView{"hbui/index.html"}, subpackIndex);
}

std::string describe(PackInstance const& instance) {
    auto const& impl = *instance.mPack->mImpl;
    std::string name = impl.mNameWithVersionForTelemetry;
    std::string uuid = "?";
    std::string path = "?";
    if (auto const* manifest = impl.mPack->mManifest.get()) {
        if (!manifest->mName->empty()) {
            name = manifest->mName;
        }
        uuid = manifest->mIdentity->mId->asString();
        if (auto const& packPath = manifest->mLocation->mPath->value; !packPath.empty()) {
            path = packPath;
        }
    }
    if (name.empty()) {
        name = "<unnamed>";
    }
    return fmt::format("{} (uuid {}, path \"{}\")", name, uuid, path);
}

// Removes every pack that overrides Ore UI from the given stack.
//
// PackInstance/PackReport expose no usable MCAPI copy or move assignment any more, so elements
// cannot be shifted inside the vector. Instead the stack is truncated from the first offending
// pack on: the vanilla packs before it stay applied, the malicious pack and everything stacked on
// top of it are dropped before the stack is handed to the game.
size_t strip(std::unique_ptr<ResourcePackStack>& stack) {
    if (!stack) {
        return 0;
    }
    auto&  packs    = stack->mStack.get();
    size_t firstBad = packs.size();
    for (size_t i = 0; i < packs.size(); ++i) {
        auto& instance = packs[i];
        if (hasOreUiOverride(*instance.mPack.get(), instance.mSubpackIndex)) {
            firstBad = i;
            getLogger().warn("Blocked resource pack that overrides Ore UI: {}", describe(instance));
            break;
        }
    }
    if (firstBad == packs.size()) {
        return 0;
    }

    size_t dropped = packs.size() - firstBad;
    if (dropped > 1) {
        getLogger().warn("Dropping {} pack(s) stacked above the blocked one", dropped - 1);
    }
    while (packs.size() > firstBad) {
        packs.pop_back();
    }
    return dropped;
}

size_t stripAll(ResourcePackManager& manager) {
    size_t removed  = 0;
    removed        += strip(manager.mLevelStack);
    removed        += strip(manager.mGlobalStack);
    removed        += strip(manager.mTreatmentStack);
    removed        += strip(manager.mBaseGameStack);
    return removed;
}

void quarantine(fs::path const& dir) {
    std::error_code ec;
    fs::path        target  = dir;
    target                 += u8".quarantined";
    fs::rename(dir, target, ec);
    if (ec) {
        getLogger().error("Failed to quarantine \"{}\": {}", dir.string(), ec.message());
    } else {
        getLogger().warn("Quarantined to \"{}\"", target.string());
    }
}

} // namespace

// LeviLamina no longer exports ResourcePackManager::removeIf, so the packs are stripped from the
// incoming stack instead of from the already-applied one: the malicious hbui/ never gets mounted.
LL_TYPE_INSTANCE_HOOK(
    ResourcePackManagerSetStackHook,
    HookPriority::Normal,
    ResourcePackManager,
    &ResourcePackManager::setStack,
    bool,
    std::unique_ptr<ResourcePackStack> stack,
    ResourcePackStackType              stackType
) {
    auto const& cfg = getConfig().packGuard;
    if (cfg.enabled && cfg.removeAtRuntime) {
        strip(stack);
    }
    return origin(std::move(stack), stackType);
}

bool gHooked = false;

void enable() {
    auto const& cfg = getConfig().packGuard;
    if (!cfg.enabled || !cfg.removeAtRuntime) {
        return;
    }
    gHooked = ResourcePackManagerSetStackHook::hook() == 0;
    if (!gHooked) {
        getLogger().error("Failed to hook ResourcePackManager::setStack, runtime pack guard is inactive");
    }
}

void disable() {
    if (gHooked) {
        ResourcePackManagerSetStackHook::unhook();
        gHooked = false;
    }
}

void purgeNow() {
    auto const& cfg = getConfig().packGuard;
    if (!cfg.enabled || !cfg.removeAtRuntime) {
        return;
    }
    if (auto client = ll::service::getClientInstance()) {
        auto removed = stripAll(client->getResourcePackManager());
        if (removed != 0) {
            getLogger().warn("Removed {} suspicious pack(s) after joining a level", removed);
        }
    }
}

void scanDisk() {
    auto const& cfg = getConfig().packGuard;
    if (!cfg.enabled) {
        return;
    }

    std::vector<fs::path> roots;
    // mods root is <game>/mods, so the game directory is two levels above this mod's own folder
    auto gameDir = OreUIGuard::getInstance().getSelf().getModDir().parent_path().parent_path();
    for (auto const* name : {"resource_packs", "development_resource_packs"}) {
        roots.emplace_back(gameDir / name);
    }
    // user data: server pack cache (minecraftpe/packcache), premium_cache, com.mojang packs and worlds
    roots.emplace_back(gameDir / "Minecraft Bedrock");
    if (auto appData = ll::sys_utils::getEnvironmentVariable("APPDATA"); !appData.empty()) {
        roots.emplace_back(fs::path{ll::string_utils::str2u8str(appData)} / "Minecraft Bedrock");
    }
    for (auto const& extra : cfg.extraScanRoots) {
        roots.emplace_back(extra);
    }

    size_t found = 0;
    for (auto const& root : roots) {
        for (auto const& dir : pack_scanner::collectCandidates(root, cfg.scanDepth)) {
            ++found;
            getLogger().warn("Suspicious resource pack (hbui + content.zipe): \"{}\"", dir.string());
            if (cfg.quarantineOnDisk) {
                quarantine(dir);
            }
        }
    }
    if (found == 0) {
        getLogger().info("Resource pack scan finished, nothing suspicious found");
    } else {
        getLogger().warn("Resource pack scan finished, {} suspicious pack(s) found", found);
    }
}

} // namespace oreui_guard::pack_guard
