"""Measure private captured 48kHz stereo s16le PCM; never plays audio."""
import argparse
import hashlib
import json
from pathlib import Path
import numpy as np

RATE=48000

def measure(samples):
    mono=samples[:,0].astype(np.float64)/32768
    power=np.abs(np.fft.rfft(mono*np.hanning(len(mono))))**2
    total=max(float(power.sum()),1e-30)
    peak=int(np.argmax(power[1:])+1)
    frequencies=np.fft.rfftfreq(len(mono),1/RATE)
    return {'rms_left':float(np.sqrt(np.mean(mono*mono))),
            'clipped_fraction_left':float(np.mean(np.abs(mono)>=32767/32768)),
            'dominant_hz_left':float(frequencies[peak]),
            'power_above_15khz_left':float(power[frequencies>=15000].sum()/total),
            'exact_stereo_lag32_fraction':float(np.mean(np.all(samples[32:]==samples[:-32],axis=1)))}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input');parser.add_argument('--output',required=True)
    args=parser.parse_args()
    private=(Path(__file__).resolve().parents[1]/'dump/analysis').resolve()
    source=Path(args.input).resolve();out=Path(args.output).resolve()
    if not source.is_relative_to(private) or not out.is_relative_to(private):
        raise ValueError('Inputs/output must remain in private project analysis')
    if out.exists(): raise FileExistsError(out)
    if source.stat().st_size%4: raise ValueError('Incomplete stereo sample frame')
    raw=source.read_bytes()
    samples=np.frombuffer(raw,dtype='<i2').reshape(-1,2)
    result={'method':'Numerical observation of successfully submitted pre-master PCM; not hardware or listening validation',
            'input_sha256':hashlib.sha256(raw).hexdigest(),'rate':RATE,
            'channels':2,'format':'s16le','seconds':len(samples)/RATE,'windows':[]}
    for sec in range(len(samples)//RATE):
        result['windows'].append({'second':sec,**measure(samples[sec*RATE:(sec+1)*RATE])})
    out.write_text(json.dumps(result,indent=2))
    print(json.dumps({'seconds':result['seconds'],'highband_windows':[w for w in result['windows'] if w['power_above_15khz_left']>.25]}))

if __name__=='__main__': main()
