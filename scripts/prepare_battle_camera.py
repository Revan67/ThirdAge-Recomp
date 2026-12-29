"""Stage the battle camera guard on the private shared-entry unit."""
from pathlib import Path
import sys


def stage(text: str) -> str:
    includes = '#include <math.h>'
    start = 'loc_0016525A: ;\n    PUSH32(esp, ebx);'
    finish = """loc_001658C4: ;
    xmm0 = XMM_MEM(ebx); /* movaps */
    XMM_STORE(ebx + 0x2F30, xmm0); /* movaps */
    xmm0 = XMM_MEM(ebx + 0x10); /* movaps */
    XMM_STORE(ebx + 0x2F40, xmm0); /* movaps */"""
    reset = '    MEMF(ebx + 0x2F70) = xmm4.f[0]; /* movss */'
    for marker in (includes, start, finish, reset):
        if text.count(marker) != 1:
            raise ValueError(f"Unexpected camera unit near {marker.splitlines()[0]}")
    if not text.index(start) < text.index(finish) < text.index(reset):
        raise ValueError("Unexpected camera reset order")

    guard = """loc_0016525A: ;
    /* Only the primary battle action camera, after the game enables smoothing.
     * Reuse its cut path to update history and clear the old velocities. */
    if (ebx == MEM32(0x2F1AAC) && MEM32(0x328F20) == 0x32A230 &&
        MEM16(ebx + 0x50) == 13) {
        const float prevEye[] = { MEMF(ebx + 0x2F30), MEMF(ebx + 0x2F34), MEMF(ebx + 0x2F38) };
        const float prevAim[] = { MEMF(ebx + 0x2F40), MEMF(ebx + 0x2F44), MEMF(ebx + 0x2F48) };
        MEMF(ebx + 4) = ta_battle_eye_height(MEMF(ebx + 4), MEMF(ebx + 0x14));
        const float nextEye[] = { MEMF(ebx), MEMF(ebx + 4), MEMF(ebx + 8) };
        float nextAim[] = { MEMF(ebx + 0x10), MEMF(ebx + 0x14), MEMF(ebx + 0x18) };
        /* Normal mode-13 subjects. The two focus slots can swap order.
         * Only use refreshed, single-actor lists for return framing. */
        const uint32_t action = MEM32(0x312118);
        if (!MEM8(0x29B710) && MEM32(0x311B80) &&
            MEM32(0x2F50B0) == 1 && MEM32(0x2F50B4) == 1 &&
            MEM32(0x31211C) && MEM32(0x31211C) == MEM32(0x2EF6D8) &&
            MEM32(0x2EF6F8) && action >= 0x10000 && action <= 0x03FFFFF8) {
            const uint32_t key = MEM32(action + 4);
            const uint32_t p = ebx + 0x3100;
            const uint32_t first = MEM32(p + 4), second = MEM32(p + 8);
            if ((first == 1 && second == 2) || (first == 2 && second == 1)) {
                const uint32_t a = p + (first == 1 ? 0xC0 : 0xE0);
                const uint32_t b = p + (first == 1 ? 0xE0 : 0xC0);
                const float focus[] = { MEMF(a), MEMF(a + 4), MEMF(a + 8) };
                const float height = focus[1] - MEMF(a - 0x0C);
                if (ta_battle_tracks_return(key, MEMF(a - 0x10) - MEMF(b - 0x10),
                        MEMF(a - 8) - MEMF(b - 8), height) &&
                    ta_battle_frame_return(nextEye, nextAim, focus, height,
                        MEMF(b + 4) - MEMF(b - 0x0C), MEMF(ebx + 0x34))) {
                    MEMF(ebx + 0x10) = nextAim[0];
                    MEMF(ebx + 0x18) = nextAim[2];
                }
            }
        }
        if (ta_battle_reverse_shot(prevEye, prevAim, nextEye, nextAim))
            goto loc_001658C4;
    }
    PUSH32(esp, ebx);"""
    text = text.replace(includes, includes + '\n#include "battle_camera.h"')
    return text.replace(start, guard)


if __name__ == "__main__":
    source, output = map(Path, sys.argv[1:])
    if source.resolve() == output.resolve():
        raise ValueError("Camera staging requires a separate output")
    staged = stage(source.read_text(encoding="utf-8"))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(staged, encoding="utf-8")
