# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Hook `OreUI::EditorFacet::navigateUri` and block every scheme outside the allowlist
  (`http`, `https` by default), which cuts the Bedrock resource-pack RCE at the `file:` /
  `ms-*` / `mailto:` execution step.
- Hook `ResourcePackManager::setStack` and remove resource packs that ship both
  `content.zipe` and `hbui/index.html`.
- Purge suspicious packs again on `ClientJoinLevelEvent`, the main entry point for
  server-delivered packs.
- Background scan of `resource_packs`, `development_resource_packs`, `premium_cache` and
  `cache` on startup, with optional on-disk quarantine.
- `config.json` with per-feature switches.
