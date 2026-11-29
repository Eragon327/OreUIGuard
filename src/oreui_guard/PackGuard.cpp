#include "oreui_guard/PackGuard.h"

#include "oreui_guard/OreUIGuard.h"
#include "oreui_guard/PackScanner.h"

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/utils/StringUtils.h"
#include "ll/api/utils/SystemUtils.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/deps/core/file/Path.h"
#include "mc/deps/core/resource/ResourcePackStackType.h"
#include "mc/resources/PackInstance.h"
#include "mc/resources/ResourcePack.h"
#include "mc/resources/ResourcePackManager.h"
#include "mc/resources/ResourcePackStack.h"

#include "mc/deps/core/resource/PackIdVersion.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/platform/UUID.h"
#include "mc/resources/Pack.h"
#include "mc/scripting/modules/PackManifest.h"

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

namespace oreui_guard::pack_guard {

namespace {

namespace fs = std::filesystem;

std::atomic_bool gPurging{false};

bool hasOreUiOverride(ResourcePack& pack, int subpackIndex) {
    return pack.hasResource(Core::Path{"content.zipe"}, subpackIndex)
        && pack.hasResource(Core::Path{"hbui/index.html"}, subpackIndex);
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
        path = manifest->mLocation->mPath->value;
    }
    if (name.empty()) {
        name = "<unnamed>";
    }
    return fmt::format("{} (uuid {}, path \"{}\")", name, uuid, path);
}

size_t purge(ResourcePackManager& manager) {
    if (gPurging.exchange(true)) {
        return 0;
    }
    size_t removed = 0;
    manager.removeIf([&removed](PackInstance const& instance) {
        auto& pack  = *instance.mPack.get();
        int   index = instance.mSubpackIndex;
        if (!hasOreUiOverride(pack, index)) {
            return false;
        }
        ++removed;
        getLogger().warn("Removed resource pack that overrides Ore UI: {}", describe(instance));
        return true;
    });
    gPurging = false;
    return removed;
}

void quarantine(fs::path const& dir) {
    std::error_code ec;
    fs::path        target = dir;
    target += u8".quarantined";
    fs::rename(dir, target, ec);
    if (ec) {
        getLogger().error("Failed to quarantine \"{}\": {}", dir.string(), ec.message());
    } else {
        getLogger().warn("Quarantined to \"{}\"", target.string());
    }
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    ResourcePackManagerSetStackHook,
    HookPriority::Normal,
    ResourcePackManager,
    &ResourcePackManager::setStack,
    bool,
    std::unique_ptr<ResourcePackStack> stack,
    ResourcePackStackType             stackType
) {
    bool        result = origin(std::move(stack), stackType);
    auto const& cfg    = getConfig().packGuard;
    if (cfg.enabled && cfg.removeAtRuntime) {
        purge(*this);
    }
    return result;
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
        purge(client->getResourcePackManager());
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
