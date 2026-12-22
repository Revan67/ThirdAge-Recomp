"""Manual observation-only comparison. One executable per invocation; no retries.

Requires explicitly approved, disposable default save storage (marker below).
Never moves/restores save folders itself. Output stays in ignored analysis.
"""
import argparse
import base64
from contextlib import ExitStack
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'dump/analysis/matched-playback'
KNOWN = {
    'old': ('build/Release/third_age_recomp.exe',
            '1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09'),
    'new': ('dump/analysis/playback-reference-new-1CE9F899.exe',
            '1CE9F89984BBA83955806D67900081A132E4386BD8C39AEF0A03AA3BDBA32D62'),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', choices=KNOWN, required=True)
    parser.add_argument('--name', required=True)
    parser.add_argument('--usb', action='store_true')
    parser.add_argument('--audio-trace', action='store_true')
    parser.add_argument('--managed-redirection', action='store_true',
                        help='isolate PowerShell Start-Process redirection')
    parser.add_argument('--seconds', type=int, default=90, choices=range(10, 121))
    args = parser.parse_args()
    if not re.fullmatch(r'[a-z0-9-]{1,80}', args.name):
        parser.error('name must be a simple lowercase label')
    exe_rel, expected = KNOWN[args.build]
    exe = ROOT / exe_rel
    digest = hashlib.file_digest(exe.open('rb'), 'sha256').hexdigest().upper()
    if digest != expected:
        parser.error('executable does not match approved baseline identity')
    shell = C.WinDLL('shell32', use_last_error=True)
    buf = C.create_unicode_buffer(260)
    if shell.SHGetFolderPathW(None, 28, None, 0, buf) != 0:
        parser.error('cannot resolve default save root')
    save = Path(buf.value) / 'xboxrecomp'
    marker = save / 'matched-playback-test.json'
    if not marker.is_file() or json.loads(marker.read_text()).get('disposable') is not True:
        parser.error('approved disposable storage marker absent; refusing launch')
    # No existing recomp, including another project, may use shared test storage.
    inventory = subprocess.check_output(
        ['tasklist', '/FI', 'IMAGENAME eq third_age_recomp.exe', '/FO', 'CSV'],
        text=True)
    if 'third_age_recomp.exe' in inventory.lower():
        parser.error('existing game process; refusing duplicate')
    OUT.mkdir(parents=True, exist_ok=True)
    result_path = OUT / (args.name + '.json')
    out_path = OUT / (args.name + '.out.log')
    err_path = OUT / (args.name + '.err.log')
    if any(p.exists() for p in (result_path, out_path, err_path)):
        parser.error('run name already used; refusing overwrite')
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('RECOMP_', 'THIRDAGE_'))}
    env['RECOMP_WATCHDOG_SECS'] = str(args.seconds + 5)
    if args.usb:
        env['RECOMP_USB'] = '1'
    if args.audio_trace:
        env['RECOMP_AUDIO_TRACE'] = '1'
    result = {'build': args.build, 'sha256': digest, 'cwd': str(ROOT),
              'arguments': [], 'usb_requested': args.usb,
              'audio_trace': args.audio_trace, 'managed_redirection': args.managed_redirection,
              'save_root': str(save),
              'test_state': json.loads(marker.read_text()),
              'environment_controls': {k: v for k, v in env.items()
                  if k.startswith(('RECOMP_', 'THIRDAGE_'))},
              'method': ('PowerShell managed redirection' if args.managed_redirection
                         else 'Native file handles') + '; normal window; external read-only '
                        'guest samples at 100ms. Not atomic. Log times are '
                        'observer receipt times, not guest event timestamps.',
              'events': [], 'log_events': [], 'samples': []}
    k = C.WinDLL('kernel32', use_last_error=True)
    k.OpenProcess.argtypes = [W.DWORD, W.BOOL, W.DWORD]
    k.OpenProcess.restype = W.HANDLE
    k.ReadProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p,
                                    C.c_size_t, C.POINTER(C.c_size_t)]
    k.CloseHandle.argtypes = [W.HANDLE]
    k.TerminateProcess.argtypes = [W.HANDLE, W.UINT]

    def words(handle, address, count):
        data = (C.c_uint32 * count)()
        got = C.c_size_t()
        if not k.ReadProcessMemory(handle, address, data, C.sizeof(data), C.byref(got)):
            return None
        return list(data) if got.value == C.sizeof(data) else None

    process = None
    handle = None
    start = time.monotonic()
    bias = None
    last_state = None
    menu = None
    carry = b''
    observed = re.compile(rb'\[(?:APU|BOOT|XA2|AUDIO|APU-VOICE|XA2-QUEUE|OHCI|WATCHDOG|FBWIN)[^\]]*\]|KeConnectInterrupt|Movies\\|LoadOnce|GlobScen')
    try:
        with ExitStack() as files:
            # No hidden startup flag, shell, instrumentation injection or fallback.
            if args.managed_redirection:
                ps = (Path.home() / '.cache/codex-runtimes/codex-primary-runtime/'
                      'dependencies/native/powershell/pwsh.exe')
                command = (f"$p=Start-Process -FilePath '{exe}' -WorkingDirectory '{ROOT}' "
                           f"-WindowStyle Normal -RedirectStandardOutput '{out_path}' "
                           f"-RedirectStandardError '{err_path}' -PassThru; "
                           "Write-Output $p.Id; $p.WaitForExit(); exit $p.ExitCode")
                encoded = base64.b64encode(command.encode('utf-16-le')).decode('ascii')
                process = subprocess.Popen([ps, '-NoProfile', '-EncodedCommand', encoded],
                    cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                    text=True, encoding='utf-8')
                pid_line = process.stdout.readline().strip()
                if not pid_line.isdecimal():
                    raise RuntimeError('Managed launcher did not report a child PID')
                game_pid = int(pid_line)
            else:
                stdout = files.enter_context(out_path.open('xb'))
                stderr = files.enter_context(err_path.open('xb'))
                process = subprocess.Popen([str(exe)], cwd=ROOT, env=env,
                                           stdout=stdout, stderr=stderr)
                game_pid = process.pid
            result['pid'] = game_pid
            result['launcher_pid'] = process.pid
            result['launch_ready_seconds'] = round(time.monotonic() - start, 3)
            print(f'{args.name}: started PID {game_pid}', flush=True)
            # TERMINATE is only used to stop this owned game at the bound.
            handle = k.OpenProcess(0x411, False, game_pid)
            if not handle:
                raise OSError(C.get_last_error(), 'OpenProcess read-only failed')
            with err_path.open('rb') as reader:
                while process.poll() is None:
                    elapsed = time.monotonic() - start
                    if elapsed >= args.seconds:
                        result['terminal'] = 'time bound'
                        break
                    chunk = reader.read()
                    carry += chunk
                    lines = carry.split(b'\n')
                    carry = lines.pop()
                    for raw in lines:
                        match = re.search(rb'offset \+(\d+) from Xbox base', raw)
                        if match:
                            bias = int(match[1])
                        if observed.search(raw):
                            result['log_events'].append({'seconds': round(elapsed, 3),
                                'line': raw.decode('utf-8', 'replace').strip()})
                    if bias is not None:
                        q = words(handle, bias + 0x3153a0, 8)
                        ui = words(handle, bias + 0x310514, 1)
                        if q and ui:
                            state = (q[0], q[2], q[4])
                            sample = {'seconds': round(elapsed, 3), 'flag': q[0],
                                'count': q[2], 'index': q[4], 'ui_ms': ui[0],
                                'command_words': words(handle, bias + 0x804d0810, 6)}
                            result['samples'].append(sample)
                            if state != last_state:
                                result['events'].append(sample)
                                print(json.dumps(sample), flush=True)
                                last_state = state
                            if q[2] == 15 and q[4] >= 15:
                                if menu is None:
                                    menu = time.monotonic()
                                if time.monotonic() - menu >= 8:
                                    result['terminal'] = 'queue complete plus eight seconds'
                                    break
                    time.sleep(.1)
    except BaseException as exc:
        result['error'] = repr(exc)
        raise
    finally:
        if process is not None:
            result['running_at_stop'] = process.poll() is None
            if process.poll() is None:
                if args.managed_redirection and handle:
                    k.TerminateProcess(handle, 1)
                else:
                    process.terminate()
            process.wait(timeout=10)
            result['exit_code'] = process.returncode
            result['stopped_owned_process'] = True
        if handle:
            k.CloseHandle(handle)
        result['seconds'] = round(time.monotonic() - start, 3)
        result_path.write_text(json.dumps(result, indent=2), encoding='utf-8')
        print('Owned process stopped; no relaunch.', flush=True)


if __name__ == '__main__':
    main()
