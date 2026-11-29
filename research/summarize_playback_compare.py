"""Read-only summary of private comparison results; no launch or code changes."""
import json
from pathlib import Path
import re

folder = Path(__file__).resolve().parents[1] / 'dump/analysis/matched-playback'
for path in sorted(folder.glob('*.json')):
    run = json.loads(path.read_text(encoding='utf-8'))
    if 'events' not in run:
        continue
    log = run.get('log_events', [])
    queue = []
    voices = []
    audio = []
    for event in log:
        line = event['line']
        values = {k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)(?=\s|$)', line)}
        if '[XA2-QUEUE]' in line:
            queue.append(dict(event, **values))
        elif '[APU-VOICE]' in line:
            voices.append(dict(event, **values))
        elif '[AUDIO]' in line:
            audio.append(dict(event, **values))
    completion = next((e for e in run['events'] if e['count'] == 15 and e['index'] >= 15), None)
    first_nonzero = next((e for e in audio if e.get('guest_peak', 0) > 0), None)
    checkpoints = {str(n): next((e for e in queue if e.get('attempts') == n), None)
                   for n in (50, 400, 1800)}
    print(json.dumps({
        'run': path.stem, 'seconds': run['seconds'], 'menu': completion,
        'terminal': run.get('terminal'), 'error': run.get('error'),
        'launch_ready': run.get('launch_ready_seconds'),
        'first_audio': audio[0] if audio else None,
        'first_nonzero_audio': first_nonzero,
        'voice_active_values': sorted({e['active'] for e in voices if 'active' in e}),
        'audio_samples_values': sorted({e['samples'] for e in audio if 'samples' in e}),
        'failed_audio_samples': sum(e.get('submitted') == 0 for e in audio),
        'queue_checkpoints': checkpoints, 'last_queue': queue[-1] if queue else None,
        'usb_activity': any('[OHCI' in e['line'] for e in log),
        'bootstrap_events': [e for e in log if 'bootstrap loaded' in e['line']],
        'stopped': run.get('stopped_owned_process'),
    }))
