# Local disc import

The launcher compiles only `DiscImporter.cs` from this directory. It accepts an uncompressed original Xbox XISO, a full XGD1 ISO or a folder with `default.xbe` at its root. Choose the source folder itself. Leave it separate from the output tree.

The importer checks the executable SHA-256 from `scripts/build.ps1` and looks for `data/loadonce.scx`, a nonempty `data/game` directory and a nonempty `data/movies` directory. These are presence checks. They do not establish the integrity of every game asset.

The source stays read-only. Extraction needs room for the complete extracted filesystem. The launcher copies to a unique staging folder in `dump`, verifies that copy and renames it to `dump/game_files`. It refuses to merge or overwrite an existing destination. Cancellation and ordinary failures remove only the current temporary folder. A hard interruption may leave an uninstalled `dump/.import-*` folder. Original inputs, saves and other installations remain separate.

## Validation

Run the checks from this folder with .NET 10 on Windows. To check a complete installation using your own disc, follow the [offline validation guide](../README.md#offline-installation) separately.

```powershell
dotnet run --project ImportTests.csproj -c Release
```

All fixtures contain synthetic bytes. The full-offset fixture temporarily needs about 388 MiB of free space. To include the optional junction check, supply a temporary junction named `bin/junction-fixture` pointing to an empty test directory. The tests never import a real game. The internal fixture method receives the synthetic executable digest. Public import and readiness always require the original pinned version.

On 2026-12-29, all 25 checks passed on Windows with .NET SDK 10.0.302 including the junction case. This host-only result covers directory traversal, corrupt tables, wrong version, cancellation, installation preservation and both image layouts. Retail image compatibility and runtime playback remain untested by this suite.

## Format references

The reader uses the [XDVDFS directory and descriptor description](https://xboxdevwiki.net/XDVDFS) and the [XGD1 partition offset](https://github.com/XboxDev/extract-xiso/blob/master/extract-xiso.c#L418). It reads the filesystem directly in .NET. Compressed containers and split images are outside this version's scope.
