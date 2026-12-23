"""Check local add-on skin references against actual XPMSSE parents. No meshes are copied."""
from pathlib import Path
import sys
import io,struct
def parse(path):
    f=io.BytesIO(path.read_bytes())
    def read(fmt):return struct.unpack('<'+fmt,f.read(struct.calcsize('<'+fmt)))[0]
    def text(fmt):return f.read(read(fmt)).strip(b'\0').decode(errors='replace')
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
    def u(block,pos=0):return struct.unpack_from('<I',block,pos)[0]
    def name(i):
        x=u(blocks[i])
        return names[x] if x<m else ''
    parents={}
    nodes=set()
    for i,k in enumerate(kinds):
        b=blocks[i]
        if k in ('NiNode','BSFadeNode','BSOrderedNode'):
            j=72+4*u(b,4)
            for z in range(u(b,j)):parents[u(b,j+4+4*z)]=i
        if k in ('NiSkinInstance','BSDismemberSkinInstance'):
            for z in range(u(b,12)):nodes.add(name(u(b,16+4*z)))
    return {name(i):name(x) for i,x in parents.items() if i<n},nodes

mods=Path(sys.argv[1])
xp=mods/"XP32 Maximum Skeleton Special Extended/meshes/actors/character"
skins=mods/"The New Gentleman/meshes/actors/character/character assets"
pairs={f"NPC Genitals0{i} [Gen0{i}]":f"GenitalsLag0{i}" for i in range(1,7)}
pairs["NPC GenitalsScrotum [GenScrot]"]="GenitalsScrotumLag"
for folder,suffix in (("character assets",""),("character assets female","_female")):
    for kind in ("skeleton","skeletonbeast"):
        skeleton=xp/folder/(kind+suffix+".nif")
        parents,_=parse(skeleton)
        assert all(parents.get(k)==v for k,v in pairs.items()),skeleton
        print("PASS",skeleton.name,"seven helper parents")
targets=sorted((skins/"TNG").glob("*_genitals_[01].nif"))
assert len(targets)>=2
for path in targets:
    _,bones=parse(path)
    assert set(pairs)<=bones,(path,set(pairs)-bones)
for weight in (0,1):
    _,ordinary=parse(skins/f"MaleBody_{weight}.nif")
    assert not (set(pairs)-{"NPC Genitals01 [Gen01]"}) & ordinary
print("PASS",len(targets),"TNG skins and two plain-body negative controls")
