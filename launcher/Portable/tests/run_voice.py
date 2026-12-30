"""Offline voice tests. Run with Python, Clang and a prepared local gameplay build."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "scripts"))
from prepare_gp import prepare_audio
from prepare_voice import patch_audio


def main():
    with TemporaryDirectory(prefix="voice-test-", dir=ROOT / "build") as tmp:
        work = Path(tmp)

        def run(*args):
            subprocess.run(args, cwd=work, check=True, timeout=60,
                           env=dict(os.environ, TMP=tmp, TEMP=tmp))

        exe = work / "test_voice.exe"
        run("clang.exe", "-std=gnu11", "-O2", "-UNDEBUG", "-Wextra", "-Wall", "-Werror",
            "-I", ROOT / "src", HERE / "test_voice.c", "-o", exe)
        run(exe)

        # Use the same unmodified host inputs and generated guest ABI as the build.
        src = ROOT / "vendor/xboxrecomp/src"
        apu = work / "xbox/src/apu"
        apu.mkdir(parents=True)
        for name in ("apu_vp.c", "apu_dsp.c"):
            (apu / name).write_bytes((src / "apu" / name).read_bytes())
        chunk = ROOT / "build/gameplay/recomp/gen/recomp_0013.c"
        _, original, service = prepare_audio(ROOT, chunk.read_bytes(), apu / "apu_dsp.c")
        gp = apu / "thirdage_gp_service.c"
        gp.write_bytes(service)
        patch_audio(work)
        assert (apu / "apu_dsp.c").read_bytes() == original
        staged = gp.read_bytes()
        assert staged.count(b"thirdage_gp_report_private_image(d, mixbins);") == 1
        assert staged.count(b"dsp_ack_frame(d);") == 1
        assert staged.count(b"ta_stereo_pair(&ta_stereo") == 1
        assert b"mcpx_apu_mixdown_all()" not in staged
        assert b"(void)rate;" not in (apu / "apu_vp.c").read_bytes()
        for unit in (gp, apu / "apu_vp.c"):
            run("clang.exe", "-std=gnu11", "-fsyntax-only", "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN",
                "-fms-extensions", "-fms-compatibility-version=19.40",
                "-I", src / "apu", "-I", src / "nv2a", "-I", src / "apu/dsp", "-I", src, unit)
        print("PASS staged VP and GP compile, original APU source, command service and DSP acknowledgment")


if __name__ == "__main__":
    main()
