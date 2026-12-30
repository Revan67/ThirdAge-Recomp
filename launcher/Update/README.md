# Local launcher update contract

The launcher checks [the project's latest stable GitHub release](https://github.com/Revan67/ThirdAge-Recomp/releases/latest) when you select **Check for updates**. A push to `main` leaves installed copies unchanged.
A check reads release metadata. Only the install action downloads a package.
Check and install both require a numeric tag such as `v1.2.0`. Drafts, prereleases
and equal or older versions are excluded. No usable release means the local
installation stays in place.

## Creating a local tester package

From the Third Age root, select the published single-file launcher and a
clean portable toolchain directory. The example assumes the assembly step
has already staged that directory. Use a fresh output path for each run.
Packaging runs offline and never creates a GitHub release. Follow the [assembly guide](../README.md#assemble-a-local-playtest-package) and [release review](../../docs/LICENSING.md#source-and-release-review). A public build should start from a clean source checkout with the vector landscape.

```powershell
& .\.venv\Scripts\python.exe -B .\launcher\Update\package_release.py `
  --tag v0.2.12 --launcher .\build\offline-ui\ThirdAgeLauncher.exe `
  --allowlist .\launcher\release-files.json --base . `
  --portable .\build\portable-bundle --player-docs .\launcher\Player --output .\build\ThirdAge-Portable-v0.2.12
```

The source allowlist in `APPROVED` covers the public source files. Add any
future source files explicitly before packaging. The optional `--portable`
argument names the directory **containing** `py`, `tools`, `cc`, `host` and
their entry scripts. It adds these under `portable/` at the ZIP root. Select
a clean staging folder dedicated to the runtime. Never pass the development,
game, save or scratch directory. The packager walks this staging folder,
rejects unsupported paths, hashes the regular files as it streams them into
the ZIP, then reopens and verifies the archive. Review the duplicate manifest
beside the resulting ZIP before distribution. The accepted directory layout
also covers `templates`, `licenses` and `notices`. Preserve all applicable
third-party notices. Path checks cannot establish the provenance of a file.

The player documentation flag selects the offline instructions and requires the bundled compiler, linker, generator and host library. Omitting `--portable` preserves support for packaging older source builds.
A source-only package does not provide a self-contained first build.

## Producing a compatible package

1. Build the Windows x64 launcher as a single `ThirdAgeLauncher.exe`. It runs
   from a temporary subfolder during its own update, so the executable must
   start independently of neighboring files. A framework-dependent publish
   requires the matching Windows Desktop Runtime on each machine.
2. Assemble an empty staging folder with the launcher and reviewed project files
   only. Allowed source folders are `scripts/`, `src/`, `config/`, `docs/`,
   `tests/` and `vendor/xboxrecomp/`. The separate `portable/` tree owns
   bundled tools and runtime libraries. Allowed root metadata includes
   `CMakeLists.txt`, `README.md`, `BUILD.md`, `LICENSE`, `.gitmodules`,
   `.gitignore` and `.gitattributes`. Exclude all proprietary media, extracted
   files, generated game code, local builds, credentials, private research,
   settings, saves and Git internals. The updater does not initialize a submodule.
   The packaging utility excludes vendor files.
3. Create `thirdage-release.json` at the staging root. Set `tag` to the exact
   release tag. Include every other regular file once in `files`, using
   slash-separated relative paths and the actual 64-character SHA-256 hex
   digest of each file. The manifest excludes its own hash.

```json
{
  "tag": "v1.2.0",
  "files": {
    "ThirdAgeLauncher.exe": "<SHA-256 hex>",
    "scripts/build.ps1": "<SHA-256 hex>"
  }
}
```

4. Package the manifest and listed files as `ThirdAge-windows-x64.zip` directly
   at archive root. Use regular file entries only, with no top folder,
   explicit directory entries, links, duplicates or traversal. Limits are
   1 GiB compressed, 3 GiB expanded, an 8 MiB manifest and 20,000 listed files.
   The updater checks the [release asset digest](https://docs.github.com/en/rest/releases/assets)
   supplied by GitHub, then the hashes in the manifest. A missing digest blocks installation.
   The repository's release publishers and GitHub are trusted. These checks
   do not independently authenticate the author of an upload.

## Installation and recovery

Use a dedicated writable installation, separate from the development checkout.
Extract a complete reviewed package on first install and retain its manifest.
A lone launcher can also bootstrap an otherwise empty installation. Without
a manifest only `ThirdAgeLauncher.exe` is eligible for replacement.
A collision with an unmanaged or locally modified file stops installation.
The current updater understands both source-only manifests and portable
manifests. The older source-only prototype cannot process portable updates.
For that prototype, extract the new ZIP into a separate installation and
preserve the old folder and saves until you have checked the new version.
Subsequent portable updates refresh the managed compiler and runtime files
alongside the launcher. Keep the installation path short and allow space
for the download, the staged release and a backup of the previous version.

The launcher stages the update next to the old installation. After
`InstallAsync` returns, exit promptly. A copy of the **current** launcher
handles `--apply-update` before opening any window, waits up to 45 seconds
for the original process to exit, then verifies the staged contents again.
It backs up the previous managed files, retires removed files and replaces
the manifest last. It then starts the updated launcher. Unlisted files,
including the disc image, game data, saves and settings, stay in place.
A changed source package may require a local game rebuild before Play.

A failed file swap or inability to start the replacement triggers rollback.
An application crash after process creation or a power loss may require manual
recovery. Keep the `.thirdage-update-<id>/previous/` folder until the new
version is working. Failed downloads and old staging folders may be removed
manually once all launcher processes have exited and recovery is unnecessary.

## Offline checks

From `Update/Tests` with the .NET 10 SDK on x64 Windows, run

```powershell
dotnet publish Tests.csproj -c Release -o bin\published -m:2 --source .
.\bin\published\Tests.exe run
python -B .\test_package.py --large
```

The test uses disposable files under `Tests/test-output` and a separate
single-file console executable for the exit, swap and restart sequence.
The `--large` option adds 7,000 synthetic compiler headers and checks every
staged file. Omit it for a quicker pass. No GitHub release, game executable,
GPU or user save is involved.
