"""Bounded Windows GPU engine time sampler. Only local PID and timing metadata."""
import ctypes as c
import threading
import time
from pathlib import Path

class Raw(c.Structure):
    _fields_=[("status",c.c_uint32),("stamp",c.c_uint32*2),("value",c.c_int64),
              ("second",c.c_int64),("multi",c.c_uint32)]
class Item(c.Structure):
    _fields_=[("name",c.c_wchar_p),("raw",Raw)]
pdh=c.WinDLL("pdh")
def check(status):
    if status: raise OSError(hex(status & 0xffffffff))
def qpc():
    t=c.c_int64()
    c.windll.kernel32.QueryPerformanceCounter(c.byref(t))
    return t.value
def process_name(pid):
    # Only retain the executable basename for competing GPU workloads.
    kernel=c.WinDLL("kernel32")
    kernel.OpenProcess.restype=c.c_void_p
    handle=c.c_void_p(kernel.OpenProcess(0x1000,False,pid))
    if not handle: return None
    try:
        size=c.c_uint32(32768)
        name=c.create_unicode_buffer(size.value)
        if kernel.QueryFullProcessImageNameW(handle,0,name,c.byref(size)):
            return Path(name.value).name
    finally:
        kernel.CloseHandle(handle)

def sample(run,pid,done,limit=360):
    query=c.c_void_p()
    counter=c.c_void_p()
    check(pdh.PdhOpenQueryW(None,None,c.byref(query)))
    try:
        check(pdh.PdhAddEnglishCounterW(query,r"\GPU Engine(*)\Running Time",None,c.byref(counter)))
        buf=c.create_string_buffer(2**20)
        prev={}
        seen=set()
        stop=time.monotonic()+limit
        with (run/"engines.tsv").open("w") as out:
            print(pid,file=out)
            while not done.is_set() and time.monotonic()<stop:
                start=qpc()
                check(pdh.PdhCollectQueryData(query))
                end=qpc()
                size,count=c.c_uint32(len(buf)),c.c_uint32()
                status=pdh.PdhGetRawCounterArrayW(counter,c.byref(size),c.byref(count),buf)
                if status & 0xffffffff == 0x800007d2:
                    buf=c.create_string_buffer(size.value*2)
                    continue
                check(status)
                data={item.name:item.raw.value for item in (Item*count.value).from_buffer(buf)
                      if item.raw.status<=1}
                print(start,end,*(f"{k}={v-prev[k]}" for k,v in data.items()
                      if k in prev and v>prev[k]),file=out)
                for key,value in data.items():
                    if "_engtype_3D" not in key or key not in prev or value-prev[key]<100000: continue
                    other=int(key.split("_")[1])
                    if other==pid or other in seen: continue
                    name=process_name(other)
                    if name:
                        with (run/"busy-engines.txt").open("a",encoding="utf-8") as names:
                            print(other,name,file=names)
                        seen.add(other)
                prev=data
                done.wait(0.075)
    finally:
        check(pdh.PdhCloseQuery(query))

def start(run,pid):
    done=threading.Event()
    thread=threading.Thread(target=sample,args=(run,pid,done),daemon=True)
    thread.start()
    return done,thread
