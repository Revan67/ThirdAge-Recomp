"""GPL-2.0-or-later. Manual, finite offline replay; no runtime editing authority.

Only the pinned existing GP profile is selectable. Outputs stay in the private
project analysis directory. No service, scheduler, watch mode or restart loop.
"""
import argparse
import ctypes as C
from datetime import datetime, timezone
from ctypes import wintypes as W
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import struct
import time

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'dump/analysis/dsp-research'
HARNESS = ROOT / 'build/tests/dsp_interpreter/Release/dsp_program_probe.exe'
PROFILE = 'vp-shadow-experiment-v1'
ASSUMPTIONS = ['counter-v1', 'halt-v1', 'single-frame-v1', 'exact-GP-59D2',
               'DMA: 7 descriptor cycles + 1 per payload word',
               'Q1.23 saturated nearest-ties-away']


def digest(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def private(path):
    path = Path(path).resolve()
    if not path.is_relative_to(OUTPUT.resolve()):
        raise ValueError('Research writes must stay under dump/analysis/dsp-research')
    return path


def load_item(path):
    data = json.loads(Path(path).read_text(encoding='utf-8'))
    if data.get('schema') != 1 or data.get('profile') != PROFILE:
        raise ValueError('Unapproved schema/profile; no automatic model expansion')
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,80}', data.get('capture_id', '')):
        raise ValueError('Invalid capture identity')
    if data.get('harness_sha256', '').lower() != digest(HARNESS):
        raise ValueError('Harness identity mismatch')
    files = {}
    for name, size in [('pram', 8192), ('low', 16384), ('rings', 12288), ('vp', 4272)]:
        entry = data['inputs'][name]
        file = Path(entry['path']).resolve()
        if not file.is_relative_to((ROOT / 'dump/analysis').resolve()):
            raise ValueError('Inputs must be private analysis artifacts')
        if file.stat().st_size != size or digest(file) != entry['sha256'].lower():
            raise ValueError(f'{name}: size/hash mismatch')
        files[name] = file
    bundle = data.get('command_bundle')
    if bundle:
        raw_path = Path(bundle['path']).resolve()
        if not raw_path.is_relative_to((ROOT / 'dump/analysis').resolve()) or digest(raw_path) != bundle['sha256']:
            raise ValueError('Command bundle identity mismatch')
        raw = raw_path.read_bytes()
        if len(raw) != 37080:
            raise ValueError('Invalid command bundle length')
        header = struct.unpack_from('<32I', raw)
        if header[:2] != (0x31424344, 1) or header[5] != bundle['command'] or header[8] != bundle['scratch_command']:
            raise ValueError('Invalid bundle metadata')
        for name, start, end in [('pram',128,8320),('low',8320,24704),('rings',24704,36992)]:
            if files[name].read_bytes() != raw[start:end]:
                raise ValueError('Normalized state differs from captured bundle')
    return data, files


class Job:
    """Windows job closes all descendants even if this supervisor is killed."""
    def __init__(self):
        if os.name != 'nt':
            raise RuntimeError('Worker execution requires Windows job-object containment')
        class Basic(C.Structure):
            _fields_ = [('process_time', C.c_int64), ('job_time', C.c_int64),
                        ('flags', W.DWORD), ('min_ws', C.c_size_t), ('max_ws', C.c_size_t),
                        ('active', W.DWORD), ('affinity', C.c_size_t),
                        ('priority', W.DWORD), ('scheduling', W.DWORD)]
        class IO(C.Structure):
            _fields_ = [(name, C.c_uint64) for name in
                        ('read_ops', 'write_ops', 'other_ops', 'read', 'write', 'other')]
        class Extended(C.Structure):
            _fields_ = [('basic', Basic), ('io', IO), ('process_memory', C.c_size_t),
                        ('job_memory', C.c_size_t), ('peak_process', C.c_size_t),
                        ('peak_job', C.c_size_t)]
        self.k = C.WinDLL('kernel32', use_last_error=True)
        self.k.CreateJobObjectW.argtypes = [C.c_void_p, W.LPCWSTR]
        self.k.CreateJobObjectW.restype = W.HANDLE
        self.k.SetInformationJobObject.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.DWORD]
        self.k.AssignProcessToJobObject.argtypes = [W.HANDLE, W.HANDLE]
        self.k.TerminateJobObject.argtypes = [W.HANDLE, W.UINT]
        self.k.CloseHandle.argtypes = [W.HANDLE]
        self.handle = self.k.CreateJobObjectW(None, None)
        limits = Extended()
        limits.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not self.handle:
            raise C.WinError(C.get_last_error())
        if not self.k.SetInformationJobObject(self.handle, 9, C.byref(limits), C.sizeof(limits)):
            self.close()
            raise C.WinError(C.get_last_error())

    def assign(self, process):
        if not self.k.AssignProcessToJobObject(self.handle, W.HANDLE(int(process._handle))):
            raise C.WinError(C.get_last_error())

    def close(self):
        if self.handle:
            self.k.TerminateJobObject(self.handle, 130)
            self.k.CloseHandle(self.handle)
            self.handle = None


