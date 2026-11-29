"""Compare captured requested spans to a historical frozen scratch image.

Read-only inputs. Equality covers named slices only, never whole DSP state.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from observe_dsp_command import requested_spans


def compare(mapping, historical):
    captures = [e for e in map(json.loads, mapping.read_text().splitlines())
                if e.get('capture')]
    if len(captures) != 1:
        raise ValueError('expected exactly one captured command')
    capture = captures[0]
    old = historical.read_bytes()
    expected = [('header', 0x800, 24)] + requested_spans(capture['header'])
    if len(capture['artifacts']) != len(expected):
        raise ValueError('unexpected artifact inventory')
    results = []
    private = Path(__file__).resolve().parents[1] / 'dump/analysis'
    for artifact, (tag, offset, size) in zip(capture['artifacts'], expected):
        path = Path(artifact['path']).resolve()
        if not path.is_relative_to(private.resolve()):
            raise ValueError('artifact outside private analysis')
        data = path.read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        if (artifact['tag'], artifact['scratch_offset'], artifact['bytes']) != (tag, offset, size):
            raise ValueError('artifact extent differs from original request')
        if len(data) != size or digest != artifact['sha256']:
            raise ValueError('artifact identity mismatch')
        if tag == 'header' and struct.unpack('<6I', data) != tuple(capture['header']):
            raise ValueError('header metadata mismatch')
        if offset + size > len(old):
            raise ValueError('historical scratch does not cover requested extent')
        reference = old[offset:offset+size]
        results.append({'tag': tag, 'offset': offset, 'bytes': size, 'sha256': digest,
                        'equal': data == reference,
                        'different_bytes': sum(a != b for a, b in zip(data, reference))})
    return {'classification': 'IMPLEMENTATION / TEST RESULT',
            'mapping_sha256': hashlib.sha256(mapping.read_bytes()).hexdigest(),
            'historical_sha256': hashlib.sha256(old).hexdigest(),
            'metadata_equal': capture['metadata_equal'],
            'payload_double_read_equal': capture['payload_equal'], 'spans': results,
            'limits': 'named source slices only; not PRAM, reset, lifetime, timing or live execution equivalence'}


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('mapping', type=Path)
    p.add_argument('historical', type=Path)
    args = p.parse_args()
    print(json.dumps(compare(args.mapping, args.historical), indent=2))
