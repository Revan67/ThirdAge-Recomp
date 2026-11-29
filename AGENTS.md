# The Third Age — workspace guidance

This independent repository inherits Governance v1. Read:

1. `D:\Dev\recomps\governance\PROVENANCE.md`
2. `D:\Dev\recomps\governance\GENERAL_RESEARCH_PROTOCOL.md`
3. `D:\Dev\recomps\governance\GAME_RECOMP_PROFILE.md`
4. `D:\Dev\recomps\governance\CONTRIBUTING.md`
5. This guidance, README, `docs/STATUS.md`, `docs/CONTROLLER_BRINGUP.md`, and applicable local investigation/sidecar instructions.

Project ID: `the-third-age`; location is registered in `D:\Dev\recomps\workspace.yaml`.

- Keep the North American original-Xbox title/version and pinned xboxrecomp runtime identity. Preserve all dirty runtime/source/research work; a dirty submodule is not a published dependency.
- Preserve `build/Release/third_age_recomp.exe` as the documented working playback reference. Use separate gameplay and DSP-research builds; do not replace playback with an experimental executable.
- Retain the DSP execution/removal gates in `docs/DSP_EXECUTION_PLAN.md`, approved offline profiles and explicit unresolved/NO-GO dependencies. Migration does not authorize a model change, ACK removal, passthrough removal or new capture.
- Follow native file-handle logging requirements in `docs/PLAYBACK_MATCHED_COMPARISON.md`; managed output redirection previously affected startup/audio behavior. Keep private saves isolated and preserve personal storage.
- DSP workers remain manual, finite, bounded and identity-checked per `research/dsp/README.md`. Do not process queues or change pinned historical manifests as a migration side effect.
- Private media, extracted data, generated game code, raw research and captures stay in ignored local paths. Preserve original input and baseline identities.
- Use two build jobs for migration checks. The main preserved build is not rebuilt; existing silent regression suites and the separate gameplay build provide non-interactive checks. Game/GPU validation is deferred by user instruction.
- Shared summaries use project ID + relative source path. Preserve historical findings, classification limits and superseded conclusions; no retrospective rewrite.
- Read `docs/WORKSPACE_MIGRATION.md` before retiring old-path compatibility or recreating native-root caches/environments.