def run_probe(files, directory, timeout):
    """Gate child until containment established; EOF before GO means no replay."""
    job = Job()
    process = None
    env = os.environ.copy()
    for key in list(env):
        if key.startswith(('RECOMP_', 'THIRDAGE_')):
            env.pop(key)
    env['RECOMP_VP_SHADOW_RING_OUTPUT'] = str(directory / 'rings.bin')
    env['RECOMP_VP_SHADOW_LOW_OUTPUT'] = str(directory / 'low-after.bin')
    command = [str(HARNESS), str(files['pram']), 'gp', PROFILE,
               str(files['low']), str(files['rings']), str(files['vp'])]
    try:
        with (directory / 'trace.log').open('xb') as trace:
            process = subprocess.Popen([sys.executable, str(Path(__file__).resolve()),
                                        '_child', *command], stdin=subprocess.PIPE,
                                       stdout=trace, stderr=subprocess.STDOUT, cwd=ROOT, env=env)
            job.assign(process)
            process.stdin.write(b'G')
            process.stdin.close()
            try:
                return process.wait(timeout=timeout), False
            except subprocess.TimeoutExpired:
                return None, True
    finally:
        job.close()
        if process:
            if process.stdin and not process.stdin.closed:
                process.stdin.close()
            process.wait(timeout=10)


def parse_trace(trace, code, timeout):
    result = {'exit_code': code, 'timed_out': timeout,
              'natural_command_captured': None, 'gp_consumed_command': None,
              'effects_consumed': None, 'original_x4_clear': None,
              'cpu_visible_writeback': None, 'hardware_validated': False}
    summary = re.search(r'VP-SUMMARY published=(\d+) instruction_reads=(\d+) DMA_reads=(\d+) nonzero_reads=(\d+)', trace)
    if summary:
        for key, value in zip(('published', 'direct_mix_instruction_reads', 'dma_mix_reads',
                               'nonzero_mix_reads'), summary.groups()):
            result[key] = int(value)
    stop = re.search(r'gp offline: instructions=(\d+) cycles=(\d+) pc=([0-9A-F]+).*fault=(\d+) reason=(.*)', trace)
    if stop:
        result.update(instructions=int(stop[1]), modeled_cycles=int(stop[2]),
                      stop_pc=stop[3], interpreter_fault=bool(int(stop[4])), fault_reason=stop[5])
    control = re.search(r'TIMELINE FAILED node=([0-9A-F]+) descriptor=([0-9A-F ]+) ;', trace)
    if control:
        words = control[2].split()
        result.update(stop_reason='unsupported_or_failed_DMA', descriptor_node=control[1],
                      descriptor=words, stop_control=words[1] if len(words) > 1 else None)
    else:
        result['stop_reason'] = ('timeout' if timeout else 'interpreter_fault' if
                                 result.get('interpreter_fault') else 'unclassified_stop')
    hash_match = re.search(r'frozen-rings-FNV1a32=([0-9A-F]+)', trace)
    if hash_match:
        result['ring_fnv1a32'] = hash_match[1]
    for pattern,key in [(r'COMMAND-SUMMARY instruction_operand_reads=(\d+)', 'direct_command_operand_reads'),
                        (r'EFFECTS-SUMMARY instruction_XRAM_reads=(\d+)', 'effects_xram_operand_reads')]:
        match=re.search(pattern,trace)
        if match: result[key]=int(match[1])
    result['profile_success'] = False  # A stop is never DSP completion.
    registers=re.search(r'STOP-REGISTERS((?: [0-9A-F]{6}){64})',trace)
    if registers: result['stop_registers']=registers[1].split()
    command_block=re.search(r'STOP-COMMAND-X0\.\.5((?: [0-9A-F]{6}){6})',trace)
    if command_block: result['stop_command_block']=command_block[1].split()
    return result


