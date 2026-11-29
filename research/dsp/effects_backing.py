"""GPL-2.0-or-later. Saved-evidence inspection only; no DMA service/models."""
import json
from pathlib import Path
import struct
import time


def inspect(bundle, root, output, digest):
    bundle=Path(bundle).resolve()
    if not bundle.is_relative_to((root/'dump/analysis').resolve()):
        raise ValueError('Bundle must remain a private analysis artifact')
    raw=bundle.read_bytes()
    if len(raw)!=37080:
        raise ValueError('Unsupported capture layout')
    h=struct.unpack_from('<32I',raw)
    if h[:2]!=(0x31424344,1):
        raise ValueError('Unsupported bundle version')
    table=raw[36992:37080]
    candidates=[]
    # Existing experimental descriptor decoder treats 4BD0 as circular:
    # offset=5B20, base=C000, limit=5DBF. This is NOT hardware validation.
    for address,basis in [(0x5b20,'literal descriptor offset, not necessarily effective address'),
                          (0xc000+0x5b20,'effective address IF existing circular interpretation applies')]:
        page,within=divmod(address,4096)
        entry=page*8
        captured=entry+8<=len(table)
        physical=struct.unpack_from('<I',table,entry)[0]+within if captured else None
        candidates.append({'logical':f'{address:06X}','basis':basis,'classification':'I calculation / U hardware interpretation',
            'page_index':page,'sg_entry_address':f'{h[6]+entry:08X}',
            'entry_captured':captured,'candidate_physical':None if physical is None else f'{physical:08X}',
            'payload_captured':False,'coherent_owner_established':False})
    historical=[]
    historical_path=root/'dump/analysis/dsp-ring-owned-20261012.json'
    if historical_path.exists():
        data=json.loads(historical_path.read_text(encoding='utf-8'))
        for index,event in enumerate(data.get('events',[])):
            audit=event.get('scratch_ownership',{})
            pages=audit.get('tables',{}).get('gp',{}).get('page_entries',[])
            for candidate in candidates:
                page=candidate['page_index']
                if page<len(pages):
                    physical=pages[page]+int(candidate['logical'],16)%4096
                    owners=[record for record in audit.get('records',[]) if len(record)==4 and record[0] and
                            record[1]<=physical and physical+64<=record[1]+record[2]]
                    historical.append({'event_index':index,'logical':candidate['logical'],
                        'physical':f'{physical:08X}','allocation_records_covering_64_bytes':owners,
                        'classification':'I historical metadata, NOT same-session coherence or current ownership'})
    result={'schema':1,'project':'ThirdAge','platform':'Xbox','subsystem':'DSP',
        'capture_id':bundle.stem,'bundle_sha256':digest(bundle),'operation':'saved-effects-backing-inspection-v1',
        'candidates':candidates,'historical_metadata':historical,
        'historical_metadata_sha256':digest(historical_path) if historical_path.exists() else None,
        'descriptor':['0001D4','004BD0','000010','0002F8','005B20','00C000','005DBF'],
        'descriptor_basis':'Original-command replay stop recorded in docs/DSP_COMMAND_SIDECAR.md; not recovered from raw capture alone',
        'natural_target_payload_captured':False,'gp_consumed_target':False,
        'new_model_added':False,'control_4BD0':'unsupported; no service',
        'control_49E2':'NO-GO; no service','decision':'PARTIAL GO: request/backing candidates identified; coherent payload missing',
        'provenance':{'observations':'I','original_request':'P via named replay evidence','semantics_and_ownership':'U'},
        'next_edge':'Capture full relevant SG entries and owned payload at the pre-ACK boundary; do not enable DMA profile',
        'limits':['offline metadata inspection only','no target payload or direct target reads',
                  'no hardware/live DSP/listening/sync/full-game validation']}
    directory=output/f'backing-{bundle.stem}-{time.time_ns()}'
    directory.mkdir(parents=True,exist_ok=False)
    (directory/'result.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    rows='\n'.join(f"| {c['logical']} | {c['sg_entry_address']} | {c['entry_captured']} | {c['candidate_physical']} |" for c in candidates)
    (directory/'report.md').write_text('# Saved effects backing inspection\n\n'
        'I: inspection only. 5B20 is an offset in the stopped descriptor, not a proven linear scratch address.\n'
        'I/U: existing circular interpretation would address C000+5B20=11B20; neither interpretation is hardware-validated here.\n\n'
        '| Candidate logical address | SG entry address | Entry captured | Candidate physical |\n'
        '| --- | --- | --- | --- |\n'+rows+'\n\n'
        'Payload at either candidate is absent. Historical allocation records remain explicitly cross-session; '
        'they cannot establish coherent ownership of this command bundle. No DMA replay/service performed.\n\n'
        'PARTIAL GO: identify/capture owned bytes and complete SG entries before reconsidering replay. '
        '4BD0 remains unsupported; 49E2 remains NO-GO. No new models or source modification.\n',encoding='utf-8')
    return directory
