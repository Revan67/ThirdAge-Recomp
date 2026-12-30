"""Run with .venv/Scripts/python.exe -B launcher/Portable/tests/run_display.py."""
import os
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
work = HERE.parents[2] / "build/display-tests"
work.mkdir(parents=True, exist_ok=True)
for test in ("test_display", "test_mode"):
    exe = work / (test+".exe")
    subprocess.run(
        ["clang.exe", "-std=gnu11", "-O2", "-UNDEBUG", "-Wall", "-Wextra",
         HERE / (test+".c"), "-o", exe],
        cwd=work, env=dict(os.environ, TMP=str(work), TEMP=str(work)), check=True,
    )
    subprocess.run([exe], cwd=work, check=True, timeout=10)

# Compile the same patched presenter as the package, isolating every desktop interaction.
import sys
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parent))
from assemble import PIN, ROOT, patch_framebuffer
video = work / "src/video"
video.mkdir(parents=True, exist_ok=True)
for name in ("fb_present.c","video_pump.c","video_player.h"):
    content = subprocess.check_output(["git", "-C", ROOT / "vendor/xboxrecomp", "show",
                                       f"{PIN}:src/video/{name}"])
    (video / name).write_bytes(content)
patch_framebuffer(work)
exe = work / "test_presenter.exe"
subprocess.run(["clang.exe","-std=gnu11","-O2","-UNDEBUG","-I",video,
                HERE / "test_presenter.c","-luser32","-o",exe],
               cwd=work, env=dict(os.environ, TMP=str(work), TEMP=str(work)), check=True)
subprocess.run([exe], cwd=work, check=True, timeout=10)
