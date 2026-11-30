# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Hook `AppPlatform::launchUri` — the sink every Ore UI facet (the `vanilla.editor` one included)
  ends up in — and block every scheme outside the allowlist (`http`, `https` by default), which
  cuts the Bedrock resource-pack RCE at the `file:` / `ms-*` / `mailto:` execution step.
- Hook `ResourcePackManager::setStack` and cut resource packs that ship both `content.zipe` and
  `hbui/index.html` out of the stack before it is handed to the game.
- Clean the applied stacks again on `ClientJoinLevelEvent`, the main entry point for
  server-delivered packs.
- Background scan of `resource_packs`, `development_resource_packs`, `premium_cache` and
  `cache` on startup, with optional on-disk quarantine.
- `config.json` with per-feature switches.

### Changed

- Adapted to LeviLamina 26.60 (`bedrockdata v26.60.5-client.18`). These used to fail with
  `LNK2019` on 26.60.10 and are no longer referenced:
  - `OreUI::EditorFacet::navigateUri` is not exported any more; the URI guard now hooks the
    virtual `AppPlatform::launchUri` through the live object's vtable slot instead.
  - `ResourcePackManager::removeIf` (and `PackInstance`/`PackReport` copy and move assignment)
    are not exported any more; the pack guard now truncates the stack from the first offending
    pack, before `setStack` applies it.
- See `docs/mcapi-request-26.60.md` for the symbols requested upstream.
