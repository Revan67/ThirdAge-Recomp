"""Assemble the local Third Age tester ZIP. This tool never uploads anything."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import stat
import tempfile
import zipfile


ASSET = "ThirdAge-windows-x64.zip"
MANIFEST = "thirdage-release.json"
LAUNCHER = "ThirdAgeLauncher.exe"
MAX_ZIP = 1024**3
MAX_EXPANDED = 3 * 1024**3
MAX_FILES = 20000
MAX_MANIFEST = 8 * 1024**2
PORTABLE_DIRS = {"py", "tools", "templates", "notices", "cc", "host", "licenses"}
# Fail closed when a future release adds a new file. Review the new source path
# here first. The supplied list determines which approved files actually ship.
APPROVED = {
    "": (
        ".gitattributes",
        ".gitignore",
        ".gitmodules",
        "BUILD.md",
        "CMakeLists.txt",
        "LICENSE",
        "README.md",
    ),
    "config/": (
        "seed_functions.json",
    ),
    "docs/": (
        "CONTROLLER_BRINGUP.md",
        "GAMEPLAY_COVERAGE.md",
        "LICENSING.md",
        "PLAYABILITY_ROADMAP.md",
        "README.md",
        "STATUS.md",
        "TESTING.md",
    ),
    "scripts/": (
        "prepare_gameplay.py",
        "prepare_voice.py",
        "verify_steering.py",
        "xboxrecomp-rsqrtps.patch",
        "build.ps1",
        "prepare_battle_camera.py",
        "prepare_clean_audio.py",
        "prepare_contiguous.py",
        "prepare_gp.py",
        "prepare_renderer.py",
        "prepare_shared_entries.py",
        "xboxrecomp-flag-joins.patch",
    ),
    "src/": (
        "apu_mmio_read.h",
        "display.h",
        "game_log.h",
        "ta_pfr.h",
        "title_capture.h",
        "title_frame.h",
        "title_present.h",
        "voice_pull.h",
        "voice_rate.h",
        "voice_stereo.h",
        "audio_command_writeback.h",
        "audio_resource_model.h",
        "battle_camera.h",
        "eregion_read_ahead.h",
        "gp_binding_snapshot.h",
        "gp_command_live_frame.h",
        "gp_command_private_replay.h",
        "gp_writer_guard.h",
        "main.c",
        "native_input_model.h",
        "recomp_manual.c",
        "ta_contiguous.c",
        "ta_contiguous.h",
        "vblank_delivery.c",
        "vblank_delivery.h",
    ),
    "src/d3d12/": (
        "battle_check.h",
        "bridge.cpp",
        "camera_blend.h",
        "color_only.h",
        "depth_diff.hpp",
        "depth_mask.h",
        "depth_mask.hpp",
        "depth_only.h",
        "fixed_cache.h",
        "fog_pass.hpp",
        "forest.h",
        "forest_clip.h",
        "forest_options.h",
        "forest_warm.hpp",
        "group_material.h",
        "guest_divide.inc",
        "indexed_note.h",
        "menu_pass.h",
        "projective.hpp",
        "screen_reduce.hpp",
        "short_strips.h",
    ),
    "tests/audio_resource/": (
        "CMakeLists.txt",
        "test_gp_live_progress.c",
        "test_gp_writer_guard.c",
        "test_model.c",
        "test_save_flush.c",
    ),
    "tests/native_input/": (
        "CMakeLists.txt",
        "test_model.c",
    ),
    "tests/": (
        "test_battle_camera.c",
        "test_contiguous.c",
        "test_depth_only.c",
        "test_group_material.c",
        "test_projective_bounds.cpp",
        "test_short_strips.c",
        "test_vblank_delivery.c",
    ),
}
ALLOWED = {directory + name for directory, names in APPROVED.items() for name in names}
REQUIRED = {"CMakeLists.txt", "LICENSE", "config/seed_functions.json",
            "scripts/build.ps1", "src/main.c", "src/d3d12/bridge.cpp", "tests/test_depth_only.c"}


def safe_path(path: Path, *, file: bool = False) -> Path:
    path = path.absolute()
    for item in (*reversed(path.parents), path):
        try:
            info = item.lstat()
        except FileNotFoundError:
            continue
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError(f"Links and junctions are not allowed at {item}")
    if file and not path.is_file():
        raise ValueError(f"Missing regular input file {path}")
    return path


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check_portable(name: str) -> None:
    """Accept only the isolated runtime/toolchain layout. Mirror ReleaseUpdater.CheckPath."""
    parts = name.split("/")
    if (len(name) > 220 or len(parts) < 2 or parts[0] != "portable" or
            (len(parts) > 2 and parts[1] not in PORTABLE_DIRS)):
        raise ValueError(f"Unsupported portable path {name!r}")
    for part in parts:
        if (not part or part != part.strip() or part.endswith(".") or
                re.search(r'[\x00-\x1f<>:"\\|?*~]', part) or
                re.match(r"(?i)^(con|conin\$|conout\$|prn|aux|nul|com[0-9Â¹Â²Â³]|lpt[0-9Â¹Â²Â³])(?: *\.|$)", part) or
                part.lower() in {".git", ".venv", "dump", "game", "game_files", "save", "saves", "settings.json",
                                 "userdata", "build", "research", "extracted", "generated", "__pycache__", "private",
                                 ".env", "tdata", "udata"} or
                re.search(r"(?i)\.(iso|xiso|xbe|xex|xsv|xbx|sav|vhd|key|pfx|pem|dmp|pdb|log|pyc|pyo|bik|xpr|wav|pcm)$", part) or
                part.lower().startswith("private.") or
                re.match(r"(?i)^recomp_(\d+|dispatch|stubs_unresolved|funcs)\.", part)):
            raise ValueError(f"Unsafe or private portable path {name!r}")
    if len(parts) == 2 and not re.fullmatch(r"(?i)(?:[^/]+\.(?:py|json|txt|md)|license|version|copying)", parts[1]):
        raise ValueError(f"Unsupported portable metadata {name!r}")
    if name.lower().endswith(".exe") and not re.fullmatch(
            r"portable/(?:py/pythonw?|cc/(?:bin/)?(?:x86_64-w64-mingw32-)?(?:clang(?:\+\+|-\d+|-cl|-target-wrapper)?|lld(?:-link)?|ld(?:\.lld)?|llvm-ar))\.exe", name):
        raise ValueError(f"Unknown executable {name!r}")
    if name.lower().endswith((".dll", ".pyd")) and parts[1] not in {"py", "cc"}:
        raise ValueError(f"Unknown tool library {name!r}")
    if name.lower().endswith(".zip") and not re.fullmatch(r"portable/py/python[0-9]+\.zip", name):
        raise ValueError(f"Unexpected archive {name!r}")


def portable_sources(folder: Path) -> dict[str, Path]:
    root = safe_path(folder)
    if not root.is_dir():
        raise ValueError("Select a staged portable directory")
    pending = [root]
    paths: set[str] = set()
    files: dict[str, Path] = {}
    while pending:
        for entry in pending.pop().iterdir():
            info = entry.lstat()
            if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                raise ValueError(f"Links and junctions are not allowed at {entry}")
            name = "portable/" + entry.relative_to(root).as_posix()
            if name.casefold() in paths:
                raise ValueError(f"Duplicate portable path {name!r}")
            paths.add(name.casefold())
            if stat.S_ISDIR(info.st_mode):
                # Check the directory itself before traversing, including empty junctions.
                check_portable(name + "/placeholder")
                pending.append(entry)
            elif stat.S_ISREG(info.st_mode):
                check_portable(name)
                files[name] = entry
            else:
                raise ValueError(f"Unsupported filesystem entry {entry}")
    missing = {"portable/generate.py", "portable/py/python.exe"} - files.keys()
    if missing:
        raise ValueError(f"Missing required portable files {sorted(missing)}")
    return files


def assemble(tag: str, launcher: Path, allowlist: Path, base: Path, output: Path,
             portable: Path | None = None, player_docs: Path | None = None) -> tuple[Path, str]:
    if not re.fullmatch(r"v?[0-9]+(?:\.[0-9]+){1,3}", tag):
        raise ValueError("Use a stable numeric release tag such as v0.1.0")
    parts = [int(n) for n in tag.removeprefix("v").split(".")]
    if max(parts) > 2147483647 or not any(parts):
        raise ValueError("Version must be newer than v0.0.0 and fit System.Version")
    base = safe_path(base)
    launcher = safe_path(launcher, file=True)
    if launcher.name != LAUNCHER:
        raise ValueError(f"Select the published single-file {LAUNCHER}")
    with launcher.open("rb") as stream:
        if stream.read(2) != b"MZ":
            raise ValueError("Expected a Windows launcher executable")
    data = json.loads(safe_path(allowlist, file=True).read_text(encoding="utf-8-sig"))
    if not isinstance(data, list) or not all(isinstance(p, str) for p in data):
        raise ValueError("The allowlist must be a JSON array of relative filenames")
    if len({p.casefold() for p in data}) != len(data):
        raise ValueError("Duplicate allowlist path")
    for name in data:
        if name not in ALLOWED:
            raise ValueError(f"Private or unsupported release path {name!r}")
    missing = REQUIRED.difference(data)
    if missing:
        raise ValueError(f"Missing required project files {sorted(missing)}")
    sources = {name: safe_path(base / name, file=True) for name in data}
    sources[LAUNCHER] = launcher
    if portable is not None:
        sources.update(portable_sources(portable))
    if player_docs is not None:
        for required in ("portable/compile.py", "portable/cc/bin/clang-22.exe", "portable/cc/bin/ld.lld.exe",
                         "portable/host/libxbox_kernel.a", "portable/py/python.exe", "portable/generate.py"):
            if required not in sources:
                raise ValueError(f"Missing offline payload {required}")
        # Validate what will actually ship, including the portable host and generator.
        from runpy import run_path
        checks = run_path(str(Path(__file__).resolve().parents[1] / "Portable/release_checks.py"))
        checks["verify_bundle"](portable, base, data)
        for name in ("README.md", "docs/TESTING.md"):
            if name not in sources:
                raise ValueError(f"Missing public documentation {name}")
            sources[name] = safe_path(player_docs / name, file=True)
    if len(sources) > MAX_FILES:
        raise ValueError("Too many release files")
    if sum(p.stat().st_size for p in sources.values()) > MAX_EXPANDED:
        raise ValueError("Release exceeds the 3 GiB expansion limit")
    output = safe_path(output)
    if output.exists():
        raise FileExistsError(f"Use a new output directory. Already exists at {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".thirdage-package-", dir=output.parent) as work:
        staged = Path(work) / "package"
        staged.mkdir()
        asset = staged / ASSET
        hashes: dict[str, str] = {}
        size = 0
        with zipfile.ZipFile(asset, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            for name, source in sorted(sources.items()):
                checksum = hashlib.sha256()
                # A portable compiler may be hundreds of MiB. Hash only the bytes we write.
                with source.open("rb") as stream, archive.open(name, "w", force_zip64=source.stat().st_size >= 2**31 - 1) as target:
                    while block := stream.read(1024 * 1024):
                        size += len(block)
                        if size > MAX_EXPANDED:
                            raise ValueError("Release exceeds the 3 GiB expansion limit")
                        checksum.update(block)
                        target.write(block)
                hashes[name] = checksum.hexdigest()
            manifest = (json.dumps({"tag": tag, "files": hashes}, indent=2) + "\n").encode()
            if len(manifest) > MAX_MANIFEST:
                raise ValueError("Release manifest exceeds the 8 MiB limit")
            (staged / MANIFEST).write_bytes(manifest)
            archive.writestr(MANIFEST, manifest)
        if asset.stat().st_size > MAX_ZIP:
            raise ValueError("Release exceeds the 1 GiB download limit")
        with zipfile.ZipFile(asset) as archive:
            if archive.read(MANIFEST) != manifest or set(archive.namelist()) != set(hashes) | {MANIFEST}:
                raise ValueError("Unexpected archive contents")
            for name, expected in hashes.items():
                with archive.open(name) as stream:
                    if hashlib.file_digest(stream, "sha256").hexdigest() != expected:
                        raise ValueError(f"Archive verification failed at {name}")
        with asset.open("rb") as stream:
            sha = hashlib.file_digest(stream, "sha256").hexdigest()
        staged.rename(output)
    return output / ASSET, sha


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--player-docs", type=Path)
    parser.add_argument("--portable", type=Path, help="Staged toolchain directory to include under portable/")
    for option in ("launcher", "allowlist", "base", "output"):
        parser.add_argument("--" + option, type=Path, required=True)
    try:
        package, checksum = assemble(**vars(parser.parse_args()))
        print(f"Verified {package}\nSHA-256 {checksum}\nManifest {package.parent / MANIFEST}")
    except (OSError, ValueError, zipfile.BadZipFile) as failure:
        parser.error(str(failure))
