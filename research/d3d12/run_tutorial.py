"""One muted USB gameplay run. Create battle at HUD arrival or stop to end early."""
import os
from pathlib import Path
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[2]
base = root / "dump/analysis"
exe = base / "shared-entry-party-trace/build/Release/forest_tutorial.exe"
tasks = subprocess.check_output(["tasklist", "/fi", f"imagename eq {exe.name}", "/nh"], text=True)
if exe.name in tasks.lower():
    raise SystemExit("An existing Third Age process is running")
run = Path(tempfile.mkdtemp(prefix="usb-tutorial-", dir=base))
(run / "saves").mkdir()
env = dict(os.environ, RECOMP_AUDIO_MUTE="1", RECOMP_USB="1",
           RECOMP_USB_TRACE="1", RECOMP_USB_PORT="0",
           RECOMP_NV2A_PROJECTIVE="1", RECOMP_NV2A_PROGRAM_PROJECTIVE="1",
           RECOMP_NV2A_SIGNED_UV="1", RECOMP_NV2A_PROJECTIVE_ALPHA="1",
           RECOMP_NV2A_PROJECTIVE_DIFFUSE="1", RECOMP_NV2A_BC1_FILTER="1",
           RECOMP_NV2A_RENDER_CACHE="1",
           THIRDAGE_DIAGNOSTIC_COMMANDS="1", THIRDAGE_GP_PUBLICATION_TRACE="1",
           THIRDAGE_GP_SHADOW_LOAD="1", THIRDAGE_GP_COMMAND_CAPTURE=str(run / "command.bin"),
           THIRDAGE_GP_COMMAND_EXEC="1", THIRDAGE_GP_COMMAND_PUBLISH="1",
           THIRDAGE_GP_LIVE_UPDATE="1", THIRDAGE_GP_LIVE_UPDATES="3",
           THIRDAGE_SAVE_DIR=str(run / "saves"), THIRDAGE_MIRROR_EVENT_CLEAR="1")
env.update(TA_D3D12="1",TA_FOREST_DIR=str(run),THIRDAGE_PRESENT_DUMP=str(run/"present"))
for key in ("TA_PAIR","TA_SCREEN_OFF","TA_UNCACHED_OPTIONS","TA_DOWNSAMPLE_OFF","TA_DXT5_OFF","THIRDAGE_DIAGNOSTIC_A_FILE", "THIRDAGE_DIAGNOSTIC_BATTLE_A"):
    env.pop(key, None)

with ((run / "native.out").open("wb") as out,
      (run / "native.err").open("wb") as err,
      (run / "native.err").open("rb") as trace):
    game = subprocess.Popen([exe], cwd=root, env=env, stdout=out, stderr=err,
                            stdin=subprocess.DEVNULL)
    print(run, game.pid, flush=True)
    deadline = time.monotonic() + 600
    combat = False
    post_battle = False
    movie = b"e1c1idri.vid"
    tail = b""
    try:
        while game.poll() is None and time.monotonic() < deadline:
            if (run / "stop").exists():
                break
            if not post_battle:
                data = tail + trace.read(2_000_000)
                if movie in data.lower():
                    post_battle = True
                    deadline = time.monotonic() + 900
                    print("Idrial movie opened, 15-minute post-battle timer started", flush=True)
                tail = data[-(len(movie) - 1):]
            if not post_battle and not combat and (run / "battle").exists():
                combat = True
                deadline = time.monotonic() + 360
                print("Combat timer started", flush=True)
            time.sleep(0.5)
    finally:
        if game.poll() is None:
            game.terminate()
            game.wait(timeout=10)
        print("Exited", game.returncode)
