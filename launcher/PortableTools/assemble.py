"""Developer step. Construct the generator portion of a local Windows release."""
from pathlib import Path
from zipfile import ZipFile
import argparse
import hashlib
import shutil
import subprocess
import tempfile
import urllib.request

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
OUT = PROJECT / "build/portable-py"
PIN = "d6c032e16a0f247ff19e1171ed959229370400f5"
PATCH = PROJECT / "scripts/xboxrecomp-flag-joins.patch"
STEERING = PROJECT / "scripts/xboxrecomp-rsqrtps.patch"
PYTHON = (
    "https://www.python.org/ftp/python/3.14.5/python-3.14.5-embed-amd64.zip",
    "ba6bd811c4eedb19195cf275770ef127e893d63701e24152606e2cb76f6d876a",
)
CAPSTONE = (
    "https://files.pythonhosted.org/packages/50/e6/6f06fdb6a9ed32b2f7cd9c036b92d5324112c3ef7080f2c71efc367d40dd/capstone-5.0.9-py3-none-win_amd64.whl",
    "732cedbbb56d42e723f14d7af6387f1454194a820b4b96b56d1e53f865ef85d0",
)
CAPSTONE_LLVM = (
    "https://raw.githubusercontent.com/capstone-engine/capstone/5.0.9/LICENSE_LLVM.TXT",
    "dfdca2d7fdbabfd937f9dc41b7f61647b0e6cb1f9ee767ecb4520f979ebe91da",
)
PY_FILES = """python.exe python314.dll python3.dll vcruntime140.dll vcruntime140_1.dll
LICENSE.txt python314.zip python314._pth _ctypes.pyd libffi-8.dll _hashlib.pyd
libcrypto-3.dll _bz2.pyd _lzma.pyd _decimal.pyd unicodedata.pyd select.pyd _socket.pyd""".split()
MODULES = ("xbe_parser", "disasm", "func_id", "abi_analysis", "recomp")


def fetch(cache, source):
    url, expected = source
    path = cache / url.split("/")[-1]
    if not path.is_file():
        with urllib.request.urlopen(url, timeout=90) as response:
            data = response.read(32 * 1024 * 1024)
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError("Download digest mismatch: " + path.name)
        path.write_bytes(data)
    with path.open("rb") as fp:
        if hashlib.file_digest(fp, "sha256").hexdigest() != expected:
            raise ValueError("Cached archive digest mismatch: " + path.name)
    return path


def stage(cache, bundle, source):
    portable = bundle / "portable"
    python = portable / "py"
    notices = portable / "notices"
    notices.mkdir(parents=True)
    with ZipFile(fetch(cache, PYTHON)) as archive:
        for item in PY_FILES:
            archive.extract(item, python)
    with ZipFile(fetch(cache, CAPSTONE)) as archive:
        for item in archive.namelist():
            if (item.startswith("capstone/") and item.endswith(".py")) or item == "capstone/lib/capstone.dll":
                archive.extract(item, python)
        (notices / "Capstone.txt").write_bytes(
            archive.read("capstone-5.0.9.dist-info/LICENSE.TXT") + b"\n\n"
            + fetch(cache, CAPSTONE_LLVM).read_bytes())
    # Never package the developer checkout or any uncommitted local changes.
    def git(*args):
        subprocess.run(["git", *args], cwd=source.parent, check=True)
    git("clone", "--quiet", "--no-hardlinks", "--no-checkout", PROJECT / "vendor/xboxrecomp", source)
    git("-C", source, "checkout", "--quiet", "--detach", PIN)
    for patch in (PATCH, STEERING):
        git("-C", source, "apply", "--check", patch)
        git("-C", source, "apply", patch)
    # Exercise the patched instruction emitter before copying any generator
    # code. The upstream test modules remain outside the distributed toolset.
    subprocess.run([python / "python.exe", "-I", "-B", "-X", "utf8", "-c",
                    "import sys, unittest;sys.path.insert(0,sys.argv.pop(1));unittest.main(module=None)",
                    source, "tools.recomp.test_lifter_sse", "tools.recomp.test_runtime_helpers_defined",
                    "tools.recomp.test_flag_join"], cwd=source, check=True)
    for item in ["tools/__init__.py", "tools/recomp/data/win32_api_names.txt",
                 "templates/runtime/recomp_types.h"]:
        (portable / item).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / item, portable / item)
    for module in MODULES:
        folder = source / "tools" / module
        for path in sorted(folder.glob("*.py")):
            if path.name.startswith("test_") or path.name == "analyze_unresolved.py":
                continue
            dst = portable / path.relative_to(source)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, dst)
    for name in ["LICENSE", "NOTICE"]:
        shutil.copyfile(source / name, notices / ("XboxRecomp-" + name + ".txt"))
    shutil.copyfile(HERE / "generate.py", portable / "generate.py")
    shutil.copyfile(PROJECT / "scripts/verify_steering.py", portable / "verify_steering.py")
    (notices / "Versions.txt").write_text(
        f"Python 3.14.5 x64 embedded, see py/LICENSE.txt\n{PYTHON[0]}\nSHA-256 {PYTHON[1]}\n\n"
        f"Capstone 5.0.9 x64, see notices/Capstone.txt\n{CAPSTONE[0]}\nSHA-256 {CAPSTONE[1]}\n\n"
        f"XboxRecomp tools and runtime header from https://github.com/Revan67/xboxrecomp/tree/{PIN}\n"
        f"with ThirdAge-Recomp scripts/{PATCH.name} (SHA-256 {hashlib.sha256(PATCH.read_bytes()).hexdigest()}).\n"
        f"Packed RSQRTPS steering fix, scripts/{STEERING.name} "
        f"(SHA-256 {hashlib.sha256(STEERING.read_bytes()).hexdigest()}).\n",
        encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=OUT / "bundle")
    parser.add_argument("--cache", type=Path, default=OUT / "inputs")
    args = parser.parse_args()
    out = args.out.resolve()
    cache = args.cache.resolve()
    if out.exists():
        raise SystemExit("Choose a new --out path.")
    out.parent.mkdir(parents=True, exist_ok=True)
    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent, prefix="stage-py-") as temp:
        work = Path(temp)
        stage(cache, work / "bundle", work / "xbox")
        (work / "bundle").rename(out)
    print("Generator files:", out / "portable")


if __name__ == "__main__":
    main()
