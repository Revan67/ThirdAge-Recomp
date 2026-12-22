"""One bounded muted forest run. Use the gameplay diagnostic's A-button file adapter."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[2]
base = root/"dump/analysis"
mode = sys.argv[1]
if mode not in ("software","d3d12","paired"):
    raise ValueError(mode)
exe = base/"shared-entry-party-trace/build/Release/forest.exe"
if "--profile" in sys.argv[2:]:
    exe=exe.with_name("forest_profile.exe")
    sys.argv.remove("--profile")
if "--resident" in sys.argv[2:]:
    exe=exe.with_name("forest_resident.exe")
    sys.argv.remove("--resident")
if "--depth" in sys.argv[2:]:
    exe=exe.with_name("forest_depth.exe")
    sys.argv.remove("--depth")
if "--blends" in sys.argv[2:]:
    exe=exe.with_name("forest_blends.exe")
    sys.argv.remove("--blends")
for i in (1,2,3):
    if f"--chain{i}" in sys.argv[2:]:
        exe=exe.with_name(f"forest_chain{i}.exe")
        sys.argv.remove(f"--chain{i}")
if "--barriers" in sys.argv[2:]:
    exe=exe.with_name("forest_barriers.exe")
    sys.argv.remove("--barriers")
if "--host" in sys.argv[2:]:
    if mode!="d3d12": raise ValueError("Host timing requires unpaired execution")
    exe=exe.with_name("forest_host.exe")
    sys.argv.remove("--host")
if "--indexed" in sys.argv[2:]:
    exe=exe.with_name("forest_indexed.exe")
    sys.argv.remove("--indexed")
last_frame="frame-048.bgra"
if "--pace" in sys.argv[2:]:
    last_frame="frame-180.bgra"
    exe=exe.with_name("forest_pace.exe")
    sys.argv.remove("--pace")
if "--steady" in sys.argv[2:]:
    exe=exe.with_name("forest_steady.exe")
    if mode=="d3d12": last_frame="frame-180.bgra"
    elif mode!="paired": raise ValueError("Use d3d12 or paired")
    sys.argv.remove("--steady")
for name in ("forest_steady.exe","forest_pace.exe","forest_indexed.exe","forest_host.exe","forest_barriers.exe","forest_chain1.exe","forest_chain2.exe","forest_chain3.exe","forest_blends.exe","forest_depth.exe","forest.exe","forest_resident.exe","forest_profile.exe","third_age_recomp.exe"):
    if name in subprocess.check_output(["tasklist","/fi",f"imagename eq {name}","/nh"],text=True).lower():
        raise SystemExit("Existing process: "+name)
run = Path(tempfile.mkdtemp(prefix="live-forest-"+mode+"-",dir=base))
(run/"saves").mkdir()
env = dict(os.environ,RECOMP_AUDIO_MUTE="1",THIRDAGE_DIAGNOSTIC_COMMANDS="1",
           RECOMP_NV2A_PROJECTIVE="1",RECOMP_NV2A_PROGRAM_PROJECTIVE="1",
           RECOMP_NV2A_SIGNED_UV="1",RECOMP_NV2A_PROJECTIVE_ALPHA="1",
           RECOMP_NV2A_PROJECTIVE_DIFFUSE="1",RECOMP_NV2A_BC1_FILTER="1",
           RECOMP_NV2A_RENDER_CACHE="1",THIRDAGE_GP_PUBLICATION_TRACE="1",
           THIRDAGE_GP_SHADOW_LOAD="1",THIRDAGE_GP_COMMAND_CAPTURE=str(run/"command.bin"),
           THIRDAGE_GP_COMMAND_EXEC="1",THIRDAGE_GP_COMMAND_PUBLISH="1",
           THIRDAGE_GP_LIVE_UPDATE="1",THIRDAGE_GP_LIVE_UPDATES="3",
           THIRDAGE_SAVE_DIR=str(run/"saves"),THIRDAGE_PRESENT_DUMP=str(run/"present"),
           THIRDAGE_DIAGNOSTIC_A_FILE=str(run/"pad-a"),TA_FOREST_DIR=str(run))
env.pop("TA_UNCACHED_OPTIONS",None)
env.pop("TA_SCREEN_OFF",None)
env.pop("TA_DOWNSAMPLE_OFF",None)
env.pop("TA_DXT5_OFF",None)
if sys.argv[2:]==["--dxt5-off"]:
    env["TA_DXT5_OFF"]="1"
elif sys.argv[2:]==["--screen-off"]:
    env["TA_SCREEN_OFF"]="1"
elif sys.argv[2:]==["--downsample-off"]:
    env["TA_DOWNSAMPLE_OFF"]="1"
elif sys.argv[2:]==["--uncached"]:
    env["TA_UNCACHED_OPTIONS"]="1"
elif sys.argv[2:]:
    raise ValueError(sys.argv[2:])
env.pop("RECOMP_USB",None)
env.pop("TA_D3D12",None)
env.pop("TA_PAIR",None)
if mode=="paired":
    env["TA_PAIR"]="1"
if mode!="software":
    env["TA_D3D12"]="1"

def signature(image):
    return bytes(image[54+(479-y)*1920+x*3+c] for y in range(320,391,3)
                 for x in range(245,400,3) for c in range(3))

menu = signature((base/"forest-gpu-ucb7ndsw/present011.bmp").read_bytes())
with (run/"native.out").open("wb") as out, (run/"native.err").open("wb") as err, (run/"native.err").open("rb") as trace:
    game = subprocess.Popen([exe],cwd=root,env=env,stdout=out,stderr=err,stdin=subprocess.DEVNULL)
    print(run,game.pid,flush=True)
    deadline = time.monotonic()+210
    stage = 0
    tail = b""
    try:
        while game.poll() is None and time.monotonic()<deadline:
            events = tail+trace.read(2000000)
            tail = events[-100:]
            if (run/last_frame).exists() and (run/last_frame).stat().st_size==608*464*4:
                print("completed",last_frame,flush=True)
                break
            if stage==0:
                frames = sorted(run.glob("present*.bmp"))
                if frames:
                    data = frames[-1].read_bytes()
                    if len(data)>=921654 and sum(abs(a-b) for a,b in zip(menu,signature(data)))/len(menu)<8:
                        (run/"pad-a").write_text("1 A")
                        stage=1
            elif stage==1 and b"e1c1f01.vid" in events:
                opening=time.monotonic()
                stage=2
            elif stage==2 and time.monotonic()-opening>=5:
                (run/"pad-a").write_text("2 A")
                stage=3
            time.sleep(.25)
    finally:
        print("stage",stage,"exit before cleanup",game.poll(),flush=True)
        if game.poll() is None:
            game.terminate()
            game.wait(timeout=10)
if not (run/last_frame).exists():
    raise SystemExit("Incomplete run")
