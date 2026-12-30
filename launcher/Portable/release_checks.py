"""Reject mixed generations of the offline player before packaging it."""
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def build_id(root, paths=None):
    if paths is None:
        paths = json.loads((root / "launcher/release-files.json").read_text(encoding="utf-8"))
    fingerprint = hashlib.sha256((HERE / "assemble.py").read_bytes())
    for name in sorted(paths):
        if name in ("CMakeLists.txt", "config/seed_functions.json") or name.startswith(("src/", "scripts/")):
            fingerprint.update(name.encode("utf-8") + b"\0")
            fingerprint.update(hashlib.sha256((root / name).read_bytes()).digest())
    return fingerprint.hexdigest()


def require(path, *markers):
    data = path.read_bytes()
    for marker in markers:
        if marker not in data:
            raise ValueError(f"Outdated player component {path.name}, missing {marker!r}")
    return data


def verify_generator(folder, root):
    require(folder / "tools/recomp/lifter.py", b"XMM_RSQRT")
    require(folder / "templates/runtime/recomp_types.h", b"_mm_rsqrt_ps(_mm_loadu_ps(a.f))")
    for name in ("xboxrecomp-flag-joins.patch", "xboxrecomp-rsqrtps.patch"):
        digest = hashlib.sha256((root / "scripts" / name).read_bytes()).hexdigest()
        require(folder / "notices/Versions.txt", digest.encode("ascii"))
    for source in (root / "scripts/verify_steering.py", HERE.parent / "PortableTools/generate.py"):
        if (folder / source.name).read_bytes() != source.read_bytes():
            raise ValueError(f"Rebuild the offline generator with the current {source.name}")


def verify_bundle(folder, root, paths=None):
    verify_generator(folder, root)
    if (folder / "gameplay.txt").read_text() != build_id(root, paths):
        raise ValueError("Rebuild the portable host with the current gameplay sources.")
    if (folder / "compile.py").read_bytes() != (HERE / "compile.py").read_bytes():
        raise ValueError("Replace the outdated first-play compiler driver.")
    host = folder / "host"
    apu = require(host / "libxbox_apu.a", b"[GP-LIVE] continuous guarded service",
                  b"[APU] Voice rate enabled, dry stereo monitor, linked limiter 0.98")
    if b"RECOMP_APU_MIXDOWN_ALL" in apu:
        raise ValueError("The old all-bus mix is still present.")
    require(host / "libxbox_kernel.a", b"ta_title_write", b"[D3D12]", b"menuGlowSample", b"ta_contiguous")
    require(host / "libxbox_video.a", b"ta_title_font", b"[hd-ui]")
    main = require(host / "main.o", b"[game] Native log active", b"THIRDAGE_GP_LIVE_UPDATE")
    if b"THIRDAGE_GP_LIVE_UPDATES" in main or b"THIRDAGE_GP_LIVE_UPDATES" in apu:
        raise ValueError("The retired lifetime audio update cap is still present.")
    pad = require(host / "recomp_manual.o", b"[NATIVE-INPUT]")
    if b"[INPUT-REPLAY]" in pad or b"THIRDAGE_DIAGNOSTIC_A_FILE" in pad:
        raise ValueError("Private controller replay cannot ship.")
