"""Optional local test. Read third-party configuration data, never load their DLLs."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import shutil
import subprocess
import sys

checks = Path(sys.argv[1]).resolve()
directory = Path(sys.argv[2]) if len(sys.argv)>2 else Path('.')

for archive in directory.glob("NBCPP 202114 0.1.7.0*.zip"):
    with TemporaryDirectory() as path, ZipFile(archive) as source:
        prefix = "SKSE/Plugins/NBCPP/Presets/"
        files = [n for n in source.namelist() if n.startswith(prefix) and n.endswith(".txt")]
        assert len(files) == 60
        for i, name in enumerate(files):
            dest = Path(path) / "Presets" / f"{i}.txt"
            dest.parent.mkdir(exist_ok=True)
            dest.write_bytes(source.read(name))
        subprocess.run([checks, "--regional", path], check=True)

with TemporaryDirectory() as path:
    tmp = Path(path)
    seven = shutil.which('7z') or 'C:/Program Files/7-Zip/7z.exe'
    subprocess.run([seven,'x',next(directory.glob('CBPC Equipment*.7z')),f'-o{tmp}',
                    '*.txt','-r'],check=True,stdout=subprocess.DEVNULL)
    for base in ('00','01'):
        for prefix,scope in (('8','player'),('9','all')):
            folder=tmp/f'test-{base}-{prefix}'
            folder.mkdir()
            for pattern in (base+' *',prefix+'? *'):
                for f in tmp.glob(pattern+'/**/CBP*.txt'):
                    shutil.copyfile(f,folder/f.name)
            subprocess.run([checks,'--equipment',folder,scope],check=True)

with ZipFile(next(directory.glob('GT Softbody*.zip'))) as gt, ZipFile(next(directory.glob('Shape Physics*.zip'))) as sp:
    events=gt.read('Base/Scripts/Source/SoftbodyOStimNudeArmor.psc').decode('utf-8-sig')
    for event in ('OStim_Start','OStim_SceneChanged','OStim_End','ostim_thread_start',
                  'ostim_thread_scenechanged','ostim_thread_end'):
        assert f'RegisterForModEvent("{event}"' in events
    assert b'shape="Softbody"' in gt.read('Base/skse/plugins/hdtSkinnedMeshConfigs/defaultBBPs.xml')
    for variant in ('Standard','Smooth'):
        psc=sp.read(f'Controller/{variant}/Scripts/Source/ShapePhysicsUnified.psc')
        for token in (b'0x81A',b'0x837',b'"GTC"',b'"Softbody"',b'HDT SMP Object - Simple.esp'):
            assert token in psc,token
    stock=sp.read('Core/Scripts/Source/ShapeUnified3BA.psc')
    for token in (b'"3BBB.esp"',b'0x00040000',b'0x00100000',b'0x00200000',b'0x40000000'):
        assert token in stock,token
    print('PASS GT and Shape Physics archive identifiers, both controllers and OStim event names')
    with TemporaryDirectory() as path:
        count=0
        for n in sp.namelist():
            if '/CBPCBounceinterpolationconfig_Shape' not in n:
                continue
            group=Path(n).stem.split('_Shape')[1]
            for region in ('Abdomen','Chest','Glutes','Thighs'):
                group=group.replace(region,'')
            folder=Path(path)/group
            folder.mkdir(exist_ok=True)
            (folder/Path(n).name).write_bytes(sp.read(n))
            count+=1
        assert count==1630,count
        subprocess.run([checks,'--shape',path],check=True)
