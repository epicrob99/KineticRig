"""Read-only compatibility checks against installed 3BA and OBody fix scripts."""
import argparse
from pathlib import Path
import re
import struct

def fields(path):
    data = path.read_bytes()
    assert data[:4]==bytes.fromhex("fa57c0de"),path
    at=16
    def read(n):
        nonlocal at
        at+=n
        return data[at-n:at]
    def num(n=2):
        return int.from_bytes(read(n),"big")
    def text():
        return read(num()).decode("utf-8",errors="replace").lower()
    for _ in range(3): text()
    names=[text() for _ in range(num())]
    if num(1):
        read(8)
        for _ in range(num()):
            read(7)
            read(num()*2)
    read(num()*3)
    assert num()==1
    assert names[num()]==path.stem.lower()
    read(4)
    parent=names[num()]
    read(8)
    saved={}
    for _ in range(num()):
        name=names[num()]
        kind=names[num()]
        read(4)
        read([0,2,2,4,4,1][num(1)])
        if name.startswith("::") and name.endswith("_var"):
            saved[name]=kind
    return parent,saved,set(names)

def check(base,fix,compiled):
    for name in ("Mus3BAddonMCM","Mus3BPhysicsManager","MusActorPhysicsAlias","MusSOSManagerGlobal"):
        parent,new,entries=fields(compiled/(name+".pex"))
        assert "ski_configbase" not in entries and "cbpcpluginscript" not in entries
        if name=="Mus3BAddonMCM":
            assert parent=="quest" and {"playersmp","npcsmp","multilplesmp","removesmp","krload","krsave","krlist"}<=entries
        for mod in [base,fix]:
            original=mod/"scripts"/(name+".pex")
            if mod==fix and name in ("MusActorPhysicsAlias","MusSOSManagerGlobal"):continue
            _,old,refs=fields(original)
            missing={k:v for k,v in old.items() if new.get(k)!=v}
            assert not missing,(mod,name,missing)
            if mod==fix:assert "smp reset" in refs
            print(mod.name,name,len(old),"typed auto-property fields retained")
    raw=(base/"3BBB.esp").read_bytes()
    for name,id_ in [("Mus3BAddon",0x815),("Mus3BPhysicsManager",0x84a),("ActorPhysicsFormList",0x849)]:
        pos=raw.index(b"EDID"+struct.pack("<H",len(name)+1)+name.encode()+b"\0")
        assert struct.unpack_from("<I",raw,pos-12)[0]&0xffffff==id_
    at=raw.index(b"Mus3BAddonMCM")+len("Mus3BAddonMCM")+1
    forms={}
    for _ in range(struct.unpack_from("<H",raw,at)[0]):
        at+=2
        n=struct.unpack_from("<H",raw,at)[0]
        at+=2
        key=raw[at:at+n].decode().lower()
        assert raw[at+n]==1
        forms[key]=struct.unpack_from("<I",raw,at+n+6)[0]&0xffffff
        at+=n+8
    native=(Path(__file__).resolve().parents[1]/"src/native3ba.inc").read_text()
    def array(name):
        txt=native.split("ID "+name+"[]={")[1].split("};")[0]
        return [int(v,16) for v in re.findall("0x[0-9a-f]+",txt)]
    assert [forms[f"smponobject{cup}{slot}"] for cup in ("p","fa","fb","fc","fd")
            for slot in (48,50,51,60)]==array("armors")
    assert [forms[key] for key in ("pspell","faspell","fmultispell")]==array("magic")
    assert forms["pm"]==0x84a and forms["playerref"]==20
    print("PASS quest and FormList IDs, 20 armor forms, three spells, manager and player links")

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("body",type=Path)
    p.add_argument("fix",type=Path)
    p.add_argument("--compiled",type=Path,default=Path("build/3ba-scripts"))
    a=p.parse_args()
    check(a.body,a.fix,a.compiled)
