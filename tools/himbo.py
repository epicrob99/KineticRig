"""Build an isolated XP32-weighted HIMBO body pair from local SSE meshes (Python 3.10+)."""
import argparse
from io import BytesIO
import math
from pathlib import Path
from struct import pack, unpack_from, iter_unpack
from zipfile import ZipFile, ZIP_DEFLATED

def require(ok, reason):
    if not ok:
        raise ValueError(reason)

def u32(b, i):
    return unpack_from('<I', b, i)[0]

def sequence(kind, values):
    return pack('<'+str(len(values))+kind, *values)

def string(s):
    return pack('<I', len(s))+s

class Nif:
    def __init__(self, path):
        f=BytesIO(path.read_bytes())
        def number(size=4):
            return int.from_bytes(f.read(size),'little')
        def text(size=4):
            return f.read(number(size))
        require(f.readline().startswith(b'Gamebryo File Format') and number()==0x14020007 and
                number(1)==1 and number()==12, 'Expected a Skyrim SE NIF')
        self.header=f.getvalue()[:f.tell()]
        n=number()
        require(0<n<20000 and number()==100,'Expected SSE stream 100')
        for _ in range(3):
            text(1)
        self.export=f.getvalue()[len(self.header)+4:f.tell()]
        self.types=[text() for _ in range(number(2))]
        self.ids=[number(2) for _ in range(n)]
        sizes=[number() for _ in range(n)]
        count=number()
        require(count<50000,'String table too large')
        number()
        self.names=[text() for _ in range(count)]
        require(number()==0,'Grouped NIF unsupported')
        self.blocks=[f.read(s) for s in sizes]
        self.footer=f.read()
        require(all(len(b)==s for b,s in zip(self.blocks,sizes)) and len(self.footer)>=8,'Truncated NIF')

    def data(self):
        return b''.join([self.header,pack('<I',len(self.blocks)),self.export,pack('<H',len(self.types)),
            *map(string,self.types),sequence('H',self.ids),sequence('I',list(map(len,self.blocks))),
            pack('<II',len(self.names),max(map(len,self.names))),*map(string,self.names),pack('<I',0),
            *self.blocks,self.footer])

    def kind(self,i):
        return self.types[self.ids[i]]

    def name(self,i):
        idx=u32(self.blocks[i],0)
        return self.names[idx].decode('ascii','replace') if idx<len(self.names) else ''

    def nodes(self):
        return {self.name(i):i for i in range(len(self.blocks)) if self.kind(i)==b'NiNode'}

    def skins(self):
        for i,b in enumerate(self.blocks):
            if self.kind(i)==b'BSTriShape':
                offset=88+4*u32(b,4)
                idx=u32(b,offset)
                require(idx<len(self.blocks) and self.kind(idx)==b'BSDismemberSkinInstance',
                        'Expected dismember skin on '+self.name(i))
                yield self.name(i),idx

def add(a,b):
    return tuple(x+y for x,y in zip(a,b))

def rotate(r,t):
    return tuple(sum(x*y for x,y in zip(r[i:i+3],t)) for i in (0,3,6))

def transpose(r):
    return tuple(r[i+j] for i in range(3) for j in (0,3,6))

def transform(b):
    v=unpack_from('<13f',b,16+4*u32(b,4))
    require(abs(v[12]-1)<.0001,'Expected unit bind scale')
    return v[:3],v[3:12]

def compose(a,b):
    pos,r=a
    t,m=b
    cols=transpose(m)
    return add(pos,rotate(r,t)),transpose(sum((rotate(r,cols[i:i+3]) for i in (0,3,6)),()))

def inverse(frame):
    t,r=frame
    r=transpose(r)
    return rotate(r,tuple(-x for x in t)),r

def frames(mesh, skeleton):
    # Anchor the local XP32 helper chains to the mesh's original bind pose.
    orig,sk=mesh.nodes(),skeleton.nodes()
    parents={}
    for i,b in enumerate(skeleton.blocks):
        if skeleton.kind(i) not in (b'NiNode',b'BSFadeNode'):
            continue
        j=72+4*u32(b,4)
        for child in unpack_from('<%dI'%u32(b,j),b,j+4):
            parents[child]=i
    for name in helpers():
        require(name in sk and name not in orig,'Missing skeleton helper or already weighted body: '+name)
        i=sk[name]
        steps=[]
        while skeleton.name(i) not in orig:
            require(i in parents and len(steps)<20,'No bind anchor for '+name)
            steps.append(transform(skeleton.blocks[i]))
            i=parents[i]
        anchor=skeleton.name(i)
        frame=transform(mesh.blocks[orig[anchor]])
        for local in reversed(steps):
            frame=compose(frame,local)
        yield name,anchor,frame

def helpers():
    for side in 'LR':
        for part in ['Breast','Butt','FrontThigh','RearThigh','RearCalf ['+side+'rClf]']:
            yield 'NPC '+side+' '+part
    yield 'NPC Belly'

