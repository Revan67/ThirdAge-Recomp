"""Compile the local PFR2 smoke tests. No asset file is emitted."""
from pathlib import Path
import subprocess
import zlib

tests = Path(__file__).resolve().parent
root = tests.parents[2]
work = root/'build/title-tests'
work.mkdir(parents=True, exist_ok=True)
data = (root/'dump/game_files/data/game/globscen.scx').read_bytes()
font = zlib.decompress(data[0x61F44:0x65AFC] + data[0x65B14:0x66DFD])
for name in ("test_title", "test_title_capture"):
    exe = work / (name + '.exe')
    subprocess.run(['clang', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', root/'src', tests/(name+'.c'), '-o', exe], check=True)
    subprocess.run([exe], input=font, check=True, timeout=15)
