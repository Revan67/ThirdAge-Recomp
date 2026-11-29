"""Observe discovery-pass provenance; no runtime execution or production changes.

Writes private derived evidence under a new ignored analysis directory. A data
word equal to an instruction address is reported as a candidate, not proof that
the original software uses it as a code pointer.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'vendor/xboxrecomp'))
from tools.disasm.disasm import Disassembler
from tools.disasm.functions import FunctionDetector
from tools.disasm import config

TARGETS = {0x22ABF, 0x20020, 0x20022, 0x20024, 0x20025, 0x10E99A, 0x241988}


def experiment_excludes_resource(section, data):
    """Narrow counterfactual predicate, not a general code/data classifier."""
    return (section.name in ('$$XTIMAGE', '$$XSIMAGE')
            and bool(data) and data.startswith(b'XPR0'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True)
    parser.add_argument('--experiment-exclude-xpr', action='store_true',
                        help='Counterfactual: do not scan named XPR0 image resources for code pointers')
    args = parser.parse_args()
    output = Path(args.output).resolve()
    analysis = (ROOT / 'dump/analysis').resolve()
    if not output.is_relative_to(analysis) or output == analysis or output.exists():
        raise ValueError('Use a new directory strictly below project dump/analysis')
    output.mkdir(parents=True)
    xbe = ROOT / 'dump/game_files/default.xbe'
    identity = hashlib.sha256(xbe.read_bytes()).hexdigest()
    if identity != 'a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d':
        raise ValueError('Unexpected input XBE identity')
    config.configure_from_xbe(str(xbe))
    changes = []
    originals = {}
    excluded = []
    methods = ['_pass_known_addresses', '_pass_prologues', '_pass_cc_boundaries',
               '_pass_call_targets', '_pass_indirect_call_slots',
               '_pass_tail_jump_targets', '_pass_cond_branch_orphans',
               '_pass_imm_ref_targets', '_pass_gap_prologues',
               '_pass_data_ptr_targets', '_pass_seed_aliases']

    def snapshot(detector):
        return {str(t): {'candidate': detector._candidates.get(t),
                         'alias_end': detector._alias_entries.get(t)}
                for t in sorted(TARGETS)}

    def observe(name, original):
        def wrapped(detector, *a, **kw):
            before = snapshot(detector)
            read_section = detector.image.get_section_data
            def experiment_data(section):
                data = read_section(section)
                if experiment_excludes_resource(section, data):
                    if section.name not in excluded:
                        excluded.append(section.name)
                    return None
                return data
            if args.experiment_exclude_xpr and name == '_pass_data_ptr_targets':
                detector.image.get_section_data = experiment_data
            try:
                result = original(detector, *a, **kw)
            finally:
                detector.image.get_section_data = read_section
            after = snapshot(detector)
            for target in sorted(TARGETS):
                key = str(target)
                if before[key] != after[key]:
                    changes.append({'target': hex(target), 'pass': name,
                                    'before': before[key], 'after': after[key]})
            return result
        return wrapped

    start = time.monotonic()
    try:
        for name in methods:
            originals[name] = getattr(FunctionDetector, name)
            setattr(FunctionDetector, name, observe(name, originals[name]))
        seeds = json.loads((ROOT / 'config/seed_functions.json').read_text())
        run = Disassembler(str(xbe), analysis_json=str(ROOT/'dump/third_age_analysis.json'),
                           output_dir=str(output/'disasm'), force=True,
                           seed_functions=sorted(int(s['start'],16) for s in seeds))
        if not run.run():
            raise RuntimeError('Discovery failed')
        # Match the data-pointer pass's input scan; do not call each word a pointer.
        code_names = {s.name for s in run.image.get_code_sections()}
        words = []
        for section in run.image.sections:
            if section.name in code_names:
                continue
            data = run.image.get_section_data(section)
            if not data:
                continue
            for offset in range(0, len(data)-3, 4):
                value = int.from_bytes(data[offset:offset+4], 'little')
                if value in TARGETS:
                    words.append({'section': section.name,
                                  'source_va': hex(section.virtual_addr+offset),
                                  'value': hex(value)})
        report = {'method': 'Observer wrappers around unchanged discovery passes; '
                  'candidate provenance, not runtime reachability or function validity',
                  'xbe_sha256': identity,
                  'script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                  'detector_sha256': hashlib.sha256((ROOT/'vendor/xboxrecomp/tools/disasm/functions.py').read_bytes()).hexdigest(),
                  'changes': changes, 'matching_data_words': words,
                  'experimental_exclusion': args.experiment_exclude_xpr,
                  'excluded_resource_sections': excluded,
                  'seconds': time.monotonic()-start}
        (output/'lineage.json').write_text(json.dumps(report, indent=2, default=str))
        print(json.dumps({'changes': changes, 'matching_data_word_count':len(words)}, default=str))
    finally:
        for name, original in originals.items():
            setattr(FunctionDetector, name, original)


if __name__ == '__main__':
    main()
