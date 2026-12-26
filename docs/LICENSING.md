# Licensing and distribution scope

Project decision, 2026-10-11: original ThirdAge-Recomp code is
**GPL-2.0-or-later**, with no warranty. See the root LICENSE for GPL version 2;
the grant permits version 2 or any later version at the recipient's option.
This does not relicense material owned by third parties.

| Scope | License / treatment |
| --- | --- |
| Original project code outside third-party directories | GPL-2.0-or-later |
| Existing xboxrecomp runtime code | Existing MIT license, except files with other explicit notices |
| APU files carrying LGPL notices, including `apu_dsp.c` | Retain their explicit LGPL-2.0-or-later notices; not blanket MIT |
| `vendor/xboxrecomp/src/apu/dsp/` interpreter and adapter code | GPL-2.0-or-later; original notices and `interp/COPYING` retained |
| `vendor/xboxrecomp/tests/dsp_interpreter/` diagnostic C code | GPL-2.0-or-later |
| Other vendored components | Their respective file/package licenses; audit before distributing |
| Game dumps, assets, generated game code and captured firmware | Not licensed by this project; excluded from publication |

The runtime is a separate checkout. Its existing MIT grant is not removed or
replaced. Independently written runtime changes follow that runtime's license
unless explicitly marked otherwise; modified GPL-derived code remains GPL.
The DSP directory README records pinned upstream provenance and local changes.

Both scripted builds link the interpreter for guarded GP command execution.
The [current service](../BUILD.md#what-the-script-uses) covers the relocated
load and up to three live updates. Full DSP-produced playback remains open.
Distribution of the combined executable must satisfy the GPL and preserve
applicable MIT and other third-party notices. Directory labels do not exempt a
linked combined program from GPL requirements. See the
[GNU GPL FAQ on combining modules](https://www.gnu.org/licenses/old-licenses/gpl-2.0-faq.html#GPLStaticVsDynamic).

Before publishing a binary: audit every linked dependency for compatibility,
include license texts/notices, and provide the corresponding source and build
scripts as required by the chosen GPL version. Verify the source package omits
proprietary game data, generated game-derived code, firmware captures, private
logs and credentials. A reproducible user-supplied-dump workflow and its source
distribution implications still require release review; this document does not
declare the current binary ready for redistribution.
