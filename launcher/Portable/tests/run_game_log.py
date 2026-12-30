"""Simulated native logger tests. No game, UI, audio or real system crash."""
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
base = HERE.parents[2] / "build/native-log-tests"
base.mkdir(exist_ok=True, parents=True)
with tempfile.TemporaryDirectory(prefix="third age \u00e2-",dir=base) as tmp:
    work = Path(tmp)
    logs = work / "logs"
    logs.mkdir()
    exe = work / "game-test.exe"
    env = dict(os.environ, TMP=tmp, TEMP=tmp)
    env.pop("THIRDAGE_GAME_LOG",None)
    subprocess.run(["clang.exe","-std=gnu11","-O2","-Wall","-Wextra","-Werror",
                    "-mwindows",HERE / "test_game_log.c","-o",exe],
                   cwd=work,env=env,check=True)
    def run(mode, path=None):
        variables = dict(env)
        if path is not None:
            variables["THIRDAGE_GAME_LOG"] = str(path)
        subprocess.run([exe, mode], cwd=work, env=variables, check=True, timeout=10,
                       **({"creationflags": 0x00000008} if mode == "detached" else
                          {"stderr": subprocess.DEVNULL, "stdout": subprocess.DEVNULL}))
    run("ignore")
    old = logs / "game-existing.log"
    old.write_bytes(b"untouched")
    run("ignore", old)
    assert old.read_bytes()==b"untouched"
    for other in (work / "game-invalid.log", logs / "game-a.txt", logs / "example.log",
                  logs / "game-foo" / "x.log", Path("logs/game-relative.log")):
        run("ignore", other)
    assert list(logs.iterdir()) == [old]
    for i, mode in enumerate(("normal", "detached", "roll")):
        path = logs / f"game-20261229-180452032-00000000000{i}.log"
        run(mode,path)
        data = path.read_text(encoding="ascii")
        assert len(data)<4096
        assert ("Native log active" if mode!="roll" else "Older output discarded") in data
        assert "guest stdout test" in data and "guest stderr test" in data
        assert data.count("[FATAL]")==1
        assert "code=0xC0000005" in data and "game_rva=0x00001000 read=0x00000000FE812040" in data
    print("PASS detached host, Unicode paths, no overwrite, path restrictions, stdout and stderr, rollover, terminal exception, chaining")
