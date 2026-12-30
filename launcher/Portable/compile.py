"""First-play compiler. All paths are private to the installation or current build."""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
LIBRARIES = (
    "d3d11 dxgi dxguid xinput1_4 winmm dbghelp bcrypt d3d12 xaudio2_8 d3dcompiler "
    "mfplat mfreadwrite mfuuid mf ole32 kernel32 user32 gdi32 winspool shell32 "
    "oleaut32 uuid comdlg32 advapi32"
).split()
FLAGS = ["-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN", "-DNDEBUG", "-std=gnu11",
         "-O2", "-ffp-contract=off", "-fms-extensions", "-Wno-parentheses-equality"]


def note(message):
    print("=== " + message + " ===", flush=True)


def stage(root, tree):
    sys.path.insert(0, str(root / "scripts"))
    import prepare_clean_audio
    import prepare_battle_camera
    # Only the handwritten host sources needed by the guarded audio staging step.
    shutil.copytree(HERE / "host/src", tree / "xbox/src")
    sys.argv = ["prepare_clean_audio.py", "--combat-candidate"]
    prepare_clean_audio.main()
    camera = tree / "shared/recomp_0010.c"
    (tree / "camera").mkdir()
    (tree / "camera/recomp_0010.c").write_text(
        prepare_battle_camera.stage(camera.read_text(encoding="utf-8")), encoding="utf-8")


def units(tree):
    sources = {p.name: p for p in (tree / "recomp/gen").glob("*.c")}
    if set(sources) != {f"recomp_{i:04}.c" for i in range(15)} | {"recomp_dispatch.c","recomp_stubs_unresolved.c"}:
        raise RuntimeError("Unexpected game source set. Check your disc and installation.")
    for name in (tree / "shared/sources.txt").read_text().splitlines():
        if name not in sources:
            raise RuntimeError("Unexpected shared entry unit.")
        sources[name] = tree / "shared" / name
    for index, directory in ((10, "camera"), (11, "gp"), (13, "gp")):
        name = f"recomp_{index:04}.c"
        sources[name] = tree / directory / name
    # Check the final selection, not just the existence of staged files.
    for index, required in {
        3: (b"ta_title_font(", b"ta_title_write("),
        10: (b"ta_battle_frame_return(", b"ta_battle_eye_height("),
        11: (b"thirdage_vblank_wait_return(",),
        13: (b"thirdage_vblank_begin(", b"thirdage_gp_lock_snapshot("),
    }.items():
        unit = sources[f"recomp_{index:04}.c"].read_bytes()
        if not all(symbol in unit for symbol in required):
            raise RuntimeError(f"Missing gameplay hooks in game unit {index}. Check the player installation.")
    return [sources[key] for key in sorted(sources)]


def compile_game(root, tree, cc, host):
    out = tree / "cmake/Release"
    out.mkdir(parents=True, exist_ok=True)
    temp = tree / "obj"
    temp.mkdir(exist_ok=True)
    base = [cc / "bin/clang-22.exe", "--no-default-config", "--target=x86_64-w64-mingw32"]
    env = {k:v for k,v in os.environ.items() if k.upper() in
           {"SYSTEMROOT", "WINDIR", "SYSTEMDRIVE", "NUMBER_OF_PROCESSORS","COMSPEC"}}
    env.update(PATH=str(cc / "bin") + os.pathsep + os.path.join(os.environ["SystemRoot"], "System32"),
               TMP=str(temp), TEMP=str(temp))
    def execute(args):
        p = subprocess.run([*base, *args], env=env, cwd=tree, capture_output=True,
                           text=True, errors="replace", creationflags=subprocess.CREATE_NO_WINDOW)
        if p.returncode:
            raise RuntimeError(f"Local compiler failed ({p.returncode}). " + (p.stderr or p.stdout)[-1600:])
    def compile_one(source):
        obj = temp / (source.stem + ".o")
        execute([*FLAGS, "-I", root / "src", "-I", tree / "recomp/gen", "-c", source, "-o", obj])
        return obj
    files = units(tree)
    objects = []
    with ThreadPoolExecutor(max_workers=2) as pool:
        pending = [pool.submit(compile_one, source) for source in files]
        try:
            for work in as_completed(pending):
                objects.append(work.result())
                note(f"Compiling game on this PC ({len(objects)}/{len(files)})")
        finally:
            for work in pending:
                work.cancel()
    note("Linking the Windows game")
    execute(["-rtlib=compiler-rt", "-unwindlib=libunwind", "-fuse-ld=lld", "-static", "-mwindows",
             "-Wl,--threads=2", "-Wl,--no-insert-timestamp", "-Wl,--start-group", *sorted(objects),
             *sorted(host.glob("*.o")), *sorted(host.glob("*.a")),
             *["-l" + name for name in LIBRARIES], "-lc++", "-Wl,--end-group", "-o", out / "third_age_recomp.exe"])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, required=True)
    root = parser.parse_args().root.resolve()
    tree = root / "build/combat-candidate"
    sys.path.insert(0, str(HERE))
    from generate import generate
    generate(root, tree, root / "dump/game_files/default.xbe")
    note("Preparing game code")
    stage(root, tree)
    note("Compiling game on this PC")
    compile_game(root, tree, HERE / "cc", HERE / "host")


if __name__ == "__main__":
    main()
