# Third Age documentation

Start with [project status](STATUS.md), the [Windows build guide](../BUILD.md)
and the [playability roadmap](PLAYABILITY_ROADMAP.md). The December 26
checkpoint uses `-CombatCandidate` with the Combined collector. The standard
renderer, older gameplay diagnostics and preserved playback executable have
separate test histories.

## Current gameplay and rendering

- [Gameplay coverage](GAMEPLAY_COVERAGE.md#current-coverage-matrix) tracks
  what was actually played and what still needs a controller or save test.
- [Controller bring-up](CONTROLLER_BRINGUP.md) distinguishes XInput, the
  original USB path and replayed input.
- [New Game transition](NEW_GAME_TRANSITION.md) records the progression
  investigation, including [opening party timing](NEW_GAME_TRANSITION.md#opening-party-and-vblank-publication).
- [Wraith measurements](GPU_EFFECTS_COMPARISON.md#wraith-camera-cut-and-direct-vertex-collection)
  cover the current collector and its comparison limits.
  [D3D12 research](../research/d3d12/README.md) also covers prior experiments.

## Audio and DSP

- [Current command service](../BUILD.md#what-the-script-uses) and
  [native audio work](NATIVE_AUDIO_CANDIDATE.md) describe different levels
  of integration. The [DSP execution plan](DSP_EXECUTION_PLAN.md) records
  which replacement checks remain open.
- [Working audio](WORKING_AUDIO_CHECKPOINT.md), [playback regression](PLAYBACK_REGRESSION_AUDIT.md)
  and [matched comparisons](PLAYBACK_MATCHED_COMPARISON.md) document the
  playback baseline and test methodology.
- [Audio ownership](AUDIO_OWNERSHIP_AUDIT.md), [service decision](AUDIO_SERVICE_DECISION.md)
  and [DSP integration](DSP_INTEGRATION_ASSESSMENT.md) retain the earlier
  design decisions.
- [Register evidence](DSP_REGISTER_RESEARCH.md), [counter assumptions](DSP_COUNTER_EXPERIMENT.md),
  [live input](DSP_LIVE_INPUT_TRACE.md) and [offline sidecar](DSP_COMMAND_SIDECAR.md)
  describe specific experiments. A successful experiment alone does not
  establish hardware timing or audible fidelity.

## Source and research history

- [Intake](INTAKE.md), [front-end trace](FRONTEND_STATE_TRACE.md) and
  [startup comparison](STARTUP_COMPARISON.md) cover earlier builds.
- [Function audit](FUNCTION_DISCOVERY_AUDIT.md) and [review](FUNCTION_DISCOVERY_AUDIT_REVIEW.md),
  [extractor report](GHIDRA_EXTRACTOR_ANALYSIS.md) and [reconciliation](GHIDRA_EXTRACTOR_RECONCILIATION.md)
  separate external leads from verified entries.
- [Workspace migration](WORKSPACE_MIGRATION.md) and [licensing](LICENSING.md)
  cover repository boundaries, private inputs and third-party notices.

Use dates and build identities when reading older entries. Historical
commands can depend on local measurement files. Follow the [build guide](../BUILD.md)
for a fresh checkout.
