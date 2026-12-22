"""One muted diagnostic pad run. Create battle at HUD arrival or stop to end early."""
import os
from pathlib import Path
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[2]
base = root / "dump/analysis"
exe = base / "shared-entry-party-trace/build/Release/forest_clock.exe"
tasks = subprocess.check_output(["tasklist", "/fi", f"imagename eq {exe.name}", "/nh"], text=True)
if exe.name in tasks.lower():
    raise SystemExit("An existing Third Age process is running")
run = Path(tempfile.mkdtemp(prefix="usb-tutorial-", dir=base))
(run / "saves").mkdir()
env = dict(os.environ, RECOMP_AUDIO_MUTE="1",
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

env.pop("RECOMP_USB",None)
env["THIRDAGE_DIAGNOSTIC_A_FILE"]=str(run/"pad-a")
env["THIRDAGE_DIAGNOSTIC_BATTLE_A"]="1"
with ((run / "native.out").open("wb") as out,
      (run / "native.err").open("wb") as err,
      (run / "native.err").open("rb") as trace):
    game = subprocess.Popen([exe], cwd=root, env=env, stdout=out, stderr=err,
                            stdin=subprocess.DEVNULL)
    print(run, game.pid, flush=True)
    deadline = time.monotonic() + 360
    def menu_pixels(buf):
        return bytes(buf[54+(479-y)*1920+x*3+c] for y in range(320,391,3) for x in range(245,400,3) for c in range(3))
    reference=menu_pixels((base/'forest-gpu-ucb7ndsw/present011.bmp').read_bytes())
    stage=0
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
                if stage==0:
                    pics=sorted(run.glob("present*.bmp"))
                    if pics:
                        buf=pics[-1].read_bytes()
                        if len(buf)>=921654 and sum(abs(a-b) for a,b in zip(reference,menu_pixels(buf)))<8*len(reference):
                            (run/'pad-a').write_text('1 A')
                            stage=1
                elif stage==1 and b"e1c1f01.vid" in data.lower():
                    stage=2
                    opening=time.monotonic()
                elif stage==2 and time.monotonic()-opening>=6:
                    (run/'pad-a').write_text('2 A')
                    stage=3
                if movie in data.lower():
                    post_battle = True
                    deadline = time.monotonic() + 25
                    print("Idrial movie opened, 25-second post-battle timer started", flush=True)
                tail = data[-128:]
            if not post_battle and not combat and (run / "battle").exists():
                combat = True
                deadline = time.monotonic() + 150
                print("Combat timer started", flush=True)
            time.sleep(0.5)
    finally:
        if game.poll() is None:
            game.terminate()
            game.wait(timeout=10)
        print("Exited", game.returncode)
