# Gameplay coverage

The [December 26 Combined replay](GPU_EFFECTS_COMPARISON.md#optimized-replay-with-screen-effects)
reached Idrial after Wraith Thrust. The December 23 exploration diagnostic
separately reached free movement and the roadside shield. Verify both
sticks on Combined, the next encounter and a cold save/reload.
See the [active roadmap](PLAYABILITY_ROADMAP.md).

## Historical preparation — November 3, 2026

These are the phases in the six-phase user-facing roadmap: exploration/saves,
presentation/audio and broader coverage. They are not claimed complete. The
native candidate still lacks the later effects graph/live service; New Game is
blocked. No game/GPU/listening run was launched for this increment.

## Phase4: exploration and saves

Original retail import-table decoding confirms117 imports, including ordinal198
at241A6C (flush),190(create),236(write),219(read),218(query volume) and233(set
file information). Import presence is not proof the game calls every path.
main.c honors THIRDAGE_SAVE_DIR; kernel_path.c directs UDATA/TDATA under save
storage rather than disc assets. Existing evidence shows title UDATA probing,
not a successful saved game. Native menu input is demonstrated, not movement,
battle targeting, pause/hotplug or controller feedback completeness.

**Implemented / implementation-test result:** Windows kernel_file.c previously
discarded FlushFileBuffers failure and reported success. A narrow checked
adapter now returns success only for successful flush, invalid-handle status
for that failure, and unsuccessful for other host errors; IOSB carries the
same status/zero information. Null IOSB returns invalid parameter. No Windows
error is treated as Xbox hardware evidence; detailed error mapping is incomplete.
POSIX backend is unchanged. tests/audio_resource/test_save_flush.c exercises
the same helper with a disposable synthetic file, successful write/flush/read,
invalid handle/null IOSB and read-only-handle failure:18 checks pass Debug and
Release. Temporary file cleanup succeeded. This tests the host adapter, not the
whole guest thunk, file durability after power loss or title save/load behavior.
The full game/runtime build was not rebuilt in this increment.

Other source risks remain: file-disposition failure is logged then reports
success; allocation fallback does not check every host result; rename class is
not handled in the inspected Windows set-information switch. Their relevance
to actual ThirdAge saves is unverified; do not bulk patch them as proven title
defects. Trace the save transaction before choosing further implementation.

Required route once New Game works: move/camera/interact -> encounter -> cross
area boundary -> save to fresh isolated slot -> quit -> explicitly relaunch ->
load -> compare party, equipment/abilities, progression and position. Repeat
with slot overwrite; cover missing/corrupt save and write failure without
damaging personal storage. Named state comparisons and supported deviations must
be recorded. None of these title routes has passed yet.

## Phase5: presentation and audio

Keep historical legal/movie/textured-menu/audio reference separate from the
muted native-input candidate. Transition PCM has an observed exact32-sample
period and19.5kHz component; repeating voices64..67 are a correlation, not proven
attribution. First native gain-node agreement does not establish tone repair.
Use existing read-only PCM observer for the next relevant comparison, not a new
audio backend. Before listening: verify transition voice ownership, no stale
looping source, bounded output and absence of the known sustained pattern.
Numerical absence alone is not auditory acceptance. Listening requires explicit
user availability and controlled output level.

For the playable slice, check character/scene textures, geometry, depth,
animation, camera, battle menus/target feedback and effects; dialogue, music,
effects onset/termination and pause/resume. Compare equivalent movie/scene/battle
milestones for A/V drift. Later areas may expose different shaders/materials.
No new presentation, listening or synchronization pass is claimed.

## Current coverage matrix

| Route | Current disposition | Required evidence |
| --- | --- | --- |
| Preserved startup/menu playback | Historical scoped pass | Retain exact reference; recheck candidate before promotion |
| Native menu selection | Physical XInput in Standard and USB in a separate diagnostic reached Attack | Check sustained physical input and release during exploration |
| New Game/opening content/first battle | Combined replay reached Idrial. Earlier diagnostic reached Adventure Mode | Retain as regression checks and monitor battle reveal |
| Exploration/event/area transition | Moved beyond the clearing, opened the roadside chest and saw the shield reward | Verify the next encounter, area transition and first save point |
| Save/quit/relaunch/load | Unverified | Persisted game-state comparison, not just host file round-trip |
| Party/ability/equipment changes and later battles | Unverified | Correct costs, targets, effects, rewards and continuity |
| Later scripted content/end-game progression | Unverified | Extend named route coverage; no extrapolation from first area |
| Repeated scene/battle/save cycles | Unverified | Stable state/resources and no hangs or accumulating A/V drift |

Historical November check. Playback and gameplay hashes were 1D263A84… and F5C1D3DC…
respectively (full identities in NATIVE_AUDIO_CANDIDATE.md). Source flush fix
is not in those binaries. No ACK/passthrough/gate changes, commit or push.
