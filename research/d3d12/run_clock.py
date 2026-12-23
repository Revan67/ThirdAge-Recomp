"""One muted diagnostic pad run. Create battle at HUD arrival or stop to end early."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[2]
base = root / "dump/analysis"
exe = base / "shared-entry-party-trace/build/Release/forest_clock.exe"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--trace-gaps", action="store_true", help="Use the separate forest_gap diagnostic")
parser.add_argument("--geometry", action="store_true", help="Use the geometry timing diagnostic with gap tracing")
parser.add_argument("--fixed-cache", action="store_true", help="Use the separate fixed transform diagnostic")
parser.add_argument("--shaders", action="store_true", help="Use the isolated shader diagnostic")
parser.add_argument("--profile-rcp", action="store_true")
parser.add_argument("--joint-profile", action="store_true")
parser.add_argument("--fixed-gpu", action="store_true")
parser.add_argument("--compact-fixed", action="store_true")
parser.add_argument("--release-trace", action="store_true")
parser.add_argument("--ay8", action="store_true")
parser.add_argument("--coalesce",action="store_true")
parser.add_argument("--reuse-transform",action="store_true")
parser.add_argument("--resident-check", action="store_true")
parser.add_argument("--async-release", action="store_true")
parser.add_argument("--cross-poll",action="store_true")
parser.add_argument("--stage-cost",action="store_true")
parser.add_argument("--pack-fixed",action="store_true")
parser.add_argument("--fast-clip",action="store_true")
parser.add_argument("--transition-profile",action="store_true")
parser.add_argument("--batch-local",action="store_true")
parser.add_argument("--blend-trace",action="store_true")
parser.add_argument("--camera-blend",action="store_true")
parser.add_argument("--engine-watch",action="store_true")
parser.add_argument("--poll-control",action="store_true",help="Vary the host sampler period after the movie skip")
parser.add_argument("--unmuted",action="store_true",help="Enable game audio for this diagnostic only")
parser.add_argument("--voice-levels",action="store_true",help="Measure the full opening movie and following battle")
parser.add_argument("--sound-calls",action="store_true",help="Capture DSOUND and FE calls with voice levels, skipping opening movie")
options=parser.parse_args()
if options.camera_blend and (not options.batch_local or options.blend_trace): parser.error("Use batch-local")
if options.blend_trace and not options.batch_local: parser.error("Use --batch-local")
if options.batch_local and (not options.fast_clip or options.transition_profile): parser.error("Use fast clip alone")
if options.transition_profile and not options.fast_clip: parser.error("Use --fast-clip")
if options.fast_clip and not options.pack_fixed: parser.error("Use --pack-fixed")
if options.pack_fixed and (not options.async_release or options.cross_poll or options.stage_cost): parser.error("Use standalone async mode")
if options.stage_cost and (not options.async_release or options.cross_poll): parser.error("Use standalone async mode")
if options.cross_poll and not options.async_release: parser.error("Use --async-release")
if options.async_release and not options.resident_check: parser.error("Use --resident-check")
if options.resident_check and not options.reuse_transform: parser.error("Use --reuse-transform")
if options.reuse_transform and (not options.ay8 or options.coalesce): parser.error("Use AY8 without coalescing")
if options.coalesce and not options.ay8: parser.error("--coalesce requires --ay8")
if options.ay8:
    exe=exe.with_name("forest_camera.exe" if options.camera_blend else "forest_blend_trace.exe" if options.blend_trace else "forest_local.exe" if options.batch_local else "forest_transition.exe" if options.transition_profile else "forest_clip.exe" if options.fast_clip else "forest_pack.exe" if options.pack_fixed else "forest_stage.exe" if options.stage_cost else "forest_cross.exe" if options.cross_poll else "forest_async.exe" if options.async_release else "forest_resident_check.exe" if options.resident_check else "forest_reuse.exe" if options.reuse_transform else "forest_coalesce.exe" if options.coalesce else "forest_ay8.exe")
elif options.release_trace:
    exe=exe.with_name("forest_release.exe")
elif options.compact_fixed and options.joint_profile:
    exe = exe.with_name("forest_compact_profile.exe")
elif options.compact_fixed:
    exe = exe.with_name("forest_compact.exe")
elif options.fixed_gpu:
    exe = exe.with_name("forest_fixed_gpu.exe")
elif options.joint_profile:
    exe = exe.with_name("forest_joint.exe")
elif options.profile_rcp:
    exe = exe.with_name("forest_rcp.exe")
elif options.shaders:
    exe = exe.with_name("forest_shaders.exe")
elif options.fixed_cache:
    exe = exe.with_name("forest_fixed.exe")
elif options.geometry:
    exe = exe.with_name("forest_geometry.exe")
elif options.trace_gaps:
    exe = exe.with_name("forest_gap.exe")
tasks = subprocess.check_output(["tasklist", "/nh"], text=True).lower()
if any(name in tasks for name in ("forest_ay8.exe","forest_release.exe","forest_compact_profile.exe", "forest_compact.exe", "forest_fixed_gpu.exe", "forest_joint.exe", "forest_rcp.exe", "forest_shaders.exe", "forest_fixed.exe", "forest_geometry.exe", "forest_gap.exe", "forest_clock.exe", "third_age_recomp.exe")):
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

if options.sound_calls:
    env["TA_SOUND_CALLS"]=str(run/"calls.bin")
if options.voice_levels or options.sound_calls:
    env["TA_VOICE_LEVELS"]=str(run/"levels.bin")
if options.unmuted:
    env.pop("RECOMP_AUDIO_MUTE",None)
env.pop("RECOMP_USB",None)
env["THIRDAGE_DIAGNOSTIC_A_FILE"]=str(run/"pad-a")
env["THIRDAGE_DIAGNOSTIC_BATTLE_A"]="1"
with ((run / "native.out").open("wb") as out,
      (run / "native.err").open("wb") as err,
      (run / "native.err").open("rb") as trace):
    game = subprocess.Popen([exe], cwd=root, env=env, stdout=out, stderr=err,
                            stdin=subprocess.DEVNULL)
    print(run, game.pid, flush=True)
    deadline = time.monotonic() + (540 if options.voice_levels else 360)
    def menu_pixels(buf):
        return bytes(buf[54+(479-y)*1920+x*3+c] for y in range(320,391,3) for x in range(245,400,3) for c in range(3))
    reference=menu_pixels((base/'forest-gpu-ucb7ndsw/present011.bmp').read_bytes())
    stage=0
    combat = False
    post_battle = False
    movie = b"e1c1idri.vid"
    tail = b""
    watch=None
    try:
        if options.engine_watch:
            import engine_watch
            watch=engine_watch.start(run,game.pid)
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
                elif stage==2 and not options.voice_levels and time.monotonic()-opening>=6:
                    (run/'pad-a').write_text('2 A')
                    stage=3
                if movie in data.lower():
                    post_battle = True
                    deadline = time.monotonic() + (200 if options.joint_profile or options.compact_fixed else 180 if options.profile_rcp else 25)
                    print("Idrial movie opened, post-battle timer started", flush=True)
                tail = data[-128:]
            if not post_battle and not combat and (run / "battle").exists():
                combat = True
                deadline = time.monotonic() + 150
                print("Combat timer started", flush=True)
            if options.engine_watch:
                with (run/"launcher.txt").open("a") as ticks:
                    print(engine_watch.qpc(),stage,file=ticks)
            time.sleep(0.317 if options.poll_control and stage==3 else 0.5)
    finally:
        if game.poll() is None:
            game.terminate()
            game.wait(timeout=10)
        if watch:
            watch[0].set()
            watch[1].join(timeout=3)
        print("Exited", game.returncode)
