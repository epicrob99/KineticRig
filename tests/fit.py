"""Optional host test. Read local SSE BodySlide inputs, never package geometry."""
from pathlib import Path
import io, struct, sys, tempfile, subprocess
mods, bhunp = map(Path,sys.argv[1:3])
checks = sys.argv[3] if len(sys.argv)>3 else 'build/Release/checks.exe'
base = mods/'CBBE 3BA/meshes/actors/character/character assets'

def morph(slider='Breasts'):
    f=io.BytesIO((base/'femalebody.tri').read_bytes())
    def name(): return f.read(f.read(1)[0]).decode()
    assert f.read(4)==b'PIRT'
    f.read(2)
    assert name()=='3BA'
    for _ in range(struct.unpack('<H',f.read(2))[0]):
        title=name()
        scale,count=struct.unpack('<fH',f.read(6))
        data=f.read(count*8)
        if title==slider:
            return {i:(x*scale,y*scale,z*scale) for i,x,y,z in struct.iter_unpack('<Hhhh',data)}
    raise ValueError('TRI variation missing')

def sample(path,body,out,deltas=None,measure=None,label=''):
    f=io.BytesIO(path.read_bytes())
    def read(fmt):return struct.unpack('<'+fmt,f.read(struct.calcsize('<'+fmt)))[0]
    def text(fmt):return f.read(read(fmt)).strip(b'\0').decode()
    f.readline()
    f.read(9)
    n=read('I')
    assert read('I')==100
    for _ in range(3):text('B')
    types=[text('I') for _ in range(read('H'))]
    kinds=[types[read('H')] for _ in range(n)]
    sizes=[read('I') for _ in range(n)]
    m=read('I')
    f.read(4)
    names=[text('I') for _ in range(m)]
    assert read('I')==0
    blocks=[f.read(sz) for sz in sizes]
    required=[n.strip() for line in (Path("profiles")/("10-"+body.upper()+".ini")).read_text().splitlines()
              if line.startswith("Nodes=") for n in line[6:].split(",")]
    assert len(required)==19 and all(n in names for n in required), "Missing mapped bone in "+path.name
    idx=kinds.index('NiSkinPartition')
    assert kinds[idx-1]=='NiSkinData'
    shape=names[struct.unpack_from('<I',blocks[kinds.index('BSTriShape')])[0]]
    ins,skin,part=blocks[idx-2:idx+1]
    _,size,stride=struct.unpack_from('<III',part)
    if measure:
        print(label,size//stride,file=measure)
        for v in range(size//stride):
            pos=struct.unpack_from('<fff',part,20+v*stride)
            if deltas and v in deltas:pos=[a+b for a,b in zip(pos,deltas[v])]
            print(*pos,file=measure)
        return
    count=struct.unpack_from('<I',ins,12)[0]
    print(body,shape,size//stride,count,file=out)
    j=57
    for x in range(count):
        block=struct.unpack_from('<I',ins,16+4*x)[0]
        node=names[struct.unpack_from('<I',blocks[block])[0]]
        print(node,file=out)
        matrix=struct.unpack_from('<13f',skin,j)
        c=struct.unpack_from('<H',skin,j+68)[0]
        samples=[]
        for k in range(0,c,max(1,c//256)):
            v,w=struct.unpack_from('<Hf',skin,j+70+6*k)
            pos=struct.unpack_from('<fff',part,20+v*stride)
            if deltas and v in deltas:pos=[a+b for a,b in zip(pos,deltas[v])]
            for row in range(3):
                samples.append(matrix[9+row]+matrix[12]*sum(pos[i]*matrix[3*row+i] for i in range(3)))
            samples.append(w)
        print(*samples,file=out)
        j+=70+6*c
    assert j==len(skin)

with tempfile.TemporaryDirectory() as temp:
    data=Path(temp)/'samples'
    with data.open('w') as out:
        for ver in (3,4):
            sample(bhunp/f'BHUNP 3BBB Advanced Ver {ver}.nif','bhunp',out)
        sample(next((mods/'UBE 2.0').rglob('UBE SE 2.0 Release Body.nif')),'ube',out)
        sample(base/'femalebody_1.nif','3ba',out)
        sample(base/'femalebody_1.nif','3ba',out,morph())
    subprocess.run([checks,'--fit',data],check=True)
    with data.open('w') as out:
        for ver in (3,4):
            sample(bhunp/f'BHUNP 3BBB Advanced Ver {ver}.nif','bhunp',None,measure=out,label=f'BHUNP{ver}')
        sample(next((mods/'UBE 2.0').rglob('UBE SE 2.0 Release Body.nif')),'ube',None,measure=out,label='UBE')
        for title in ('Base','BreastsGone','BreastFlatness','BreastFlatness2','BreastsSmall','Breasts','BreastsNewSH'):
            sample(base/'femalebody_1.nif','3ba',None,{} if title=='Base' else morph(title),out,title)
    output=subprocess.check_output([checks,'--size',data],text=True)
    print(output)
    values={k:int(v) for k,v in (row.split() for row in output.splitlines())}
    assert all(values[k]==0 for k in ('BreastsGone','BreastFlatness','BreastFlatness2'))
    assert 0<values['BreastsSmall']<values['Base']<values['Breasts']<=125
    assert all(0<values[k]<=125 for k in ('BHUNP3','BHUNP4','UBE','BreastsNewSH'))
