# Local XboxRecomp generator

This is the first stage of the portable Windows x64 build. It translates the verified North American version 8 executable to C on the player's machine. It stops before gameplay overlays, native compilation and linking.

## Prepare a release on the development machine

From the Third Age project root, use a 64-bit Python 3.14 installation and Git.

```powershell
.\.venv\Scripts\python.exe -B .\launcher\PortableTools\assemble.py
.\.venv\Scripts\python.exe -B .\launcher\PortableTools\check.py
```

The developer-only assembly step verifies the SHA-256 digests of the [official embeddable CPython distribution](https://www.python.org/ftp/python/3.14.5/), [Capstone wheel](https://pypi.org/project/capstone/5.0.9/#files) and [Capstone LLVM notice](https://github.com/capstone-engine/capstone/blob/5.0.9/LICENSE_LLVM.TXT). It caches them under `build/portable-py/inputs`. It checks out XboxRecomp commit `d6c032e16a0f247ff19e1171ed959229370400f5` in a temporary clone, applies the flag-join and [packed steering](../../scripts/xboxrecomp-rsqrtps.patch) patches in order, and runs the upstream SSE, runtime-helper and flag-join tests before copying the required tools, data and runtime header.

The output directory must be new. For a second build use `assemble.py --out <new-directory>` and `check.py --portable <new-directory>\portable`. Include only `build/portable-py/bundle/portable` from this stage in the release, retaining `py/LICENSE.txt` and the files in `notices`. Never package the parent workspace, game executable, generated code, analysis or logs.

## Run offline in the launcher

```powershell
.\portable\py\python.exe -I -B -X utf8 .\portable\generate.py --root C:\ThirdAge\work
```

`--root` must contain `config/seed_functions.json`, `src/recomp_manual.c` and normally `dump/game_files/default.xbe`. Pass `--xbe <file>` to read the original extracted file from a different directory. The runner checks the XBE identity before creating output. `--work` can override the default private output directory `<root>/build/combat-candidate`.

The launcher must provide a fresh workspace. The generator creates `xbox/tools`, `xbox/templates`, `default_analysis.json` and `recomp/gen` inside it. The private tool copies own all intermediate files. A failed attempt needs a fresh workspace. There is no environment activation, package installation, Git invocation or online step at runtime.

The embedded interpreter uses isolated `python314._pth` search paths. When running other staging scripts that import siblings, explicitly add the trusted scripts directory to `sys.path` in their bootstrap.

## Steering checks

The generator lowers packed RSQRTPS to a four-lane operation. Scalar RSQRTSS stays scalar. The [shared first-play and developer build check](../../scripts/verify_steering.py) verifies the native helper and all four steering and normalization sites in the verified game. This preserves the steering candidate across rebuilds from the disc. Controller discovery, button mapping and dead zones are separate from this math correction.

## Full local check

The quick test uses a synthetic unsupported input and rejects a missing helper, scalar regression or misplaced packed operation. To check a known local dump against a previous trusted generation, run

```powershell
.\.venv\Scripts\python.exe -B .\launcher\PortableTools\check.py --full --compare .\build\gameplay\recomp\gen
```

This sets the generator's PATH to empty, points host Python and Capstone variables at nonexistent locations, verifies the bundled runtime, tests refusal of unsupported inputs and existing output, and compares the generated files byte for byte. A temporary private workspace holds generated output. The test starts no game and changes no saves.
