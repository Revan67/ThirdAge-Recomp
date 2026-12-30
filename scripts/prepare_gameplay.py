"""Stage the same private D3D12 runtime for the Windows and portable builds."""
from pathlib import Path
import argparse
import shutil
import subprocess
from prepare_voice import patch_audio

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"


def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def patch(path, old, new):
    data = path.read_text(encoding="utf8")
    if data.count(old) != 1:
        raise ValueError(f"Expected one anchor in {path}: {old}")
    path.write_text(data.replace(old, new), encoding="utf8")


def patch_framebuffer(runtime):
    """Adapt the pinned framebuffer presenter in the private runtime copy."""
    video = runtime / "src/video"
    fb = video / "fb_present.c"
    copy(SRC / "display.h", video / "display.h")
    anchor = "static DWORD WINAPI fb_thread(LPVOID unused)"
    patch(fb, anchor, '#include "display.h"\n\n' + anchor)
    patch(fb, "    BITMAPINFO bi;\n    RECT r;", "    BITMAPINFO bi;")
    patch(fb, "wc.lpfnWndProc   = fb_wndproc;", "wc.lpfnWndProc   = ta_wndproc;")
    patch(fb, 'wc.lpszClassName = "XboxRecompFramebuffer";',
          'wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);\n        wc.lpszClassName = "ThirdAgePlayer";')

    def block(start, end, replacement):
        data = fb.read_text(encoding="utf8")
        first = data.index(start, data.index(anchor))
        last = data.index(end, first)
        patch(fb, data[first:last], replacement + "\n")

    block("    r.left = 0;", "    if (!hwnd)", "    hwnd = ta_create_game_window();")
    block("        AcquireSRWLockShared(&s_frame_lock);", "        {\n            /* One dump",
          "        ta_present(hwnd, hdc, &bi);")
    patch(fb, "    DestroyWindow(hwnd);", """    ta_restore();
    DestroyWindow(hwnd);
    /* An explicit close of the game's only window ends the player. */
    if (InterlockedCompareExchange(&s_fb_closed_by_user, 0, 0))
        ExitProcess(0);""")
    patch(video / "video_pump.c", '"Xbox Recomp - Video"', '"Lord of the Rings: The Third Age"')


def patch_title(tree):
    """Attach the title capture and presenter to the shared gameplay host."""
    video = tree / "xbox/src/video"
    gpu = tree / "gpu"
    for folder, names in [(gpu, ("title_capture.h", "title_frame.h")),
                          (video, ("title_present.h", "title_frame.h", "ta_pfr.h"))]:
        for name in names:
            copy(SRC / name, folder / name)
    fb = video / "fb_present.c"
    patch(fb, "static int s_fb_latched;", 'static int s_fb_latched;\n#include "title_present.h"')
    patch(fb, "    s_fb_latched = 1;", """    ta_title_latch(s_fb_va, s_fb_pitch);
    s_fb_latched = 1;""")
    forest = gpu / "forest.c"
    patch(forest, '#include "menu_pass.h"', '#include "menu_pass.h"\n#include "title_capture.h"')
    anchor = "    if (depth_only.target) {\n        depth_only_triangle("
    patch(forest, anchor, """    if (!reciprocal_w && !depth && !colors && uv)
        ta_title_triangle(a,b,c,uv,argb);
""" + anchor)


def stage(tree):
    runtime = tree / "xbox"
    # Always start from the unmodified files in the private, pinned checkout.
    # Repeating -SkipAnalysis must not reapply edits to edited C code.
    if not (runtime / ".git").exists() or runtime.resolve().parent != tree.resolve():
        raise ValueError("Missing private XboxRecomp checkout")
    for path in ("apu/apu_vp.c", "apu/apu_mmio_hook.c", "video/fb_present.c", "video/video_pump.c"):
        data = subprocess.check_output(["git", "-C", runtime, "show", "HEAD:src/" + path])
        (runtime / "src" / path).write_bytes(data)
    anchor = "    /* TEST r/m, r (84/85) - read */"
    patch(runtime / "src/apu/apu_mmio_hook.c", anchor,
          (SRC / "apu_mmio_read.h").read_text(encoding="utf-8") + anchor)
    patch_audio(tree)
    patch_framebuffer(runtime)
    patch_title(tree)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--combat-candidate", action="store_true")
    args = parser.parse_args()
    stage(ROOT / "build" / ("combat-candidate" if args.combat_candidate else "gameplay"))
