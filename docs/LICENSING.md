# Licensing and distribution scope

The project adopted **GPL-2.0-or-later** for its original code on 2026-10-11,
with no warranty. The root [LICENSE](../LICENSE) contains GPL version 2 and
the grant permits version 2 or any later version at the recipient's option.
This does not relicense material owned by third parties.

| Scope | License / treatment |
| --- | --- |
| Original project code, including the WPF launcher, vector landscape, build and update tools | GPL-2.0-or-later |
| Existing xboxrecomp runtime code | Existing MIT license, except files with other explicit notices |
| APU files including `apu_dsp.c` and `apu_vp.c` | Preserve the individual LGPL headers, upstream attribution and accompanying license texts |
| `vendor/xboxrecomp/src/apu/dsp/` interpreter and adapter code | GPL-2.0-or-later with original notices and `interp/COPYING` retained |
| `vendor/xboxrecomp/tests/dsp_interpreter/` diagnostic C code | GPL-2.0-or-later |
| .NET, embedded Python, Capstone, LLVM-MinGW and other dependencies | Review the exact versions and their respective licenses and notices before distribution |
| Disc images, executables from the disc, game assets, fonts, generated game code and firmware | Supplied or generated locally and excluded from publication |

The runtime is a [separately pinned checkout](https://github.com/Revan67/xboxrecomp/tree/d6c032e16a0f247ff19e1171ed959229370400f5).
Preserve its MIT grant, file-specific headers and [third-party notices](https://github.com/Revan67/xboxrecomp/blob/d6c032e16a0f247ff19e1171ed959229370400f5/NOTICE).
The APU file headers refer to version 2 or later while the runtime notice
lists LGPL 2.1 or later. Keep both records and review the version choice before
binary distribution. Modified GPL-derived code remains GPL.

The shared gameplay build links the interpreter for guarded GP command execution.
The [current service](../BUILD.md#what-the-script-uses) covers the relocated
load and guarded updates for the lifetime of the active mapping. Full DSP-produced playback remains open.
Distribution of the combined executable must satisfy the GPL and preserve
applicable MIT and other third-party notices. Directory labels do not exempt a
linked combined program from GPL requirements. See the
[GNU GPL FAQ on combining modules](https://www.gnu.org/licenses/old-licenses/gpl-2.0-faq.html#GPLStaticVsDynamic).

## Source and release review

The repository publishes launcher source and the build recipes. A clean checkout
uses the original vector landscape and a text heading. Keep local illustrations,
logos, screenshots, debugging captures, personal logs, saves, settings and
credentials out of commits, packages and public issues. Game text uses font
data read at runtime from the player's own copy.

Before distributing a binary, review every linked and bundled component,
including .NET runtime components, the portable compiler and host libraries.
Check the actual archive, its `portable/notices` and `portable/py/LICENSE.txt`,
and the corresponding source and build scripts for that exact version. The
first-play file list serves the local build. Its inclusion alone does not
establish that the source and notice requirements have been met. Verify the
archive excludes game-derived output and any private artwork overrides.
Binary redistribution remains a separate review.
