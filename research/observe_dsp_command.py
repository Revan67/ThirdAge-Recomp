"""Bounded attach-only observer. No process launch, guest writes or ACKs."""
import argparse
import ctypes as C
from ctypes import wintypes as W
import json
import hashlib
from pathlib import Path
import struct
import time


def resolve_owned(records, physical, length):
    """Resolve only a unique original allocation span; never mask a PA."""
    if length <= 0 or physical < 0 or physical + length > 0x100000000:
        raise ValueError('invalid physical extent')
    matches = [(va + physical - base, i) for i, (va, base, size, status)
               in enumerate(records) if va and size and base <= physical
               and physical + length <= base + size]
    if len(matches) != 1:
        raise ValueError('missing or ambiguous allocation ownership')
    return matches[0]


def scratch_segments(records, entries, offset, length):
    if offset < 0 or length < 0 or offset % 4 or length % 4 or length > 65536:
        raise ValueError('invalid or excessive scratch extent')
    while length:
        page, within = divmod(offset, 4096)
        if page * 2 + 1 >= len(entries) or entries[page * 2 + 1] != 0:
            raise ValueError('missing SGE or unsupported second descriptor word')
        base = entries[page * 2]
        if not base or base % 4096:
            raise ValueError('uninitialized or unaligned SGE')
        take = min(length, 4096-within)
        physical = base + within
        va, owner_index = resolve_owned(records, physical, take)
        yield {'sge_index': page, 'sge_words': entries[page * 2:page * 2 + 2],
               'scratch_offset': offset, 'bytes': take,
               'physical': physical, 'virtual': va, 'owner_index': owner_index}
        offset += take
        length -= take


def read_scratch(read_words, records, entries, offset, length):
    result = bytearray()
    for segment in scratch_segments(records, entries, offset, length):
        count = segment['bytes'] // 4
        result.extend(struct.pack('<' + 'I' * count,
                                  *read_words(segment['virtual'], count)))
    return bytes(result)


def requested_spans(header, command=3, *, later_update=False):
    if command == 2:
        if later_update:
            offset, program_words, source, count, opcode, reserved = header
            if (opcode != 2 or reserved or program_words != 0x4e0 or
                    not 0 < count <= 0xf80 or offset + count > 0xf80 or
                    source % 4 or not 0x818 <= source < source + count * 4 <= 0xc000):
                raise ValueError('later update outside the bounded command scratch profile')
        elif tuple(header) != (0x32, 0x4e0, 0x1c60, 0x84, 2, 0):
            raise ValueError('unexpected relocated command-2 header')
        return [('update', header[2], header[3] * 4)]
    if len(header) != 6 or header[4] != 3:
        raise ValueError('capture requires original command3')
    if not 0 < header[1] <= 0x800-0x171 or not 0 < header[3] <= 0x4000:
        raise ValueError('program/resource count outside bounded capture profile')
    if header[2] % 4 or header[2] + header[3]*4 > 0x100000000:
        raise ValueError('invalid resource scratch extent')
    return [('program', 0x818, header[1]*4),
            ('resource', header[2], header[3]*4)]


