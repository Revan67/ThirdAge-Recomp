"""Produce private overlay sources without editing the generated or pinned inputs."""
import argparse
from pathlib import Path
from types import SimpleNamespace
from prepare_shared_entries import prepare_shared_entries
from build_voice_backing_candidate import prepare_audio, prepare_event_clear


def check_gameplay_entries(gen):
    """A discovery seed alone does not guarantee callable guest code."""
    dispatch = (gen / "recomp_dispatch.c").read_bytes()
    for address in (0x001B2E20, 0x001B2530, 0x001B2870, 0x001B3620, 0x001B38A0, 0x001B4540, 0x001B7840, 0x001B7E70):
        target = f"0x{address:08X}u,".encode()
        binding = target + f" (recomp_func_t)sub_{address:08X} ".encode()
        if dispatch.count(target) != 1 or dispatch.count(binding) != 1:
            raise SystemExit(f"Missing or ambiguous gameplay callback 0x{address:08X}")


def prepare_vblank_delivery(waiter: bytes, producer: bytes) -> tuple[bytes, bytes]:
    """Order the successful transition wait after its matching D3D notification."""
    def insert(src, label, text):
        anchor = b"loc_" + label + b": ;"
        if src.count(anchor) != 1:
            raise ValueError(f"Unexpected vblank anchor {anchor!r}")
        return src.replace(anchor, anchor + b"\n    " + text)

    # Fail closed on a changed lift. Both the null callback and normal
    # callback paths rejoin at 231CDA. Retain the original direct clear.
    wait = waiter.split(b"loc_00198707: ;", 1)[-1].split(b"loc_0019872F: ;", 1)[0]
    signal = producer.split(b"loc_00231C9E: ;", 1)[-1].split(b"loc_00231CDA: ;", 1)[0]
    for block, terms in (
        (wait, [b"eax = MEM32(0x238938);", b"thirdage_clear_vblank_event(eax + 0x1DBCu);",
                b"0x0019872Au", b"loc_0019872A: ;", b"sub_0011F640"]),
        (signal, [b"eax = esi + 0x194;", b"0x00231CAEu", b"eax = MEM32(esi + 0x190);",
                  b"goto loc_00231CDA;", b"0x00231CD7u"]),
    ):
        for term in terms:
            if term not in block:
                raise ValueError(f"Unexpected vblank sequence at {term!r}")
            block = block.split(term, 1)[1]
    include = b'#include "vblank_delivery.h"\n'
    waiter = insert(waiter, b"00198707", b"uint32_t ta_event_va;")
    clear = b"thirdage_clear_vblank_event(eax + 0x1DBCu);"
    if waiter.count(clear) != 1:
        raise ValueError("Unexpected vblank clear count")
    waiter = waiter.replace(clear, b"ta_event_va = eax + 0x1DBCu;\n    thirdage_clear_vblank_event(ta_event_va);")
    waiter = insert(waiter, b"0019872A", b"thirdage_vblank_wait_return(ta_event_va, eax);")
    producer = insert(producer, b"00231C9E",
                      b"const int ta_delivery = thirdage_vblank_begin(esi + 0x194u, MEM32(esi + 0x190));")
    producer = insert(producer, b"00231CDA", b"if (ta_delivery) thirdage_vblank_end();")
    return include + waiter, include + producer


def prepare_disc_reads(kernel: bytes, helper: bytes) -> bytes:
    """Apply project-local Windows disc caching to the pinned private copy."""
    def replace_once(src, old, new):
        if src.count(old) != 1:
            raise ValueError(f"Unexpected kernel_file.c anchor {old!r}")
        return src.replace(old, new)

    marker = b"#if defined(_WIN32)"
    kernel = replace_once(kernel, marker, marker + b"\n" + helper)
    kernel = replace_once(kernel, b"if (CreateOptions & XBOX_FILE_NO_INTERMEDIATE_BUFFERING)",
                          b"""const int archive = (CreateOptions & XBOX_FILE_NO_INTERMEDIATE_BUFFERING) &&
            thirdage_disc_archive(get_xbox_path(ObjectAttributes), DesiredAccess, CreateDisposition);
        if ((CreateOptions & XBOX_FILE_NO_INTERMEDIATE_BUFFERING) && !archive)""")
    opened = b"xbox_disposition_to_win32(CreateDisposition), flags_and_attrs, NULL);"
    return replace_once(kernel, opened, opened + b"""
        if (archive && h != INVALID_HANDLE_VALUE)
            thirdage_read_ahead(h);""")


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--combat-candidate", action="store_true")
    args = parser.parse_args()
    work = root / "build" / ("combat-candidate" if args.combat_candidate else "repro")
    guest = work / "recomp/gen/recomp_0013.c"
    apu = work / "xbox/src/apu/apu_dsp.c"
    check_gameplay_entries(guest.parent)
    shared = work / "shared"
    names = prepare_shared_entries(guest.parent, shared)
    (shared / "sources.txt").write_text("\n".join(names))
    check_gameplay_entries(shared)
    options = SimpleNamespace(trace_gp_publication=True, shadow_gp_load=True,
                              locked_gp_snapshot=True, trace_feedback_voice=False)
    chunk, _, service = prepare_audio(root, guest.read_bytes(), apu, options)
    event, bridge = prepare_event_clear(
        (guest.parent / "recomp_0011.c").read_bytes(),
        (work / "xbox/src/kernel/kernel_bridge.c").read_bytes())
    event, chunk = prepare_vblank_delivery(event, chunk)
    disc = prepare_disc_reads((work / "xbox/src/kernel/kernel_file.c").read_bytes(),
                              (root / "src/eregion_read_ahead.h").read_bytes())
    for path, data in ((work / "gp/kernel_file.c", disc),
                       (work / "gp/recomp_0011.c", event),
                       (work / "gp/kernel_bridge.c", bridge),
                       (work / "gp/recomp_0013.c", chunk),
                       (apu.with_name("thirdage_gp_service.c"), service)):
        path.parent.mkdir(exist_ok=True)
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)


if __name__ == "__main__":
    main()
