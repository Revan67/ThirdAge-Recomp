"""Generate CDB commands for the pinned xemu 0.8.136 Windows debug PE."""
import argparse
import hashlib
from pathlib import Path

PE_SHA256 = "ef80e4a955d3a3fca15bea13c548f3d311e945bb5c05a223aec781dda20a9599"


def generate(prefix: Path) -> tuple[str, str]:
    path = prefix.resolve().as_posix()
    if any(char.isspace() or char in '"&;{}' for char in path):
        raise ValueError("capture prefix needs a debugger-safe path")
    conditions = (
        "dwo(@rbp+0x40)==0xb000",
        "dwo(@rbp-0xc)==0xa00",
        "poi(@rbp+0x18)==xemu+0x3b1624",
        "poi(poi(@rbp+0x10)+8)==xemu+0x4d9ed5",
    )
    match = " & ".join(f"({item})" for item in conditions)
    body = (
        f".if ({match}) {{ "
        "r @$t0=poi(poi(@rbp+0x10)); "
        ".if ((dwo(@$t0-0x38)==0x1e) & (dwo(@$t0-0x3c)==0x401e) & "
        "(dwo(@$t0-0x40)==0x49e2) & (dwo(@$t0-0x44)==0x280) & "
        "(dwo(@$t0-0x48)==0x1560) & (dwo(@$t0-0x4c)==0) & "
        "(dwo(@$t0-0x50)==0xb001)) { "
        "r @$t1=poi(poi(@$t0+0x10))+0x12710; "
        "r @$t2=poi(@rbp+0x38); "
        "r @$t3=poi(poi(@rbp+0x20)+0xb10)+poi(@rbp-0x18); "
        "r @$t4=0; "
        ".for (r @$t5=0; @$t5<0x280; r @$t5=@$t5+1) { "
        ".if (dwo(@$t1+@$t5*4)!=0) { r @$t4=1; }; }; "
        ".if (@$t4!=0) { "
        f".writemem {path}.source.bin @$t1 L0xa00; "
        f".writemem {path}.staging.bin @$t2 L0xa00; "
        f".writemem {path}.destination.bin @$t3 L0xa00; "
        "bd 0; .echo THIRDAGE_49E2_CAPTURED; "
        "}; }; }; g\n"
    )
    return f'bp0 xemu+0x3b1539 "$$><{path}.body.txt"\nbl\ng\n', body


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    parser.add_argument("prefix", type=Path)
    args = parser.parse_args()
    if hashlib.sha256(args.exe.read_bytes()).hexdigest() != PE_SHA256:
        parser.error("unexpected xemu executable")
    try:
        commands, body = generate(args.prefix)
        for suffix, content in ((".body.txt", body), (".cdb.txt", commands)):
            with Path(str(args.prefix) + suffix).open("x", encoding="ascii") as output:
                output.write(content)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
