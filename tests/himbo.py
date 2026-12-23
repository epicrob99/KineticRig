"""Local SSE verification. No meshes are included in the source package."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
from struct import unpack_from
import sys
import math

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from himbo import Nif, read_skin, u32, helpers, transform, compose, build, overlay, inverse

def validate(path, original, outfit=False):
    old=Nif(original)
    new=Nif(path)
    assert new.data()==path.read_bytes()
    assert list(new.skins())==list(old.skins())
    seen=set()
    weights={}
    for name,idx in new.skins():
        inst=new.blocks[idx]
        d,p,_,count=unpack_from('<4I',inst)
        part=new.blocks[p]
        prev=old.blocks[p]
        if outfit and part==prev and new.blocks[d]==old.blocks[d]:
            continue
        num,size,stride=unpack_from('<III',part)
        assert part[:20]==prev[:20]
        offset=((unpack_from('<Q',part,12)[0]>>28)&15)*4
        headers,rows=read_skin(new.blocks[d],count,size//stride)
        bones=unpack_from('<%dI'%count,inst,16)
        for bone,header in zip(bones,headers):
            if new.name(bone) not in helpers():
                continue
            seen.add(new.name(bone))
            values=unpack_from('<13f',header)
            pos,rot=compose(transform(new.blocks[bone]),(values[9:12],values[:9]))
            skin=unpack_from('<13f',old.blocks[d])
            ref=inverse((skin[9:12],skin[:9]))
            assert math.dist(pos,ref[0])<.001 and math.dist(rot,ref[1])<.0001
        weights[name]=rows
        for i,row in enumerate(rows):
            j=20+i*stride
            assert part[j:j+offset]==prev[j:j+offset] and part[j+offset+12:j+stride]==prev[j+offset+12:j+stride]
            raw=unpack_from('<4e4B',part,j+offset)
            actual={k:w for k,w in zip(raw[4:],raw[:4]) if w}
            assert all(abs(actual.get(k,0)-w)<.0006 for k,w in row)
        a=b=20+size
        for _ in range(num):
            nv,nt,nb,ns,nw=unpack_from('<5H',part,a)
            palette=unpack_from('<%dH'%nb,part,a+10)
            assert all(k<count for k in palette)
            b+=10+2*unpack_from('<H',prev,b+4)[0]
            a+=10+2*nb
            assert part[a:a+2*nv+1]==prev[b:b+2*nv+1]
            vertices=unpack_from('<%dH'%nv,part,a+1)
            a+=2*nv+1
            b+=2*nv+1
            start=a+1
            a+=16*nv+1
            b+=16*nv+1
            assert part[a:a+6*nt+1]==prev[b:b+6*nt+1]
            a+=6*nt+1
            b+=6*nt+1
            for i,v in enumerate(vertices):
                w=unpack_from('<4f',part,start+i*16)
                local=unpack_from('<4B',part,a+1+4*i)
                assert {palette[k]:value for k,value in zip(local,w) if value}==dict(rows[v])
            a+=4*nv+1
            b+=4*nv+1
            assert part[a:a+10+6*nt]==prev[b:b+10+6*nt]
            a+=10+6*nt
            b+=10+6*nt
        assert a==len(part) and b==len(prev)
    assert seen if outfit else seen==set(helpers())
    return weights

def validate_pair(folder,output):
    with TemporaryDirectory() as tmp, ZipFile(output) as archive:
        results=[]
        for weight in (0,1):
            name='malebody_%d.nif'%weight
            path=Path(tmp)/name
            path.write_bytes(archive.read('meshes/actors/character/character assets/'+name))
            results.append(validate(path,folder/name))
        assert results[0]==results[1]
    print('PASS 11 helpers, neutral transforms, matched weight variants, preserved topology and all three weight representations')

if __name__=='__main__':
    Path('build').mkdir(exist_ok=True)
    base=Path(sys.argv[1])
    mod=base/'Highly Improved Male Body Overhaul -HIMBO-'
    folder=mod/'meshes/actors/character/character assets'
    skeleton=base/'XP32 Maximum Skeleton Special Extended/meshes/actors/character/character assets/skeleton.nif'
    with TemporaryDirectory() as tmp:
        output=Path(tmp)/'personal.zip'
        build(folder,skeleton,output)
        validate_pair(folder,output)
        for suffix in ['SOS','Vanilla']:
            shape=mod/'CalienteTools/BodySlide/ShapeData/HIMBO'/('HIMBO Body - '+suffix+'.nif')
            for w in [0,1]:
                (Path(tmp)/('malebody_%d.nif'%w)).write_bytes(shape.read_bytes())
            output=Path(tmp)/(suffix+'.zip')
            build(Path(tmp),skeleton,output)
            validate_pair(Path(tmp),output)
        for label,built,pattern in [('project',None,'/body/blades.nif'),('built',mod,'farmclothes03/farmerrobe')]:
            output=Path(tmp)/(label+'.zip')
            report=overlay(mod,skeleton,output,built,'' if '--all' in sys.argv else pattern)
            (Path('build')/('himbo-'+label+'-verified.log')).write_text('\n'.join(report))
            pairs={}
            with ZipFile(output) as z:
                assert z.testzip() is None
                for name in z.namelist():
                    if not name.lower().endswith('.nif'):continue
                    path=Path(tmp)/'check.nif'
                    path.write_bytes(z.read(name))
                    weights=validate(path,mod/name,True)
                    if built:
                        key=name[:-6]
                        if key in pairs:assert weights==pairs.pop(key)
                        else:pairs[key]=weights
                assert not pairs
            print('PASS',label,'verified all exported skins, partitions, bind matrices and matched output pairs',flush=True)
