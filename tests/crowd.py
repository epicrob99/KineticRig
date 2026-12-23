"""Run from the project root after building the optional crowd target."""
from pathlib import Path
import shutil, subprocess
out=Path('build/crowd091')
plugins=out/'SKSE/Plugins'
rigs=plugins/'KineticRig/Rigs'
rigs.mkdir(parents=True,exist_ok=True)
for f in Path('profiles').glob('*.ini'):shutil.copy2(f,rigs/f.name)
shutil.copytree('presets',plugins/'KineticRig/Presets',dirs_exist_ok=True)
shutil.copy2('settings/KineticRig.ini',plugins/'KineticRig.ini')
with (out/'samples.csv').open('wb') as stdout:
    subprocess.run(['build/Release/crowd.exe'],stdout=stdout,check=True)
import csv,collections,statistics,math
d=Path('build/crowd091')
data=collections.defaultdict(list)
pairs={}
with (d/'samples.csv').open() as f:
 for r in csv.DictReader(f):
    key=(int(r['actors']),r['body'],r['scene'],r['mode'])
    data[key].append([float(r[k]) for k in ('total_us','caller_us','hits')])
    match=(key[:-1],r['step'],r['block'])
    assert r['simd'] in ('AVX2','Scalar','AVX-512')
    check=(r['hits'],r['checksum'])
    if match in pairs:assert pairs.pop(match)==check
    else:pairs[match]=check
assert not pairs and len(data)==40 and all(len(v)==240 for v in data.values())
def stats(key):
 v=data[key]
 return [u for t in zip(*v) for u in (statistics.median(t),sorted(t)[math.ceil(len(t)*.95)-1])]
rows=[]
for a,b,s in sorted({k[:3] for k in data}):
 direct=stats((a,b,s,'direct'))
 worker=stats((a,b,s,'async'))
 rows.append([a,b,s,int(direct[4]),*map(lambda v:f'{v:.1f}',direct[:2]+worker[:4])])
print(*rows,sep='\n')
with (d/'summary.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow('actors body scene median_hits direct_median_us direct_p95_us async_total_median_us async_total_p95_us async_caller_median_us async_caller_p95_us'.split());w.writerows(rows)