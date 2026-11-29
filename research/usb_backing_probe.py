"""ThirdAge-specific, read-only split-bank probe. One 12-second owned run."""
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

root = Path(__file__).resolve().parents[1]
exe = root / 'build-gameplay/Reference/controller_reference.exe'
assert hashlib.sha256(exe.read_bytes()).hexdigest().upper() == '65B661EA874E19C6FB4BFC9702C09A437AD7A0083DEEE3BF0FDF25ABECBE349A'
inventory = subprocess.check_output(['tasklist', '/FO', 'CSV'], text=True).lower()
assert not any(n in inventory for n in ('third_age_recomp.exe', 'controller_reference.exe'))
folder = root / 'dump/analysis'
name = 'usb-backing-' + str(time.time_ns())
env = {k:v for k,v in os.environ.items() if not k.upper().startswith(('RECOMP_', 'THIRDAGE_'))}
env.update(RECOMP_USB='1', RECOMP_USB_TRACE='1', RECOMP_WATCHDOG_SECS='17',
           THIRDAGE_SAVE_DIR=str(folder / 'gameplay-test-saves'))
k = C.WinDLL('kernel32', use_last_error=True)
k.OpenProcess.argtypes = [W.DWORD, W.BOOL, W.DWORD]
k.OpenProcess.restype = W.HANDLE
k.ReadProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t)]
k.CloseHandle.argtypes = [W.HANDLE]
result = {'method':'External read-only samples; not atomic; observed title addresses only.',
          'build_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(), 'samples':[]}
p = None
handle = None
start = time.monotonic()
try:
    with (folder/(name+'.out.log')).open('xb') as out, (folder/(name+'.err.log')).open('xb') as err:
        p = subprocess.Popen([str(exe)], cwd=root, env=env, stdout=out, stderr=err)
        handle = k.OpenProcess(0x410, False, p.pid)
        if not handle: raise OSError(C.get_last_error())
        def words(va, count):
            buf = (C.c_uint32 * count)(); got = C.c_size_t()
            if not k.ReadProcessMemory(handle, va+0x10000, buf, C.sizeof(buf), C.byref(got)):
                return None
            return list(buf) if got.value == C.sizeof(buf) else None
        while p.poll() is None and time.monotonic()-start < 12:
            sample = {'seconds':round(time.monotonic()-start,3),
                      'context':words(0x80000784,8),
                      'queue':words(0x3153a0,8), 'banks':{}}
            for physical in (0x4f7000,0x4f7940,0x4f7970):
                sample['banks'][hex(physical)] = {
                    'low':words(physical,8), 'contiguous':words(0x80000000+physical,8)}
            result['samples'].append(sample)
            time.sleep(.2)
finally:
    if p:
        if p.poll() is None: p.terminate()
        p.wait(timeout=10)
    if handle: k.CloseHandle(handle)
    result['stopped_owned_process'] = True
    (folder/(name+'.json')).write_text(json.dumps(result,indent=2))
    print(name, 'stopped; no relaunch')
    for sample in result['samples']:
        if any(b['contiguous'] and any(b['contiguous']) and b['low'] != b['contiguous']
               for b in sample['banks'].values()):
            print(json.dumps(sample)); break