def read_effect_pool(words, entries, header, first_sge, *, full=False):
    """Observe pool bytes only after corroborating every requested page."""
    if header not in ((0, 0x4e0, 0x1b98, 0x678, 3, 0),
                      (0x32, 0x4e0, 0x1c60, 0x84, 2, 0)):
        raise ValueError('effects capture requires the identified New Game command')

    # C3D55 -> 21D102 -> 21C751 -> 21C633 -> 21E747.
    interface, = words(0x3023d8, 1)
    def pointer(value):
        if not 0x10000 <= value <= 0xffffffd8 or value % 4:
            raise ValueError('invalid effects object pointer')
        return value

    audio, = words(pointer(interface) + 4, 1)
    dsp, = words(pointer(audio) + 0x14, 1)
    scratch, = words(pointer(dsp) + 8, 1)
    state = words(pointer(scratch), 8)
    total, reserved, mode, _, base_record, pool, _, size = state
    base_va, base_pa = words(pointer(base_record), 2)
    if mode != 1 or base_record != 0x225428 or not base_va or base_pa != first_sge:
        raise ValueError('scratch object does not match the active GP table')
    if not 0 < reserved <= total or not 0x1000 <= size <= 0x5d000 or size % 0x1000:
        raise ValueError('invalid effects pool extent')
    first_page = total - reserved
    logical, length = (first_page * 0x1000, size) if full else (0x11b20, 64)
    page, within = divmod(logical, 0x1000)
    offset = (page - first_page) * 0x1000
    if offset < 0 or offset + within + length > size or pointer(pool) + size > 0x100000000:
        raise ValueError('candidate outside the active effects pool')
    for index in range(page, (logical + length - 1) // 0x1000 + 1):
        page_va = pool + (index - first_page) * 0x1000
        # Match the pinned recomp's MmGetPhysicalAddress translation.
        pa = page_va - 0x80000000 if 0x80000000 <= page_va < 0x84000000 else page_va
        observed = tuple(entries[2*index:2*index+2])
        if index >= total or observed != (pa, 0):
            raise ValueError(f'pool mapping mismatch: index={index}, page_va={page_va:#x}, '
                             f'expected_pa={pa:#x}, observed_sge={observed}')
    va = pool + offset
    metadata = (interface, audio, dsp, scratch, state, base_va, base_pa, va)
    return metadata, struct.pack(f'<{length//4}I', *words(va + within, length//4))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--pid', type=int, required=True)
    ap.add_argument('--bias', type=lambda x: int(x, 0), required=True,
                    help='exact memory offset from this process startup log')
    ap.add_argument('--seconds', type=int, default=60, choices=range(1, 121))
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--capture-relocated', action='store_true',
                    help='one private command3 header/program/resource snapshot; not live PRAM')
    ap.add_argument('--capture-update', action='store_true',
                    help='one private relocated command-2 header and parameter payload')
    ap.add_argument('--later-update', action='store_true',
                    help='allow a bounded later update shape for read-only observation')
    ap.add_argument('--capture-effects-pool', action='store_true',
                    help='also observe the first circular candidate span, with pool and SGE validation')
    ap.add_argument('--full-effects-pool', action='store_true',
                    help='extend the pool capture to every owned page of the New Game effects pool')
    args = ap.parse_args()
    if args.capture_update and args.capture_relocated:
        ap.error('select one capture type')
    if args.later_update and (not args.capture_update or args.capture_effects_pool):
        ap.error('--later-update requires --capture-update alone')
    capture_command = 2 if args.capture_update else 3 if args.capture_relocated else None
    if args.full_effects_pool and not args.capture_effects_pool:
        ap.error('--full-effects-pool requires --capture-effects-pool')
    if args.capture_effects_pool and capture_command is None:
        ap.error('--capture-effects-pool requires a command capture')
    root = Path(__file__).resolve().parents[1]
    dest = args.output.resolve()
    if not dest.is_relative_to((root / 'dump/analysis').resolve()):
        ap.error('output must be under private dump/analysis')
    # Reserve output before attaching. Never overwrite historical evidence.
    with dest.open('x', encoding='utf-8') as out:
        k = C.WinDLL('kernel32', use_last_error=True)
        k.OpenProcess.argtypes = [W.DWORD, W.BOOL, W.DWORD]
        k.OpenProcess.restype = W.HANDLE
        k.CloseHandle.argtypes = [W.HANDLE]
        k.ReadProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p,
                                       C.c_size_t, C.POINTER(C.c_size_t)]
        k.QueryFullProcessImageNameW.argtypes = [W.HANDLE, W.DWORD,
                                              W.LPWSTR, C.POINTER(W.DWORD)]
        h = k.OpenProcess(0x1010, False, args.pid)  # QUERY_LIMITED + VM_READ
        if not h:
            raise C.WinError(C.get_last_error())
        try:
            name = C.create_unicode_buffer(32768); size = W.DWORD(len(name))
            if not k.QueryFullProcessImageNameW(h, 0, name, C.byref(size)):
                raise C.WinError(C.get_last_error())
            expected = (root / 'build-gameplay/Release/third_age_recomp.exe').resolve()
            if Path(name.value).resolve() != expected:
                raise ValueError('refusing process outside the diagnostic executable path')

            def words(va, count):
                data = C.create_string_buffer(count * 4); got = C.c_size_t()
                if not k.ReadProcessMemory(h, args.bias + va, data, len(data),
                                           C.byref(got)) or got.value != len(data):
                    raise C.WinError(C.get_last_error())
                return struct.unpack('<' + 'I' * count, data.raw)

            def emit(item):
                out.write(json.dumps(item) + '\n'); out.flush()

            emit({'method': 'read-only non-atomic samples; no launch/write/ACK',
                  'pid': args.pid, 'image': name.value, 'bias': args.bias,
                  'seconds': args.seconds, 'record_base': '0x225368',
                  'limits': 'stable double reads are not a lease or execution-PC proof'})
            start = time.monotonic(); previous = None; captured = False
            while time.monotonic() - start < args.seconds:
                event = {}
                try:
                    raw = words(0x225368, 64)
                    records = [raw[i:i+4] for i in range(0, 64, 4)]
                    table_va, table_pa, table_size, status = records[13]
                    if not table_va or not 8 <= table_size <= 0x10000:
                        raise ValueError('GP table record not initialized or invalid')
                    entry = words(table_va, 2)
                    command_pa = entry[0] + 0x810
                    command_va, owner = resolve_owned(records, command_pa, 4)
                    command = words(command_va, 1)[0]
                    observed_slots = {hex(va): words(va, 1)[0]
                                      for va in (0x804D0810, 0x81708810)}
                    after = words(0x225368, 64)
                    event = {'gp_table_record': records[13], 'first_sge': entry,
                             'resolved_command_pa': command_pa,
                             'resolved_command_va': command_va,
                             'payload_owner_index': owner,
                             'payload_owner': records[owner], 'command': command,
                             'observed_slots': observed_slots,
                             'metadata_equal': after == raw and words(table_va, 2) == entry,
                             'command_equal': words(command_va, 1)[0] == command}
                    if not captured and command == capture_command and command_va != 0x804D0810:
                        # One attempt only: retain races/errors, never retry to select success.
                        captured = True
                        if table_size % 8:
                            raise ValueError('unaligned GP table size')
                        entries = words(table_va, table_size//4)
                        header_bytes = read_scratch(words, records, entries, 0x800, 24)
                        header = struct.unpack('<6I', header_bytes)
                        blobs = [('header', 0x800, header_bytes)]
                        for tag, offset, length in requested_spans(header, capture_command, later_update=args.later_update):
                            if args.later_update and any(
                                segment['owner_index'] != owner
                                for segment in scratch_segments(records, entries, offset, length)
                            ):
                                raise ValueError('later update payload crosses its command owner')
                            blobs.append((tag, offset, read_scratch(words, records, entries, offset, length)))
                        if capture_command == 2 and args.full_effects_pool:
                            feedback = list(scratch_segments(records, entries, 0xb000, 0xa00))
                            if len(feedback) != 1 or feedback[0]['owner_index'] != 11:
                                raise ValueError('feedback span is not owned by record 11')
                            ring_segments = list(scratch_segments(records, entries, 0x8000, 0x3000))
                            if len(ring_segments) != 3 or any(
                                segment['owner_index'] != 14 for segment in ring_segments
                            ):
                                raise ValueError('ring spans are not owned by record 14')
                            blobs.extend([
                                ('rings', 0x8000, read_scratch(words, records, entries, 0x8000, 0x3000)),
                                ('feedback', 0xb000, read_scratch(words, records, entries, 0xb000, 0xa00)),
                            ])
                        pool_result = None
                        if args.capture_effects_pool:
                            try:
                                pool_metadata, pool_bytes = read_effect_pool(
                                    words, entries, header, entry[0], full=args.full_effects_pool)
                                pool_equal = read_effect_pool(
                                    words, entries, header, entry[0], full=args.full_effects_pool
                                ) == (pool_metadata, pool_bytes)
                                if not pool_equal:
                                    raise ValueError('pool metadata or bytes changed between reads')
                                pool_result = {'metadata': pool_metadata, 'stable': True}
                            except (OSError, ValueError) as exc:
                                pool_result = {'error': str(exc)}
                        descriptor_map = {tag: list(scratch_segments(records, entries, off, len(data)))
                                          for tag, off, data in blobs}
                        payload_equal = all(read_scratch(words, records, entries, off, len(data)) == data
                                            for tag, off, data in blobs)
                        metadata_equal = (words(table_va, table_size//4) == entries
                                          and words(0x225368, 64) == raw)
                        if pool_result and pool_result.get('stable') and metadata_equal and payload_equal:
                            if args.full_effects_pool:
                                total, reserved, *_ = pool_metadata[4]
                                blobs.append(('effects-pool', (total - reserved) * 0x1000, pool_bytes))
                            else:
                                blobs.append(('effects-pool-candidate', 0x11b20, pool_bytes))
                        artifacts = []
                        for tag, off, data in blobs:
                            path = Path(str(dest)+'.'+tag+'.bin')
                            with path.open('xb') as stream:
                                stream.write(data)
                            artifacts.append({'tag': tag, 'scratch_offset': off, 'bytes': len(data),
                                              'path': str(path), 'sha256': hashlib.sha256(data).hexdigest()})
                        emit({'capture': True, 'seconds': time.monotonic()-start,
                              'header': header, 'records': records, 'entries': entries,
                              'load_segments': descriptor_map,
                              'metadata_equal': metadata_equal, 'payload_equal': payload_equal,
                              'effects_pool_candidate': pool_result,
                              'artifacts': artifacts,
                              'limits': 'non-atomic; scratch program source is NOT live PRAM; no replay equivalence claim'})
                except (OSError, ValueError) as exc:
                    event = {'error': str(exc)}
                signature = json.dumps(event, sort_keys=True)
                if signature != previous:
                    emit({'seconds': round(time.monotonic()-start, 3), **event})
                    previous = signature
                time.sleep(0.1)  # observer sampling interval, not guest pacing
            emit({'finished': True, 'seconds': time.monotonic()-start})
        finally:
            k.CloseHandle(h)


if __name__ == '__main__':
    main()