def process_item(path, timeout=30):
    data, files = load_item(path)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    directory = private(OUTPUT / f"{data['capture_id']}-{time.time_ns()}")
    directory.mkdir()
    code, timed_out = run_probe(files, directory, timeout)
    trace = (directory / 'trace.log').read_text(encoding='utf-8', errors='replace')
    result = parse_trace(trace, code, timed_out)
    bundle = data.get('command_bundle')
    if bundle:
        command = bundle['command']
        result['natural_command_captured'] = bool(command)
        result['command_capture_metadata'] = bundle
        result['gp_consumed_command'] = bool(re.search(
            rf'COMMAND-READ pc=000060 X=000004 value={command:06X} instruction=1', trace))
        result['command_branch_observed'] = bool(re.search(r'COMMAND-PATH next_pc=0000(?:68|84)', trace))
        result['original_x4_clear'] = bool(re.search(
            rf'COMMAND-STATE next_pc=000099 instructions=\d+ X4=000000 previous={command:06X}', trace))
        result['reverse_59e2_completed_in_shadow'] = bool(re.search(
            r'DMA-DONE .*node=0018 control=0059E2 .*shadow_backing_command=000000', trace))
        if (directory / 'low-after.bin').exists():
            after=(directory / 'low-after.bin').read_bytes()
            result['shadow_shared_command_after'] = struct.unpack_from('<I',after,0x810)[0]
            result['shadow_backing_clear'] = bool(command and result['shadow_shared_command_after']==0)
            result['low_after_sha256'] = digest(directory / 'low-after.bin')
        result['cpu_visible_writeback'] = False  # Replay modifies a private clone, never live CPU RAM.
        result['effects_program_dma_completed'] = bool(re.search(r'DMA-DONE .*node=0012 control=0059E0 ',trace))
        result['effects_entry_reached'] = 'COMMAND-PATH next_pc=000171 ' in trace
        low=files['low'].read_bytes()
        h=struct.unpack_from('<6I',low,0x800)
        destination=0x80+h[0]
        correlations=[]
        for pc,address,value in re.findall(r'EFFECTS-READ pc=([0-9A-F]+) X=([0-9A-F]+) value=([0-9A-F]+)',trace):
            address_number=int(address,16)
            offset=h[2]+(address_number-destination)*4
            if destination<=address_number<destination+h[3] and 0<=offset<=len(low)-4:
                original=struct.unpack_from('<I',low,offset)[0]&0xffffff
                correlations.append({'pc':pc,'x_address':address,'value':value,
                                     'captured_scratch_offset':f'{offset:06X}',
                                     'initial_captured_word':f'{original:06X}',
                                     'matches_initial_word':original==int(value,16)})
        result['effects_read_correlations']=correlations
        result['effects_consumed']=bool(result['effects_entry_reached'] and
            re.search(r'DMA-DONE .*node=000C control=0059E0 ',trace) and
            any(item['matches_initial_word'] and int(item['value'],16)!=0 for item in correlations))
    result.update(schema=1, capture_id=data['capture_id'], recorded_utc=datetime.now(timezone.utc).isoformat(),platform='Xbox', project='ThirdAge',
                  subsystem='MCPX APU / DSP', profile=PROFILE,
                  assumptions_M=ASSUMPTIONS, input_manifest=data,
                  worker_sha256=digest(__file__), harness_sha256=digest(HARNESS),
                  trace_sha256=digest(directory / 'trace.log'),
                  provenance={'observations': 'I', 'models': 'M',
                              'hardware_semantics': 'U', 'command_consumption': 'I' if bundle else 'U'},
                  validation_limits=['offline only', 'no listening/A-V/full-game/hardware validation'])
    if (directory / 'rings.bin').exists():
        result['ring_sha256'] = digest(directory / 'rings.bin')
    # Rehash inputs after execution: mutation is a failure, never silently accepted.
    result['inputs_unchanged'] = all(digest(files[n]) == data['inputs'][n]['sha256'].lower() for n in files)
    comparisons=[]
    for prior_path in sorted(OUTPUT.glob(data['capture_id']+'-*/result.json')):
        prior=json.loads(prior_path.read_text(encoding='utf-8'))
        if prior.get('harness_sha256')==result['harness_sha256'] and prior.get('input_manifest')==data:
            fields=('trace_sha256','ring_sha256','low_after_sha256','stop_pc','stop_control')
            comparisons.append({'prior_result':str(prior_path),
                'equal':{key:prior.get(key)==result.get(key) for key in fields}})
    result['equivalent_replay_comparisons']=comparisons
    (directory / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    sections = {
        'Capture': f"Identity: {data['capture_id']}. Inputs and SHA256 identities in result.json.",
        'Coherence': data.get('coherence', 'U: unspecified; not assumed coherent'),
        'Configuration': 'M: ' + '; '.join(ASSUMPTIONS),
        'Execution': f"I: {result.get('instructions')} instructions; PC {result.get('stop_pc')}.",
        'Reads': f"I: DMA mix reads {result.get('dma_mix_reads')}; direct mix operands {result.get('direct_mix_instruction_reads')}; command operands {result.get('direct_command_operand_reads')}; effects X-RAM reads {result.get('effects_xram_operand_reads')}. Correlations in JSON; matching initial words do not prove audio arithmetic.",
        'Writes': f"I: ring SHA256 {result.get('ring_sha256')}. Not evidence of effects arithmetic.",
        'Command Behavior': f"I: captured={result['natural_command_captured']}; original command operand consumed={result['gp_consumed_command']}; branch={result.get('command_branch_observed')}; nonzero effects parameter consumption={result['effects_consumed']}.",
        'ACK Behavior': f"I: local original clear={result['original_x4_clear']}; shadow reverse DMA={result.get('reverse_59e2_completed_in_shadow')}; live CPU completion NOT established.",
        'Stop Condition': f"I: {result['stop_reason']}; control {result.get('stop_control')}; no model expansion.",
        'Provenance': 'I implementation/replay; M assumptions; U hardware and unobserved edges. No platform promotion.',
        'Comparison': 'I: equivalent prior replay checks: '+json.dumps(comparisons),
        'Conclusion': 'Offline replay recorded; stop is not command completion.',
        'Non-Conclusions': 'No hardware fidelity, live DSP playback, correct audio effects arithmetic, live CPU ACK, EP integration or synchronization proof.',
        'Recommended Next Edge': ('Owned effects backing at the captured request; no profile expansion or implementation authority.'
                                  if bundle else 'Natural command/effects backing capture; no automatic implementation.')}
    (directory / 'report.md').write_text('# DSP research replay\n\n' + '\n\n'.join(
        f'## {heading}\n\n{text}' for heading, text in sections.items()) + '\n', encoding='utf-8')
    return directory, result


def main():
    if len(sys.argv) > 1 and sys.argv[1] == '_child':
        if sys.stdin.buffer.read(1) != b'G':
            return 130
        # Only parent constructs this fixed command. No shell, detached process or retry.
        return subprocess.call(sys.argv[2:], shell=False)
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument('--one', type=Path)
    modes.add_argument('--queue', action='store_true', help='Process current pending snapshot, then exit')
    modes.add_argument('--inspect-effects', type=Path, help='Bounded saved-bundle backing inspection; no replay/service')
    parser.add_argument('--seconds', type=int, default=30, choices=range(1, 61), metavar='1..60')
    args = parser.parse_args()
    if args.inspect_effects:
        from effects_backing import inspect
        OUTPUT.mkdir(parents=True,exist_ok=True)
        print(inspect(args.inspect_effects,ROOT,OUTPUT,digest))
        return 0
    if args.one:
        directory, result = process_item(args.one, args.seconds)
        print(directory)
        return 1 if result['timed_out'] or not result['inputs_unchanged'] else 0
    queue = private(OUTPUT / 'queue')
    for state in ('pending', 'completed', 'failed'):
        (queue / state).mkdir(parents=True, exist_ok=True)
    pending = sorted((queue / 'pending').glob('*.json'))
    print(f'{len(pending)} pending research items found. One bounded pass; no watch/restart.')
    failures = 0
    for item in pending:
        try:
            directory, result = process_item(item, args.seconds)
            if result['timed_out'] or not result['inputs_unchanged']:
                raise RuntimeError(f'Replay failed; evidence: {directory}')
            target = private(queue / 'completed' / item.name)
        except (OSError, ValueError, KeyError, RuntimeError) as error:
            failures += 1
            print(f'{item.name}: {error}', file=sys.stderr)
            target = private(queue / 'failed' / item.name)
        if target.exists():
            print(f'Preserving existing queue result: {target}; pending item retained', file=sys.stderr)
            failures += 1
        else:
            item.rename(target)
    return bool(failures)


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        raise SystemExit(130)
