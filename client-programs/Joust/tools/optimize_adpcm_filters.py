"""Select low-pass preprocessing by decoded ADPCM error against unchanged audio.

Requires numpy, scipy and ffmpeg. Scores are an engineering heuristic, not a
validated listening test. Existing encoded clips are always eligible to win.
No rate, length, gain, decoder or playback format changes are permitted.
"""
import argparse, hashlib, importlib.util, json, struct, subprocess, wave, zipfile, zlib
from pathlib import Path
import numpy as np
import scipy
from scipy.signal import butter, sosfiltfilt, stft

ROOT = Path(__file__).resolve().parents[1]
RATE = 15180

def load_codec():
    spec = importlib.util.spec_from_file_location('codec', ROOT/'audio/megabomber-reference/adpcm_codec.py')
    codec = importlib.util.module_from_spec(spec); spec.loader.exec_module(codec)
    return codec

def spectrum(pcm):
    x = (np.frombuffer(pcm, dtype=np.uint8).astype(float)-128)/128
    _, _, bins = stft(x, fs=RATE, nperseg=256, noverlap=192, boundary='zeros')
    return x, np.abs(bins)

def compare(reference, decoded):
    """Fixed reference, including removed treble; never score against a filter's output.

    Linear spectral error weights audible energy. A log-spectrum term penalizes
    lost quiet detail, and waveform error penalizes changed transients/phase.
    Silence has a fixed floor; there is no per-candidate level normalization.
    """
    x, a = reference; y, b = spectrum(decoded)
    energy = max(float(np.sum(a*a)), 1e-10)
    spectral = float(np.sum((a-b)**2))/energy
    floor = max(float(a.max())*10**(-50/20), 1e-7)
    log_error = 20*np.log10(np.maximum(b, floor)/np.maximum(a, floor))
    # Reference-active bins only; discarded high-frequency content still counts.
    active = a > floor
    log_db = float(np.sqrt(np.mean(log_error[active]**2))) if active.any() else 0.
    waveform = float(np.sum((x-y)**2))/max(float(np.sum(x*x)), 1e-10)
    loss = .60*spectral + .25*(log_db/30)**2 + .15*waveform
    return dict(loss=loss, grade=100/(1+loss), spectral_nmse=spectral,
                log_spectral_rmse_db=log_db, waveform_nmse=waveform)

def reference_pcm(row, archive, captures):
    if row['name'].startswith('arcade-'):
        path = captures/(row['name'][7:]+'.wav'); original = path.read_bytes()
        assert hashlib.sha256(original).hexdigest() == row['source_sha256'], path
        with wave.open(str(path), 'rb') as w:
            assert w.getframerate() == RATE and w.getsampwidth() == 1
            pcm = w.readframes(w.getnframes())
    else:
        original = archive.read(row['name']+'.wav')
        assert hashlib.sha256(original).hexdigest() == row['source_sha256'], row['name']
        pcm = subprocess.check_output(['ffmpeg','-v','error','-i','pipe:0','-ac','1',
                                      '-ar',str(RATE),'-f','u8','pipe:1'], input=original)
    count = row['samples']
    # Reproduce the source pack's odd-sample padding and quiet start-tail trim.
    if len(pcm) == count-1: pcm += pcm[-1:]
    assert len(pcm) >= count, row['name']
    return pcm[:count]

