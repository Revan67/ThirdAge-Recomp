"""Check the developer-built portable generator without a configured host toolchain."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile

PROJECT = Path(__file__).resolve().parents[2]
OUT = PROJECT / "build/portable-py"


def inventory(root):
    files = {}
    for file in root.rglob("*"):
        if file.is_file():
            with file.open("rb") as fp:
                files[file.relative_to(root)] = hashlib.file_digest(fp, "sha256").hexdigest()
    return files


def check_steering(tmp, portable, python, run):
    # Prove that the shipped guard checks both the helper and each consumer.
    fixture = tmp / "steering"
    fixture.mkdir()
    call = "xmm0 = XMM_RSQRT(xmm0); /* rsqrtps */"
    addresses = ("000BDF60", "000BDFE0", "000BE060", "000BE0E0")
    unit = fixture / "recomp_0004.c"
    header = fixture / "recomp_types.h"
    header.write_bytes((portable / "templates/runtime/recomp_types.h").read_bytes())
    good = "\n".join(f"void sub_{addr}(void)\n{{\n    {call}\n}}" for addr in addresses)
    unit.write_text(good, encoding="utf-8")
    check = python + ["-c", "import runpy,sys,pathlib; "
                      "runpy.run_path(sys.argv[1])['verify_steering'](pathlib.Path(sys.argv[2]))",
                      portable / "generate.py", fixture]
    run(check)
    unit.write_text(good.replace(call, "xmm0.f[0] = 1.f / sqrtf(xmm0.f[0]);", 1), encoding="utf-8")
    run(check, "Missing packed steering support")
    unit.write_text(good.replace("000BDFE0", "000BDFFF"), encoding="utf-8")
    run(check, "Incorrect steering translation at 000BDFE0")
    unit.write_text(good, encoding="utf-8")
    header.write_text("/* scalar runtime */", encoding="utf-8")
    run(check, "Missing packed steering support")
    print("Packed steering guard passed positive, scalar, wrong-site and missing-helper checks.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--portable", type=Path, default=OUT / "bundle/portable")
    parser.add_argument("--full", action="store_true", help="Generate from the private project XBE.")
    parser.add_argument("--compare", type=Path, help="Compare with the selected reference gen/ directory.")
    args = parser.parse_args()
    portable = args.portable.resolve()
    before = inventory(portable)
    assert before and Path("generate.py") in before
    assert not any(p.suffix in (".iso", ".xbe", ".pyc") or "output" in p.parts for p in before)
    env = dict(os.environ, PATH="", PYTHONHOME="Z:\\NoHostPython", PYTHONPATH="Z:\\NoHostPython",
               LIBCAPSTONE_PATH="Z:\\NoHostCapstone")
    python = [portable / "py/python.exe", "-I", "-B", "-X", "utf8"]
    cmd = python + [portable / "generate.py", "--root", PROJECT]
    OUT.mkdir(parents=True, exist_ok=True)

    def run(command, message=None):
        result = subprocess.run(command, cwd=tmp, env=env, capture_output=True, encoding="utf-8",
                                errors="replace", timeout=900)
        output = result.stdout + result.stderr
        assert "LAN Key:" not in output and "Signature Key:" not in output
        if message:
            assert result.returncode and message in output, "Failure check did not trigger."
        elif result.returncode:
            raise RuntimeError(output[-1500:])
        return output

    with tempfile.TemporaryDirectory(prefix="generator test ", dir=OUT) as path:
        tmp = Path(path)
        run(python + ["-c", "import capstone,sys; assert sys.flags.isolated; "
                            "assert sys.version_info[:3]==(3,14,5); assert capstone.cs_version()[:2]==(5,0)"])
        check_steering(tmp, portable, python, run)
        bad = tmp / "bad.xbe"
        bad.write_bytes(b"synthetic negative case")
        work = tmp / "private output"
        run(cmd + ["--work", work, "--xbe", bad], "Unsupported default.xbe")
        assert not work.exists()
        print("Bundled Python and Capstone loaded with PATH empty. Unsupported XBE refused.")
        if args.full:
            output = run(cmd + ["--work", work])
            assert "=== Generate code ===" in output
            gen = work / "recomp/gen"
            produced = inventory(gen)
            assert {Path(f"recomp_{i:04}.c") for i in range(15)}.issubset(produced)
            run(cmd + ["--work", work], "fresh build directory")
            assert inventory(gen) == produced
            if args.compare:
                reference = inventory(args.compare)
                mismatch = [f.name for f in reference.keys() | produced.keys()
                            if produced.get(f) != reference.get(f)]
                assert not mismatch, mismatch
            print(f"Verified {len(produced)} generated files and existing-workspace refusal.")
    assert inventory(portable) == before
    print(f"All {len(before)} installer files remained unchanged.")


if __name__ == "__main__":
    main()
