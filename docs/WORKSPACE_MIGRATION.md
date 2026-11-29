# Workspace migration — 2026-10-15

Canonical ID: `the-third-age`; location: `D:\Dev\recomps\projects\the-third-age`.
The former `D:\Dev\ThirdAge` root remains a temporary junction for cached build/test projects, Python environment launchers, pinned research manifests, historical citations and external consumers.

Governance inheritance is in `../AGENTS.md`. Local DSP/controller doctrine, native-handle logging, title/version and preserved playback gates remain authoritative within their scope. Raw/private evidence remains local. Whole-tree preservation records are in ignored `dump/analysis/migration-2026-10-15`.

`research/run_playback_matrix.ps1` now derives the project root from its location; no save-handling or runtime behavior was changed. DSP worker examples use relative paths. Historical evidence/manifests retain original paths and hashes.

Migration validation uses the existing separate gameplay build and silent APU suite. Do not rebuild preserved `build/Release/third_age_recomp.exe`. User deferred game/GPU checks; relocation does not establish runtime, audio/video or hardware equivalence.

Before removing the junction:

- Preserve and separately recreate native-root CMake/Visual Studio build/test trees; validate the same build/test boundary.
- Recreate or validate Python virtual-environment launchers/configuration at the canonical root.
- Resolve current manifest/worker, IDE/chat/emulator and automation consumers; keep historical evidence identity intact.
- Validate old-root-independent workflows, then explicitly retire the junction. Do not recursively delete through it.

See the migration report in shared `research/migrations` for measured results and remaining limits.
