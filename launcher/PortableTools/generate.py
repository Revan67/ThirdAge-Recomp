"""Generate the supported Xbox executable's native sources in a fresh workspace.

The caller runs this file with the bundled portable/py/python.exe. No host
Python package directories or commands are required.
"""
from pathlib import Path
import argparse
import hashlib
import os
import runpy
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
XBE = "a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d"
# Embeddable Python intentionally ignores PYTHONPATH and the working directory.
# Add only the private copy of the generator tools for each analysis process.
BOOTSTRAP = (
    "import runpy,sys;"
    "sys.path.insert(0,sys.argv.pop(1));"
    "runpy.run_module(sys.argv.pop(1),run_name='__main__',alter_sys=True)"
)


def verify_steering(gen: Path):
    # Use the exact validator from the release, also used by build.ps1.
    runpy.run_path(str(HERE / "verify_steering.py"))["verify_steering"](gen)


def generate(root: Path, work: Path, xbe: Path) -> Path:
    seeds = root / "config/seed_functions.json"
    manual = root / "src/recomp_manual.c"
    for path in (xbe, seeds, manual):
        if not path.is_file():
            raise SystemExit("Missing build input: " + str(path))
    with xbe.open("rb") as fp:
        if hashlib.file_digest(fp, "sha256").hexdigest() != XBE:
            raise SystemExit("Unsupported default.xbe. Use the North American Xbox version 8 disc.")
    python = HERE / "py/python.exe"
    if not python.is_file():
        raise SystemExit("Incomplete launcher installation. Restore the bundled Python runtime.")
    env = dict(os.environ)
    env["LIBCAPSTONE_PATH"] = str(HERE / "py/capstone/lib")
    tools = work / "xbox"
    gen = work / "recomp/gen"
    analysis = work / "default_analysis.json"
    if any(path.exists() for path in (analysis, tools / "tools", tools / "templates", gen)):
        raise SystemExit("Generation requires a fresh build directory.")
    # Analysis writes its caches relative to tools/. Keep the installation immutable.
    for name in ("tools", "templates"):
        shutil.copytree(HERE / name, tools / name)
    gen.mkdir(parents=True)
    steps = [
        ("Parse XBE", "xbe_parser", "--quiet", "--json", analysis),
        ("Disassemble", "disasm", "--analysis-json", analysis, "--text-only",
         "--seed-functions", seeds, "--extra-sections", "D3D,XPP,XGRPH,D3DX,DSOUND,DOLBY"),
        ("Identify functions", "func_id", "-v"),
        ("Analyze ABI", "abi_analysis", "-v"),
        ("Generate code", "recomp", "--all", "--split", "1000",
         "--exclude-manual", manual, "--gen-dir", gen),
    ]
    for title, module, *args in steps:
        print(f"=== {title} ===", flush=True)
        result = subprocess.run([python, "-I", "-B", "-X", "utf8", "-c", BOOTSTRAP,
                                 tools, "tools." + module, xbe, *args],
                                cwd=tools, env=env)
        if result.returncode:
            raise SystemExit(f"{title} failed with exit code {result.returncode}.")
    expected = ["recomp_dispatch.c", "recomp_types.h", "recomp_funcs.h", "recomp_0004.c", "recomp_0013.c"]
    if not all((gen / name).is_file() for name in expected):
        raise SystemExit("XboxRecomp output is incomplete.")
    verify_steering(gen)
    return gen


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--work", type=Path)
    parser.add_argument("--xbe", type=Path)
    args = parser.parse_args()
    root = args.root.resolve()
    generate(root, (args.work or root / "build/combat-candidate").resolve(),
             (args.xbe or root / "dump/game_files/default.xbe").resolve())


if __name__ == "__main__":
    main()
