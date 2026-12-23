"""Compare private init.bin captures by guest vblank, from encounter to setup."""
from collections import Counter
from pathlib import Path
import sys
import numpy as np

for path in sys.argv[1:]:
    src=Path(path)/"init.bin"
    rows=np.memmap(src,mode="r",dtype="i8,20u4",shape=(src.stat().st_size//88,))["f1"]
    start=np.flatnonzero((rows[:,0]==0xde619)&(rows[:,1]==0x1b7ef0))[-1]
    span=rows[start:]
    span=span[:np.flatnonzero(span[:,0]==0x20b030)[0]+1]
    print(src.parent.name, "origin",span[0,3])
    for z in span:
        ip,fn,_,vb=map(int,z[:4])
        if ip==0xde619:
            if fn not in (0x1b4540,0x1b7840,0x1b7ef0,0x1b7e70,0x18cfe0):continue
            if fn==0x18cfe0 and z[13]==0:continue
            # Raw stack slots, not a claim that every slot is an argument.
            print(vb-int(span[0,3]),"script",hex(fn),*[hex(int(k)) for k in z[10:18]])
        elif ip in (0x1b7840,0x15d60,0x20b030,0x1e7fd4,0x1e8400,0x1af980):
            print(vb-int(span[0,3]),"site",hex(ip))
    sound=span[span[:,0]==0x18bed0]
    print("audio: play",len(sound),"by ESI",Counter(map(hex,sound[:,8])))
    print("event offsets",sound[:,3]-span[0,3])
