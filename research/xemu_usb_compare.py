"""One bounded original-guest USB reference trace. Breakpoints perturb timing."""
import hashlib
import argparse
import json
import socket
import struct
import subprocess
import time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--dma', action='store_true', help='Observe original report DMA construction for a bounded 110 seconds')
parser.add_argument('--audio', action='store_true', help='Observe original DSP load/completion and update publication for 240 seconds')
parser.add_argument('--feedback', action='store_true', help='Observe audio load completion and record-11 voice setup')
args = parser.parse_args()
if sum((args.audio, args.dma, args.feedback)) > 1:
    parser.error('select one observation mode')
folder = root / 'dump/analysis'
exe = Path.home() / Path('AppData/Local/Microsoft/WinGet/Packages/xemu-project.xemu_Microsoft.Winget.Source_8wekyb3d8bbwe/xemu.exe')
assert hashlib.sha256(exe.read_bytes()).hexdigest().upper() == '7DA537938EA2AC09F894186BA793C9AE51DFF37C95903B0002273B8D363818B7'
assert 'xemu.exe' not in subprocess.check_output(['tasklist','/FO','CSV'],text=True).lower()
name = 'xemu-usb-' + str(time.time_ns())
config = folder / (name + '.toml')
eeprom = folder / (name + '-eeprom.bin')
eeprom.write_bytes((folder/'xemu-eeprom.bin').read_bytes())
original_config = (folder/'xemu-soft-fpu.toml').read_text()
config.write_text(original_config.replace(
    "eeprom_path = 'D:\\Dev\\ThirdAge\\dump\\analysis\\xemu-eeprom.bin'",
    "eeprom_path = '" + str(eeprom) + "'"))
assert str(eeprom) in config.read_text()
sites = {0x23cbd9:'configuration_reply_callback', 0x23caca:'class_driver_selection',
         0x23cae9:'class_driver_indirect_call', 0x23ebc9:'xid_request_construction',
         0x23e783:'xid_completion_callback', 0x16e60:'startup_finish_callback'}
if args.dma:
    sites = {0x24143a:'physical_address_call', 0x241440:'physical_address_result',
             0x241592:'physical_cursor_return', 0x2415e3:'td_cbp_store',
             0x16e60:'startup_finish_callback'}
if args.audio:
    sites = {0x21e8ac:'dsp_load_publish', 0x21e8b3:'dsp_load_completed',
             0x222e02:'scratch_pool_growth', 0x21e931:'dsp_update_publish'}
if args.feedback:
    sites = {0x21e8b3:'dsp_load_completed', 0x221d32:'feedback_stride',
             0x221629:'feedback_slot'}