# Smooth compact falloff in the body bind pose. Keep primary joint influence.
zones={
    'Breast':((6,7,98),(6.7,5.2,7),.62),
    'Butt':((5,-10,66),(7,6,9),.61),
    'FrontThigh':((8,5,52),(6.5,5,13),.48),
    'RearThigh':((8,-7,52),(6.5,5,12),.48),
    'RearCalf':((10,-9,24),(5,4.5,10),.42),
    'Belly':((0,7,83),(10,6,9),.55),
}

def paint(pos, original, targets):
    x,y,z=pos
    changes=[]
    for name,index in targets.items():
        side=name.split()[1]
        if (side=='L' and x>=0) or (side=='R' and x<=0):
            continue
        (cx,cy,cz),(sx,sy,sz),peak=zones[name.split()[2] if side in ('L','R') else 'Belly']
        d=((abs(x)-cx)/sx)**2+((y-cy)/sy)**2+((z-cz)/sz)**2
        factor=peak*max(0,1-d)**2
        if side in ('L','R'):
            factor*=min(1,abs(x)/2)
        if factor>.005:
            changes.append((index,factor))
    if not changes:
        return original
    keep=1-sum(w for _,w in changes)
    choices=sorted([(i,w*keep) for i,w in original]+changes,key=lambda v:-v[1])[:4]
    total=sum(w for _,w in choices)
    return [(i,w/total) for i,w in choices]

def read_skin(data, count, nv):
    require(u32(data,52)==count and data[56]==1,'Expected full bone weights')
    rows=[[] for _ in range(nv)]
    headers=[]
    j=57
    for idx in range(count):
        headers.append(data[j:j+68])
        n=unpack_from('<H',data,j+68)[0]
        j+=70
        for v,w in iter_unpack('<Hf',data[j:j+6*n]):
            if w>0:
                rows[v].append((idx,w))
        j+=6*n
    require(j==len(data) and all(0<len(row)<=4 and abs(sum(w for _,w in row)-1)<.01 for row in rows),
            'Invalid original skin weights')
    return headers,rows

def palette(data,rows):
    # Keep triangle and partition topology verbatim. Partition bone indices
    # are local while packed SSE vertex indices are global.
    cnt,size,stride=unpack_from('<III',data)
    desc=unpack_from('<Q',data,12)[0]
    offset=((desc>>28)&15)*4
    require(stride>=28 and stride%4==0 and offset>=16 and offset+12<=stride and size==stride*len(rows),
            'Unsupported SSE vertex layout')
    out=bytearray(data[:20+size])
    packed=[]
    for v,row in enumerate(rows):
        pairs=row+[(0,0.)]*(4-len(row))
        ids,w=zip(*pairs)
        packed.append((ids,w))
        start=20+v*stride+offset
        out[start:start+12]=pack('<4e4B',*w,*ids)
    j=20+size
    for _ in range(cnt):
        nv,nt,nb,ns,nw=unpack_from('<5H',data,j)
        require(ns==0 and nw==4,'Unsupported strip or influence count')
        j+=10+2*nb
        ids=unpack_from('<%dH'%nv,data,j+1)
        table=sorted({bone for v in ids for bone,_ in rows[v]})
        require(len(table)<=80,'Partition palette exceeds 80 bones')
        local={a:i for i,a in enumerate(table)}
        out+=pack('<5H',nv,nt,len(table),0,4)+sequence('H',table)
        for length,kind in [(2*nv,'map'),(16*nv,'weights'),(6*nt,'faces'),(4*nv,'bones')]:
            require(data[j]==1,'Expected full partition data')
            if kind=='weights':
                out+=b'\1'+b''.join(pack('<4f',*packed[v][1]) for v in ids)
            elif kind=='bones':
                out+=b'\1'+bytes(local.get(k,0) for v in ids for k in packed[v][0])
            else:
                out+=data[j:j+1+length]
            j+=1+length
        out+=data[j:j+10+nt*6]
        j+=10+nt*6
    require(j==len(data),'Unexpected partition trailer')
    return bytes(out)

