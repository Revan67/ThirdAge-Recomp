"""Check the CPU reference against archived D3D11 results, then compare D3D12."""
from pathlib import Path
import re
import struct
import subprocess
import sys
from statistics import median

root = Path(__file__).resolve().parents[2]
exe = root / "dump/analysis/d3d12-replay/replay.exe"
folder = Path(sys.argv[1]).resolve()
packets = sorted(folder.glob("packet-*.bin"))
if not packets:
    raise SystemExit("No draw packets")
log = (folder / "native.err").read_text(errors="replace")
stats = {}
for line in log.splitlines():
    if "[FOREST-GPU] candidate=" in line:
        candidate = int(re.search(r"candidate=(\d+)", line)[1])
    if "[FOREST-GPU] color_sw=" in line:
        stats[candidate] = dict(re.findall(r"(\w+)=(\d+)", line))


def metrics(before, cpu, gpu):
    color, depth = cpu
    target, zeta = gpu
    sw = {i for i,(c,z) in enumerate(zip(color,depth)) if c!=before[0][i] or z!=before[1][i]}
    hw = {i for i,(c,z) in enumerate(zip(target,zeta)) if c!=before[0][i] or z!=before[1][i]}
    shared = sw & hw
    channels = [[abs(((color[i]>>shift)&255)-((target[i]>>shift)&255))
                 for shift in (0,8,16,24)] for i in shared]
    dz = [abs((depth[i]>>8)-(zeta[i]>>8)) for i in shared]
    exceptions = sw ^ hw
    for i in shared:
        if abs((depth[i]>>8)-(zeta[i]>>8))>2 or any(
            abs(((color[i]>>k)&255)-((target[i]>>k)&255))>2 for k in (0,8,16,24)
        ):
            exceptions.add(i)
    return exceptions, dict(overlap=len(shared), only_sw=len(sw-hw), only_gpu=len(hw-sw),
                rgba_within_2=sum(max(c)<=2 for c in channels), depth_within_2=sum(z<=2 for z in dz),
                rgba_abs_sum=sum(map(sum,channels)), depth_abs_sum=sum(dz))

def surfaces(data, start, size):
    return [memoryview(data)[start+i*size:start+(i+1)*size].cast("I") for i in range(2)]

result = subprocess.run([exe, *packets], stdout=subprocess.PIPE, timeout=60, check=True)
if "--batch" in sys.argv[2:]:
    split = subprocess.run([exe, "--split", *packets], stdout=subprocess.PIPE, timeout=60, check=True)
    if result.stdout != split.stdout:
        raise SystemExit("Split draws differ from original draws")
    print("Split draws match all individual replay outputs exactly")
offset = 0
errors = 0
totals = {}
for path in packets:
    data = path.read_bytes()
    header = struct.unpack_from("<20I", data, 8)
    size = 4 * header[0] * header[1]
    start = 88 + 40 * header[17] + header[18]
    if len(data)<start+4*size or len(result.stdout)<offset+4*size:
        raise ValueError("Truncated surfaces")
    before = surfaces(data,start,size)
    saved = surfaces(data,start+2*size,size)
    cpu = surfaces(result.stdout,offset,size)
    gpu = surfaces(result.stdout,offset+2*size,size)
    offset += 4*size
    index = int(path.stem.split("-")[-1])
    old_pixels, old = metrics(before,cpu,saved)
    diff = {k:(v,int(stats[index][k])) for k,v in old.items() if v!=int(stats[index][k])}
    for x,y,sc,sz,gc,gz in struct.iter_unpack("<6I",data[start+4*size:]):
        i = y*header[0]+x
        if (cpu[0][i],cpu[1][i],saved[0][i],saved[1][i]) != (sc,sz,gc,gz):
            diff[(x,y)] = "outlier mismatch"
    if diff:
        errors += 1
        print(path.name,"reference mismatch",diff)
        continue
    pixels_out, report = metrics(before,cpu,gpu)
    if not pixels_out.issubset(old_pixels):
        errors += 1
        print("New outliers", pixels_out - old_pixels)
    coords = [(i%header[0],i//header[0]) for i in sorted(pixels_out)]
    print(path.name,report,coords)
    for key,value in report.items():
        totals[key] = totals.get(key,0) + value
print("Totals",totals)
if offset != len(result.stdout) or errors:
    raise SystemExit("Reference check failed")

if "--batch" in sys.argv[2:]:
    run = subprocess.run([exe, "--batch", *packets], capture_output=True, timeout=60)
    if run.returncode:
        raise SystemExit(run.stderr.decode(errors="replace"))
    first = packets[0].read_bytes()
    d = struct.unpack_from("<20I",first,8)
    size = d[0]*d[1]*4
    if len(run.stdout)!=4*size:
        raise ValueError("Invalid batch output size")
    before = surfaces(first,88+40*d[17]+d[18],size)
    cpu = surfaces(run.stdout,0,size)
    gpu = surfaces(run.stdout,2*size,size)
    outliers, report = metrics(before,cpu,gpu)
    print("Batch", report)
    print("Outliers",sorted((i%d[0],i//d[0]) for i in outliers)[:20])
    samples = [list(map(float,line.split()[1:])) for line in run.stderr.splitlines()
               if line.startswith(b"us ")]
    if len(samples)!=25 or any(len(row)!=4 for row in samples):
        raise ValueError("Invalid timing series")
    for name, values in zip(("CPU","GPU timestamp","Resident wall","Round-trip wall"),zip(*samples)):
        print(name, "median us",median(values),"range",min(values),max(values))
