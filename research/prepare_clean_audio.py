"""Produce private overlay sources without editing the generated or pinned inputs."""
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


def main():
    root = Path(__file__).resolve().parents[1]
    work = root / "build/repro"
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
    for path, data in ((work / "gp/recomp_0011.c", event),
                       (work / "gp/kernel_bridge.c", bridge),
                       (work / "gp/recomp_0013.c", chunk),
                       (apu.with_name("thirdage_gp_service.c"), service)):
        path.parent.mkdir(exist_ok=True)
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)


if __name__ == "__main__":
    main()
