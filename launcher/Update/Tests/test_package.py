"""Build a synthetic local release and have the real updater stage it."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
from package_release import ALLOWED, LAUNCHER, MANIFEST, assemble, digest, check_portable


def test():
    updater_test = here / "bin/published/Tests.exe"
    assert updater_test.is_file(), "Publish Tests.csproj first"
    with tempfile.TemporaryDirectory(dir=here) as temp:
        root = Path(temp)
        base = root / "source"
        launcher = root / LAUNCHER
        launcher.write_bytes(b"MZoffline synthetic fixture")
        allowlist = root / "paths.json"
        output = root / "package"
        for name in sorted(ALLOWED) + ["dump/game_files/default.xbe", "src/recomp/private.c", "research/notes.md"]:
            path = base / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("Fixture " + name, encoding="utf-8")

        def attempt(extra=None, tag="v0.1.0"):
            paths = sorted(ALLOWED)
            if extra is not None:
                paths.append(extra)
            allowlist.write_text(json.dumps(paths), encoding="utf-8")
            return assemble(tag, launcher, allowlist, base, output)

        for candidate in ["../README.md", "src/recomp/private.c", "src/research.h", "research/notes.md",
                          "vendor/xboxrecomp/README.md", "dump/game_files/default.xbe", "src/main.c", "docs/private.md",
                          "config/settings.json", "saves/slot1", "src/audio_gain_node.h", "tests/audio_resource/test_joined.c"]:
            try:
                attempt(candidate)
            except ValueError:
                assert not output.exists()
            else:
                raise AssertionError(candidate)
        print("PASS 12 unsafe, unsupported or duplicate path refusals")
        for tag in ["v0.0.0", "alpha", "v1.0-beta", "v9999999999999.1"]:
            try:
                attempt(tag=tag)
            except ValueError:
                assert not output.exists()
            else:
                raise AssertionError(tag)
        print("PASS unsupported versions")
        archive, checksum = attempt()
        assert digest(archive.read_bytes()) == checksum
        with zipfile.ZipFile(archive) as z:
            assert len(z.namelist()) == len(ALLOWED) + 2
            assert set(z.namelist()) == ALLOWED | {MANIFEST, LAUNCHER}
            assert z.read(MANIFEST) == (output / MANIFEST).read_bytes()
        try:
            attempt()
        except FileExistsError:
            assert digest(archive.read_bytes()) == checksum
        else:
            raise AssertionError("Existing output overwritten")
        print("PASS package inventory, manifest, archive hash and existing-output refusal")
        subprocess.run([str(updater_test), "stage-package", str(output), "v0.1.0", checksum],
                       check=True, timeout=30, cwd=here)

        fixture = root / "toolchain"
        bundle = root / "packaged"
        inputs = ["py/python.exe", "py/python314.zip", "py/capstone/lib/capstone.dll", "py/python314._pth",
                  "tools/recomp/__init__.py", "templates/runtime/recomp_types.h", "notices/NOTICE.txt",
                  "generate.py", "compile.py", "cc/bin/clang.exe", "cc/bin/clang-22.exe", "cc/bin/ld.lld.exe",
                  "cc/x86_64-w64-mingw32/lib/libdxgi.a", "host/host.a", "licenses/llvm.txt"]
        for bad in ["portable/host/recomp_0010.c", "portable/host/recomp_funcs.h", "portable/host/game_files/x",
                    "portable/host/default.xbe", "portable/host/third_age_recomp.exe", "portable/py/sneaky.exe",
                    "portable/py/../private", "portable/cc/./x", "portable/cc/personal.iso", "portable/saves/local",
                    "portable/cc/secret.key", "portable/host/firmware.zip", "portable/tools/debug.log",
                    r"portable/py/file\escape.py", "portable/cc/CON.txt", "portable/cc/thing:stream"]:
            try:
                check_portable(bad)
            except ValueError:
                pass
            else:
                raise AssertionError(bad)
        count = 7000 if "--large" in sys.argv else 5
        inputs.extend(f"cc/include/header_{i:04d}.h" for i in range(count))
        for name in inputs:
            path = fixture / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode("utf8"))
        unauthorized = fixture / "host/recomp_0000.obj"
        unauthorized.write_bytes(b"synthetic")
        try:
            assemble("v0.2.0", launcher, allowlist, base, bundle, portable=fixture)
        except ValueError:
            assert not bundle.exists()
        else:
            raise AssertionError("Unexpected generated object")
        unauthorized.unlink()
        link = fixture / "host/linked.h"
        try:
            os.symlink(fixture / "host/host.a", link)
        except OSError:
            print("File symlinks unavailable on this host. Archive-link validation runs separately.")
        else:
            try:
                assemble("v0.2.0", launcher, allowlist, base, bundle, portable=fixture)
            except ValueError:
                assert not bundle.exists()
            else:
                raise AssertionError("Unexpected symlink")
            finally:
                link.unlink()
        package, checksum = assemble("v0.2.0", launcher, allowlist, base, bundle, portable=fixture)
        with zipfile.ZipFile(package) as z:
            assert set(z.namelist()) == ALLOWED | {MANIFEST, LAUNCHER} | {"portable/" + name for name in inputs}
        subprocess.run([str(updater_test), "stage-package", str(bundle), "v0.2.0", checksum],
                       check=True, timeout=300, cwd=here)
        assert all((bundle / "new" / "portable" / name).read_bytes() == name.encode("utf8") for name in inputs)
        print(f"PASS {len(inputs)} portable files packaged, verified and staged with their exact paths")


if __name__ == "__main__":
    test()
