"""Developer-only preparation for the Windows x64, offline first-play installer."""
from pathlib import Path
import argparse
import json
import os
import shutil
import subprocess
import sys

from compile import units, LIBRARIES, FLAGS
from release_checks import build_id, verify_bundle, verify_generator

ROOT = Path(__file__).resolve().parents[2]
PIN = "d6c032e16a0f247ff19e1171ed959229370400f5"
TARGET = "x86_64-w64-mingw32"
CHECKS = "battle_camera contiguous depth_only projective_bounds short_strips group_material vblank_delivery".split()
LIBS = "kernel apu dsound nv2a d3d8 input usb video dsp_interpreter".split()


sys.path.insert(0, str(ROOT / "scripts"))
from prepare_gameplay import copy, patch, patch_framebuffer
from verify_steering import verify_steering


def build(base, sdk, generated):
    verify_steering(generated)
    identity = build_id(ROOT)
    if base.exists():
        raise ValueError("Use a new host work directory.")
    tree = base / "build/combat-candidate"
    runtime = tree / "xbox"
    builddir = base / "out"
    for name in json.loads((ROOT / "launcher/release-files.json").read_text()):
        copy(ROOT / name, base / name)
    shutil.copytree(generated, tree / "recomp/gen")
    env = dict(os.environ, CC=str(sdk / "bin/clang.exe"), CXX=str(sdk / "bin/clang++.exe"))
    def run(*args):
        subprocess.run(args, cwd=base, check=True, env=env)

    run("git", "clone", "--no-hardlinks", "--no-checkout", "-q", ROOT / "vendor/xboxrecomp", runtime)
    run("git", "-C", runtime, "checkout", "--detach", "-q", PIN)
    # Keep the standard MSVC build and the actual submodule untouched.
    patch(base / "CMakeLists.txt", "/Ob3", "-O2")
    patch(base / "CMakeLists.txt", "/UNDEBUG", "-UNDEBUG")
    patch(base / "src/main.c", "    if (!recomp_dispatch_init())", "    extern int recomp_dispatch_init(void);\n    if (!recomp_dispatch_init())")
    patch(base / "src/ta_contiguous.c", "ReadAcquire(&extent)", "__atomic_load_n(&extent, __ATOMIC_ACQUIRE)")
    patch(base / "src/recomp_manual.c", "extern uint32_t g_eax;", "extern RECOMP_TLS uint32_t g_eax;")
    for name, lib in (("apu/apu_xaudio2.c", "xaudio2"), ("input/xinput_device.c", "xinput")):
        patch(runtime / "src" / name, f'#pragma comment(lib, "{lib}.lib")', "/* Use Windows inbox DLLs selected by the linker. */")
    for stage in ["prepare_clean_audio", "prepare_renderer", "prepare_gameplay"]:
        run(sys.executable, "-B", "scripts/" + stage + ".py", "--combat-candidate")
    # Header declarations are needed by the handwritten overrides. The generated
    # guest compilation units are deliberately excluded from developer targets.
    flags = f'-fms-extensions "-ffile-prefix-map={base.as_posix()}=."'
    run("cmake", "-G", "Ninja", "-B", builddir, "-S", base,
        f"-DPython3_EXECUTABLE:FILEPATH={sys.executable}",
        f"-DTHIRDAGE_GAMEPLAY_DIR:PATH={tree}", f"-DTHIRDAGE_GP_CHUNK:FILEPATH={tree / 'gp/recomp_0013.c'}",
        f"-DTHIRDAGE_APU_RESEARCH_SOURCE:FILEPATH={runtime / 'src/apu/thirdage_gp_service.c'}",
        f"-DXBOXRECOMP_DIR:PATH={runtime}", f"-DTHIRDAGE_RECOMP_DIR:PATH={tree / 'recomp'}",
        "-DTHIRDAGE_RENDER_PROFILE:STRING=Combined", "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_C_FLAGS=" + flags + " -fms-compatibility-version=19.40 -Wno-incompatible-pointer-types -Wno-int-conversion",
        "-DCMAKE_CXX_FLAGS=" + flags, "-DCMAKE_EXE_LINKER_FLAGS=-static")
    run("ninja", "-C", builddir, "-j2", *("xbox_"+x for x in LIBS),
        *("test_"+x for x in CHECKS), "camera/recomp_0010.c",
        *("CMakeFiles/third_age_recomp.dir/src/"+x+".c.obj" for x in ("main", "recomp_manual", "vblank_delivery")))
    for check in CHECKS:
        run(builddir / f"test_{check}.exe")
    shutil.copytree(builddir / "camera", tree / "camera")
    (base / "verified").write_text(identity)


