"""GPL-2.0-or-later. Explicit capture normalization; no game or probe launch."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import worker


def prepare(identity, vp, bundle=None):
    import re
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,80}', identity):
        raise ValueError('Invalid capture identity')
    folder = worker.private(worker.OUTPUT / 'captures' / identity)
    folder.mkdir(parents=True, exist_ok=False)
    analysis = worker.ROOT / 'dump/analysis'
    meta = None
    if bundle:
        bundle = Path(bundle).resolve()
        if not bundle.is_relative_to(analysis):
            raise ValueError('Bundle must be a private analysis artifact')
        raw = bundle.read_bytes()
        if len(raw) != 37080:
            raise ValueError('Invalid command bundle length')
        h = struct.unpack_from('<32I', raw)
        if h[:2] != (0x31424344, 1):
            raise ValueError('Unsupported command bundle')
        parts = {'pram': raw[128:8320], 'low': raw[8320:24704], 'rings': raw[24704:36992]}
        if struct.unpack_from('<I', parts['low'], 0x810)[0] != h[8]:
            raise ValueError('Header/command block inconsistent')
        files = {}
        for name, data in parts.items():
            files[name] = folder / (name + '.bin')
            files[name].write_bytes(data)
        meta = {'path': str(bundle), 'sha256': worker.digest(bundle),
                'command': h[5], 'cpu_address': h[4], 'scratch_command': h[8],
                'same_pointer': bool(h[9]), 'double_read_stable': bool(h[10]),
                'frame_divider': h[2], 'subframe': h[3], 'table': h[6], 'max_sge': h[7],
                'physical_command': h[11], 'provenance': 'I: pre-compatibility-ACK overlay capture; not hardware'}
        coherence = ('PRAM, low scratch, rings and SG table from one pre-ACK observation; '
                     'CPU/APU pointer identity and double-read stability recorded, not global atomicity. '
                     'VP is explicitly historical/cross-session; not a coherent audio/control frame.')
    else:
        files = {'pram': analysis / 'dsp-original-program-capture-gp.bin',
                 'low': analysis / 'dsp-ring-owned-20261012-scratch-03.bin',
                 'rings': analysis / 'dsp-ring-owned-20261012-rings-03.bin'}
        coherence = 'Historical VP plus older frozen low/rings; explicitly noncoherent across sessions.'
    files['vp'] = Path(vp).resolve()
    data = {'schema': 1, 'capture_id': identity, 'profile': worker.PROFILE,
            'harness_sha256': worker.digest(worker.HARNESS), 'coherence': coherence,
            'command_bundle': meta,
            'inputs': {name: {'path': str(path.resolve()), 'sha256': worker.digest(path)} for name, path in files.items()},
            'source_revision': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=worker.ROOT, text=True).strip(),
            'worktree_state': subprocess.check_output(['git', 'status', '--short'], cwd=worker.ROOT, text=True),
            'source_hashes': {str(path.relative_to(worker.ROOT)): worker.digest(path) for path in
                [Path(__file__), Path(worker.__file__), Path(__file__).with_name('command_capture.h'),
                 worker.ROOT / 'vendor/xboxrecomp/tests/dsp_interpreter/program_probe.c']},
            'binary_source_relationship': 'Not asserted; hashes/revision identify observed artifacts only',
            'runtime_capture_flags': 'See owning capture log/session record; historical unknown flags not reconstructed'}
    manifest = folder / 'manifest.json'
    manifest.write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--id', required=True)
    parser.add_argument('--vp', type=Path, required=True)
    parser.add_argument('--bundle', type=Path)
    args = parser.parse_args()
    print(prepare(args.id, args.vp, args.bundle))