def wav(path, pcm):
    with wave.open(str(path),'wb') as w:
        w.setparams((1,1,RATE,len(pcm),'NONE','uncompressed')); w.writeframes(pcm)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base',type=Path,default=ROOT/'default/audio-complete-v3-arcade')
    p.add_argument('--captures',type=Path,default=ROOT/'default/arcade-complete')
    p.add_argument('--archive',type=Path,default=Path('/mnt/c/uzebox-master/demos/demos/joust-full-quality.zip'))
    p.add_argument('--out',type=Path,default=ROOT/'default/audio-optimized')
    p.add_argument('--cutoffs',nargs='+',type=int,default=[2000,3000,4000,5000,6000,6500])
    args = p.parse_args(); args.out.mkdir(parents=True,exist_ok=True)
    assert all(0 < hz < RATE/2 for hz in args.cutoffs)
    codec = load_codec(); data = (args.base/'JOUST.SFX').read_bytes()
    source = json.loads((args.base/'manifest.json').read_text())
    assert hashlib.sha256(data).hexdigest() == source['sha256']
    entries=[]; payload=bytearray(); rows=[]; results=[]; offset=336
    with zipfile.ZipFile(args.archive) as archive:
        for row in source['samples']:
            index=row['index']; start,size,count,flags,crc=struct.unpack_from('<IIHHI',data,32+16*index)
            baseline=data[start:start+size]
            assert zlib.crc32(baseline)==crc and count==size*2 and not flags
            pcm=reference_pcm(row,archive,args.captures); ref=spectrum(pcm)
            def candidate(name, packed):
                decoded=codec.decode_adpcm4_fast16(packed,count)
                return dict(name=name,**compare(ref,decoded)),packed,decoded
            choices=[candidate('existing',baseline),candidate('unfiltered',codec.encode_adpcm4_fast16(pcm))]
            x=np.frombuffer(pcm,dtype=np.uint8).astype(float)-128
            for hz in args.cutoffs:
                for order in (2,4):
                    # Zero-phase filtering avoids giving delay a free alignment pass.
                    filtered=sosfiltfilt(butter(order,hz,fs=RATE,output='sos'),x)
                    filtered=np.clip(np.rint(filtered+128),0,255).astype(np.uint8).tobytes()
                    choices.append(candidate(f'butterworth-{order}-{hz}Hz',codec.encode_adpcm4_fast16(filtered)))
            best,packed,decoded=min(choices,key=lambda item:item[0]['loss'])
            assert best['loss'] <= choices[0][0]['loss']+1e-12 and len(packed)==size
            # Baseline wins ties, so unchanged sounds stay byte-for-byte identical.
            score=dict(index=index,name=row['name'],reference_pcm_sha256=hashlib.sha256(pcm).hexdigest(),
                       baseline=choices[0][0],selected=best,candidates=[c[0] for c in choices])
            results.append(score); newrow=dict(row)
            checksum=zlib.crc32(packed)
            rms=float(np.sqrt(np.mean((np.frombuffer(pcm,dtype=np.uint8).astype(float)-np.frombuffer(decoded,dtype=np.uint8))**2)))
            newrow.update(offset=offset,crc32=f'{checksum:08x}',rms_error=rms,optimization=score)
            entries.append(struct.pack('<IIHHI',offset,size,count,0,checksum));payload.extend(packed)
            rows.append(newrow);offset+=size
            wav(args.out/(row['name']+'-reference.wav'),pcm)
            wav(args.out/(row['name']+'-before.wav'),choices[0][2])
            wav(args.out/(row['name']+'-best.wav'),decoded)
            print(row['name'],best['name'],round(choices[0][0]['grade'],3),'->',round(best['grade'],3),flush=True)
    body=b''.join(entries)+payload
    pack=struct.pack('<8sHHII12s',data[:8],RATE,19,offset,zlib.crc32(body),bytes(12))+body
    assert len(pack)==len(data)<=131072
    (args.out/'JOUST.SFX').write_bytes(pack)
    manifest=dict(source);manifest.update(sha256=hashlib.sha256(pack).hexdigest(),samples=rows)
    manifest['filter_search']=dict(reference='unchanged pre-ADPCM PCM; original source hashes checked',
        metric='heuristic .60 spectral NMSE + .25 (log spectral RMSE dB / 30)^2 + .15 waveform NMSE',
        validated_perceptual_model=False,rate_and_lengths_unchanged=True,
        numpy_version=np.__version__,scipy_version=scipy.__version__,
        script_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        cutoffs_hz=args.cutoffs,orders=[2,4],zero_phase=True,
        stft_size=256,stft_overlap=192,log_floor_db=-50,
        baseline_sha256=source['sha256'],improved_clips=sum(r['selected']['name']!='existing' for r in results))
    (args.out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (args.out/'filter-search.json').write_text(json.dumps(dict(**manifest['filter_search'],results=results),indent=2)+'\n')
    print('Pack',len(pack),'bytes; improved clips',manifest['filter_search']['improved_clips'])

if __name__=='__main__':main()