def assemble(base, sdk, py, out):
    if (base / "verified").read_text() != build_id(ROOT):
        raise ValueError("Host is incomplete or outdated. Build a fresh host from these gameplay sources.")
    if out.exists():
        raise ValueError("Choose a new portable bundle directory.")
    tree = base / "build/combat-candidate"
    runtime = tree / "xbox"
    builddir = base / "out"
    shutil.copytree(py, out)
    copy(Path(__file__).with_name("compile.py"), out / "compile.py")
    for name in ("main", "recomp_manual", "vblank_delivery"):
        copy(builddir / f"CMakeFiles/third_age_recomp.dir/src/{name}.c.obj", out / "host" / (name+".o"))
    for lib in LIBS:
        name = "libxbox_" + lib + ".a"
        [source] = (builddir / "xboxrecomp").rglob(name)
        copy(source, out / "host" / name)
    for f in (out / "host").iterdir():
        data = f.read_bytes().lower()
        if any(i in data for i in (b"c:/users/",b"c:\\users\\",base.as_posix().lower().encode(), b"recomp_dispatch.c")):
            raise ValueError("Unexpected host object content " + f.name)
        # The kernel also uses the trigger name to timestamp a transition.
        # The controller overlay is identifiable in the manual input object.
        if b"[input-replay]" in data or (f.name == "recomp_manual.o" and b"thirdage_diagnostic_a_file" in data):
            raise ValueError("A private controller replay cannot be packaged. Rebuild the standard input object.")
    for name in ["src/apu/apu_dsp.c", "src/kernel/kernel_file.c", "src/kernel/kernel_bridge.c"]:
        copy(runtime / name, out / "host" / name)
    # Only carry x64 tools and the standard headers included by guest code.
    cc = out / "cc"
    for name in ["clang-22.exe", "ld.lld.exe", "libclang-cpp.dll", "libLLVM-22.dll", "libc++.dll", "libunwind.dll"]:
        copy(sdk / "bin" / name, cc / "bin" / name)
    lib = Path(TARGET) / "lib"
    for name in [*LIBRARIES,"c++","unwind","mingw32","mingwex","moldname","msvcrt"]:
        f = lib / ("lib" + name + ".a")
        copy(sdk / f, cc / f)
    for name in ("crt2.o","crtbegin.o","crtend.o"):
        copy(sdk/lib/name, cc/lib/name)
    builtins = "lib/clang/22/lib/windows/libclang_rt.builtins-x86_64.a"
    copy(sdk / builtins, cc / builtins)
    deps = subprocess.check_output([sdk/"bin/clang-22.exe","--no-default-config","--target="+TARGET,
        *FLAGS,"-I",base/"src","-I",tree/"recomp/gen","-M",*units(tree)], text=True)
    for line in deps.splitlines():
        dep = Path(line.removesuffix("\\").strip().replace("\\ ", " "))
        if dep.is_absolute() and dep.is_relative_to(sdk):
            rel = dep.relative_to(sdk)
            if ".." in rel.parts or "include" not in rel.parts:
                raise ValueError("Unexpected compiler header " + str(dep))
            copy(dep, cc / rel)
    copy(sdk/"LICENSE.TXT", out/"notices/LLVM.txt")
    for f in (sdk/TARGET/"share/mingw32").glob("COPYING*"):
        copy(f, out/"notices"/f.name)
    copy(runtime/"src/apu/dsp/interp/COPYING", out/"notices/DSP-COPYING.txt")
    copy(runtime/"LICENSES/LGPL-2.1.txt", out/"notices/LGPL-2.1.txt")
    (out/"notices/Compiler.txt").write_text(
        "LLVM-MinGW 20260616 x64 UCRT (Clang, LLD, libc++, compiler-rt, libunwind, MinGW-w64).\n"
        "https://github.com/mstorsjo/llvm-mingw/releases/tag/20260616\n"
        "The first-play compiler and headers are used locally. No guest object files are included.\n")
    copy(base / "verified", out / "gameplay.txt")
    verify_bundle(out, ROOT)
    print("Portable payload:", out, sum(f.stat().st_size for f in out.rglob("*") if f.is_file()))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdk", type=Path, default=Path(shutil.which("clang.exe")).parents[1])
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--generator", type=Path, default=ROOT/"build/portable-py/bundle/portable")
    ap.add_argument("--headers", type=Path, default=ROOT/"build/gameplay/recomp/gen")
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--reuse-verified-host", action="store_true")
    args = ap.parse_args()
    verify_generator(args.generator.resolve(), ROOT)
    if not args.reuse_verified_host:
        build(args.work.resolve(), args.sdk.absolute(), args.headers.resolve())
    assemble(args.work.resolve(), args.sdk.absolute(), args.generator.resolve(), args.out.resolve())