def convert(mesh, skeleton, common):
    require(mesh.kind(0)==b'NiNode' and u32(mesh.blocks[0],4)==0,'Unexpected scene root')
    table=list(frames(mesh,skeleton))
    original=mesh.nodes()
    root=mesh.blocks[0]
    count=u32(root,72)
    children=unpack_from('<%dI'%count,root,76)
    new={}
    for name,anchor,(t,r) in table:
        i=original[anchor]
        node=mesh.blocks[i]
        require(i in children and len(node)==80 and u32(node,4)==0 and u32(node,72)==0,
                'Expected flat BodySlide skeleton')
        new[name]=len(mesh.blocks)
        mesh.blocks.append(pack('<I',len(mesh.names))+node[4:16]+pack('<13f',*t,*r,1)+node[68:])
        mesh.names.append(name.encode())
        mesh.ids.append(mesh.ids[i])
    mesh.blocks[0]=root[:72]+pack('<I',count+len(new))+sequence('I',list(children)+list(new.values()))+root[76+4*count:]
    shapes=list(mesh.skins())
    require(sum(s.lower().startswith('himbo - body') for s,_ in shapes)==1,'Expected one HIMBO body')
    stats=dict.fromkeys(new,0)
    for shape,idx in shapes:
        body=shape.lower().startswith('himbo - body')
        if not body and shape.lower()!='himbo - boxers':
            continue
        inst=mesh.blocks[idx]
        d,p,root,bones=unpack_from('<4I',inst)
        data,part=mesh.blocks[d],mesh.blocks[p]
        require(root==0 and mesh.kind(d)==b'NiSkinData' and mesh.kind(p)==b'NiSkinPartition','Unexpected skin')
        refs=list(unpack_from('<%dI'%bones,inst,16))
        size,stride=unpack_from('<II',part,4)
        nv=size//stride
        require(0<nv<=65535 and bones+len(new)<256,'Skin size outside supported range')
        xyz=[unpack_from('<3f',part,20+i*stride) for i in range(nv)]
        headers,rows=read_skin(data,bones,nv)
        targets={}
        for name,anchor,frame in table:
            if original[anchor] in refs and (body or 'Butt' in name or 'Thigh' in name):
                targets[name]=len(refs)
                refs.append(new[name])
        # Matching vertex counts alone do not establish the same topology.
        # Partition maps and triangles must address the same vertices at both
        # weights before sharing a set of bone influences.
        topo=[]
        j=20+size
        for _ in range(u32(part,0)):
            count,faces,bn,_,_=unpack_from('<5H',part,j)
            j+=10+bn*2
            topo.append(part[j:j+1+count*2])
            j+=2+count*18
            topo.append(part[j:j+1+faces*6])
            j+=12+count*4+faces*12
        key=(shape,tuple(mesh.name(r) for r in refs),nv,tuple(topo))
        if key not in common:
            common[key]=[paint(v,row,targets) for v,row in zip(xyz,rows)]
        weighted=common[key]
        # Some HIMBO bodies remove hidden vertices under the boxers.
        # Only add a bone to skins with actual influence on that shape.
        used={i for row in weighted for i,_ in row}
        active=list(range(bones))+[i for i in targets.values() if i in used]
        remap={old:i for i,old in enumerate(active)}
        targets={name:remap[i] for name,i in targets.items() if i in used}
        refs=[refs[i] for i in active]
        weighted=[[(remap[i],w) for i,w in row] for row in weighted]
        columns=[[] for _ in refs]
        for i,row in enumerate(weighted):
            for bone,weight in row:
                columns[bone].append((i,weight))
        for name,anchor,frame in table:
            if name not in targets:
                continue
            col=columns[targets[name]]
            stats[name]+=len(col)
            t,r=inverse(frame)
            local=[add(t,rotate(r,xyz[i])) for i,_ in col]
            center=[sum(axis)/len(local) for axis in zip(*local)]
            radius=max(math.dist(v,center) for v in local)+.25
            headers.append(pack('<17f',*r,*t,1,*center,radius))
        mesh.blocks[idx]=inst[:12]+pack('<I',len(refs))+sequence('I',refs)+inst[16+4*bones:]
        mesh.blocks[d]=data[:52]+pack('<IB',len(refs),1)+b''.join(
            header+pack('<H',len(col))+b''.join(pack('<Hf',i,w) for i,w in col)
            for header,col in zip(headers,columns))
        mesh.blocks[p]=palette(part,weighted)
    require(min(stats.values())>=12,'Too few vertices for one or more regions: '+str(stats))
    return mesh.data(),stats

def build(folder, skeleton, output):
    sk=Nif(skeleton)
    common={}
    payload={}
    for weight in [1,0]:
        input_file=folder/('malebody_%d.nif'%weight)
        mesh=Nif(input_file)
        require(mesh.data()==input_file.read_bytes(),'NIF round trip failed')
        names=tuple(n for n,i in mesh.skins())
        if weight:
            reference=names
        require(names==reference,'Mismatched mesh shapes')
        n=len(common)
        data,stats=convert(mesh,sk,common)
        require(weight or n==len(common),'Mismatched weight variants')
        print(input_file.name,stats)
        payload['meshes/actors/character/character assets/'+input_file.name]=data
    require(output.suffix.lower()=='.zip','Choose a new .zip output')
    with ZipFile(output,'x',compression=ZIP_DEFLATED) as z:
        for name,data in payload.items():
            z.writestr(name,data)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('body',type=Path,help='Directory containing generated malebody_0.nif and malebody_1.nif')
    cli.add_argument('skeleton',type=Path,help='Path to male XP32 skeleton.nif')
    cli.add_argument('output',type=Path,help='New personal mod .zip (never overwritten)')
    args=cli.parse_args()
    build(args.body,args.skeleton,args.output)