limit = 240 if args.audio or args.feedback else (110 if args.dma else 180)
result = {'method':'Original guest under xemu; hardware execution breakpoints and '
          'read-only register/memory inspection. Snapshot HDD, private EEPROM. '
          'Not hardware evidence; stops perturb timing.',
          'xemu_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(), 'events':[]}
start = time.monotonic(); p = None

def one(s):
    b=s.recv(1)
    if not b: raise EOFError('debugger disconnected')
    return b

def packet(s, command, timeout=5):
    s.settimeout(timeout); raw=command.encode()
    s.sendall(b'$'+raw+f'#{sum(raw)&255:02x}'.encode())
    while one(s)!=b'+': pass
    while one(s)!=b'$': pass
    data=bytearray()
    while (b:=one(s))!=b'#': data.extend(b)
    checksum=one(s)+one(s)
    if int(checksum,16)!=(sum(data)&255): raise ValueError('checksum mismatch')
    s.sendall(b'+'); return data.decode()

def read(s, address, size):
    value=packet(s,f'm{address:x},{size:x}')
    return None if value.startswith('E') else value

try:
    with (folder/(name+'.out.log')).open('xb') as out,(folder/(name+'.err.log')).open('xb') as err:
        p=subprocess.Popen([str(exe),'-config_path',str(config),'-snapshot',
            '-gdb','tcp:127.0.0.1:1236','-S'],cwd=root,stdout=out,stderr=err)
        while True:
            if p.poll() is not None: raise RuntimeError('xemu exited')
            try:
                s=socket.create_connection(('127.0.0.1',1236),timeout=1);break
            except (OSError,socket.timeout):
                if time.monotonic()-start>30: raise
                time.sleep(.2)
        with s:
            s.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            packet(s,'?')
            if packet(s,'Z1,35326,1')!='OK': raise RuntimeError('entry breakpoint refused')
            armed=False; counts={}
            while time.monotonic()-start<limit:
                stop=packet(s,'c',max(1,limit-(time.monotonic()-start)))
                registers=bytes.fromhex(packet(s,'g'))
                regs=struct.unpack('<10I',registers[:40]); ip=regs[8]
                if not armed:
                    if ip!=0x35326: raise RuntimeError(f'unexpected entry {ip:x}')
                    packet(s,'z1,35326,1')
                    for site in sites:
                        if packet(s,f'Z1,{site:x},1')!='OK': raise RuntimeError('site refused')
                    armed=True;continue
                if ip not in sites: raise RuntimeError(f'unexpected stop {stop} {ip:x}')
                event={'seconds':round(time.monotonic()-start,3),'site':hex(ip),
                    'name':sites[ip],'registers':list(regs),
                    'stack':read(s,regs[4],32),'usb_globals':read(s,0x2861d0,256),
                    'xid_globals':read(s,0x2862c0,80)}
                result['events'].append(event)
                if args.feedback:
                    event.pop('usb_globals', None)
                    event.pop('xid_globals', None)
                    event['record11'] = read(s, 0x225418, 16)
                    if ip == 0x21e8b3:
                        event['command_address'] = regs[3]
                        event['header'] = read(s, regs[3]-16, 24)
                    else:
                        voice = regs[7] if ip == 0x221d32 else regs[6]
                        event['voice'] = voice
                        event['stride'] = regs[0] if ip == 0x221d32 else None
                        for field, offset, extent in (('format', 0x70, 24),
                                                      ('descriptor', 0x80, 0xD8)):
                            pointer = read(s, voice + offset, 4)
                            if pointer is not None and len(pointer) == 8:
                                address = struct.unpack('<I', bytes.fromhex(pointer))[0]
                                if address:
                                    event[field] = read(s, address, extent)
                if args.audio:
                    event.pop('usb_globals', None)
                    event.pop('xid_globals', None)
                    event['allocation_records'] = read(s, 0x225368, 256)
                    if ip in (0x21e8ac, 0x21e8b3):
                        event['command_address'] = regs[3]
                        event['header'] = read(s, regs[3]-16, 24)
                    elif ip == 0x222e02:
                        event['scratch_object'] = read(s, regs[1], 40)
                    elif ip == 0x21e931:
                        event['header'] = read(s, regs[0], 24)
                        if event['header'] is not None:
                            header = struct.unpack('<6I', bytes.fromhex(event['header']))
                            # EAX points to scratch+800 immediately before the
                            # original store of command 2 at [EAX+10].
                            if header == (0x32, 0x4e0, 0x1c60, 0x84, 0, 0):
                                address = regs[0] - 0x800 + header[2]
                                size = header[3] * 4
                                if regs[0] >= 0x800 and address + size <= 0x100000000:
                                    event['parameter_address'] = address
                                    payload = read(s, address, size)
                                    if payload is not None and len(payload) == size * 2:
                                        event['parameter_payload'] = payload
                                        event['parameter_sha256'] = hashlib.sha256(
                                            bytes.fromhex(payload)).hexdigest()
                if args.dma:
                    event['frame_minus28'] = read(s, regs[5]-40, 56) if regs[5]>=40 else None
                    # EDI is helper-dependent, not universally the URB pointer.
                    event['edi_memory'] = read(s, regs[7], 48) if regs[7] else None
                print(event['name'],event['seconds'],flush=True)
                counts[ip]=counts.get(ip,0)+1
                cap = 32 if args.feedback else (16 if args.audio else (64 if args.dma and ip!=0x16e60 else (1 if args.dma else 4)))
                packet(s,f'z1,{ip:x},1')
                if counts[ip] < cap:
                    # xemu may stop repeatedly at the same execution breakpoint
                    # on continue. Retire this instruction before rearming it.
                    event['step_stop'] = packet(s, 's')
                    event['step_registers'] = packet(s, 'g')[:80]
                    if packet(s,f'Z1,{ip:x},1') != 'OK':
                        raise RuntimeError('breakpoint rearm refused')
                if ip==0x16e60 and not args.dma:
                    result['terminal']='startup finish callback plus human test window'
                    for site in sites:
                        if counts.get(site,0)<4: packet(s,f'z1,{site:x},1')
                    window=min(60,max(1,180-(time.monotonic()-start)))
                    print('Startup finish reached; resuming for',round(window),
                          'seconds of menu/controller testing.',flush=True)
                    before=time.monotonic()
                    try:
                        result['test_window_stop']=packet(s,'c',window)
                    except socket.timeout:
                        result['test_window_stop']='human test window elapsed'
                    result['human_test_seconds']=round(time.monotonic()-before,3)
                    break
except Exception as exc:
    if isinstance(exc, socket.timeout) and (args.dma or args.audio or args.feedback):
        result['terminal']='bounded observation window elapsed'
    else:
        result['error']=repr(exc);print(result['error'],flush=True)
finally:
    if p:
        if p.poll() is None:p.terminate()
        p.wait(timeout=10)
    result['seconds']=round(time.monotonic()-start,3)
    result['stopped_owned_process']=True
    (folder/(name+'.json')).write_text(json.dumps(result,indent=2))
    print(name,'owned xemu stopped; no relaunch',flush=True)
