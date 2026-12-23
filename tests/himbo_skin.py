"""Compare KR packed helper detection with independent NiSkinData lists.
Usage: python tests/himbo_skin.py checks.exe private-BodySlide.zip (requires numpy).
Or pass --built HIMBO_ROOT SKELETON OUTPUT_ROOT in place of the ZIP.
The temporary stream contains private vertices and disappears after the replay.
"""
from pathlib import Path
from struct import pack,unpack_from
from tempfile import TemporaryDirectory
from zipfile import ZipFile,Path as Entry
import subprocess
import sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from himbo import Nif,helpers,overlay

HELPERS=set(helpers())

def group(name):
    n=name.lower()
    if 'breast' in n or n.startswith(('soft_l','soft_r')) or 'smpbrs' in n:return 0
    if 'butt' in n or 'glute' in n:return 1
    if 'belly' in n or 'abdomen' in n:return 2
    return 3 if 'thigh' in n else -1

def write_skin(out,mesh,idx):
    inst=mesh.blocks[idx]
    d,p,_,n=unpack_from('<4I',inst)
    names=[mesh.name(i) for i in unpack_from('<%dI'%n,inst,16)]
    if not any(name in HELPERS for name in names):return False
    assert 0<n<=256
    raw,part=mesh.blocks[d],mesh.blocks[p]
    pos=57
    active=[]
    for name in names:
        count=unpack_from('<H',raw,pos+68)[0]
        pos+=70+6*count
        if count and name in HELPERS:active.append(name)
    assert len(raw)==pos
    size,stride,desc=unpack_from('<IIQ',part,4)
    offset=((desc>>28)&15)*4
    count=size//stride
    assert 0<count<=65535 and offset>=16 and stride>=offset+12
    xyz=np.ndarray((count,3),'<f4',part,20,(stride,4))
    weights=np.ndarray((count,4),'<f2',part,20+offset,(stride,2)).astype(np.float32)
    ids=np.ndarray((count,4),'u1',part,28+offset,(stride,1))
    labels=np.full(256,-1,dtype=np.int32)
    labels[:len(names)]=[group(x) for x in names]
    assert np.all(ids[weights>0]<n)
    out.write(pack('<5I',n,len(active),count,stride,offset))
    for name in names+active:
        token=name.encode('ascii')
        out.write(pack('<I',len(token))+token)
    expected=[]
    for zone in range(4):
        chosen=(weights*(labels[ids]==zone)).sum(axis=1)>=np.float32(.3)
        cells=[xyz[chosen]] if zone==2 else [xyz[chosen&(xyz[:,0]<0)],xyz[chosen&(xyz[:,0]>=0)]]
        sizes=[]
        for cell in cells:
            if len(cell)<12:continue
            lo,hi=np.quantile(cell.astype(np.float64),[.1,.9],axis=0)
            value=np.cbrt(np.prod(hi-lo))
            if value>0:sizes.append(value)
        expected.append(float(np.mean(sizes)) if sizes else -1)
    out.write(pack('<4f',*expected))
    out.write(part[20:20+size])
    partitions=unpack_from('<I',part)[0]
    out.write(pack('<I',partitions))
    pos=20+size
    for _ in range(partitions):
        nv,nt,nb,ns,nw=unpack_from('<5H',part,pos)
        assert ns==0 and nw==4
        out.write(pack('<II',nv,nb))
        out.write(part[pos+10:pos+10+2*nb])
        pos+=10+2*nb+2+2*nv
        out.write(part[pos:pos+16*nv])
        pos+=16*nv+2+6*nt
        out.write(part[pos:pos+4*nv])
        pos+=4*nv+10+6*nt
    assert pos==len(part)
    return True

if __name__=='__main__':
    with TemporaryDirectory() as folder:
        if sys.argv[2]=='--built':
            base,skeleton,built=map(Path,sys.argv[3:])
            source=Path(folder)/'output.zip'
            report=overlay(base,skeleton,source,built)
            print('Converted pairs',sum(line.startswith('OK ') for line in report),flush=True)
        else:
            source=Path(sys.argv[2])
        replay=Path(folder)/'shapes.bin'
        projects=skins=0
        with ZipFile(source) as archive,replay.open('wb') as out:
            for name in archive.namelist():
                if not name.lower().endswith('.nif'):continue
                nif=Nif(Entry(archive,name))
                measured=sum(write_skin(out,nif,i) for _,i in nif.skins())
                assert measured,name
                projects+=1
                skins+=measured
        print('Reference NIFs',projects,'skins',skins,flush=True)
        assert projects and skins>=projects
        subprocess.run([sys.argv[1],'--skin-replay',str(replay),str(skins)],check=True)
