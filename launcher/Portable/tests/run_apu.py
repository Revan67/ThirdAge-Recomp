"""Run from the project root with .venv/Scripts/python.exe -B launcher/Portable/tests/run_apu.py."""
from pathlib import Path
import os
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parent))
from assemble import PIN, ROOT, patch

work = ROOT / "build/apu-regression"
work.mkdir(parents=True, exist_ok=True)
# Use the same unmodified submodule revision as the portable host assembler.
for name in ("apu.h", "apu_mmio_hook.c"):
    data = subprocess.check_output(["git", "-C", ROOT / "vendor/xboxrecomp", "show",
                                    f"{PIN}:src/apu/{name}"])
    (work / name).write_bytes(data)
anchor = "    /* TEST r/m, r (84/85) - read */"
patch(work / "apu_mmio_hook.c", anchor, (ROOT / "src/apu_mmio_read.h").read_text(encoding="utf8") + anchor)
exe = work / "test_apu_mmio.exe"
subprocess.run(["clang.exe", "-std=gnu11", "-O2", "-UNDEBUG", "-I", work,
                HERE / "test_apu_mmio.c", "-o", exe], cwd=work, check=True,
               env=dict(os.environ, TMP=str(work), TEMP=str(work)))
subprocess.run([exe], cwd=work, check=True, timeout=10)
