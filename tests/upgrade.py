"""Optional local replay against earlier release builds and their original rigs."""
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile
import math
from configparser import ConfigParser

new=Path("build/roadmap/Release/tuning.exe")
for version in ("0.9.5","0.9.6"):
    old_library=Path("build/native"+version.replace(".",""))/"Release/rig.lib"
    with tempfile.TemporaryDirectory() as work:
        folder=Path(work)
        # The older tuning.exe omitted regional sliders. Compile the same
        # capture driver for each release against its own headers and solver.
        with ZipFile(next(Path("dist",version+"-Bundle").glob("*Source.zip"))) as z:
            for n in z.namelist():
                if n.startswith("src/") and n.endswith((".hpp",".inc")):
                    z.extract(n,folder)
        (folder/"CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 3.25)
project(Recheck LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
add_executable(recheck "{Path("tests/tuning.cpp").resolve().as_posix()}")
target_include_directories(recheck PRIVATE src)
target_link_libraries(recheck PRIVATE "{old_library.resolve().as_posix()}")
target_compile_options(recheck PRIVATE /utf-8 /EHsc /permissive- /Zc:preprocessor)
target_compile_definitions(recheck PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
''')
        cmake=sys.argv[1] if len(sys.argv)>1 else "cmake"
        subprocess.run([cmake,"-S",folder,"-B",folder/"host","-DCMAKE_SUPPRESS_REGENERATION=ON"],check=True)
        subprocess.run([cmake,"--build",folder/"host","--config","Release","--","/nr:false"],check=True)
        old=folder/"host/Release/recheck.exe"
        with ZipFile(next(Path("dist",version+"-Bundle").glob("*FOMOD.zip"))) as z:
            z.extractall(folder)
            xml=ET.fromstring(z.read("fomod/ModuleConfig.xml"))
        current_root=folder/"release"
        with ZipFile(Path("dist/0.9.13-Bundle/KineticRig-0.9.13-FOMOD.zip")) as z:
            z.extractall(current_root)
            current_xml=ET.fromstring(z.read("fomod/ModuleConfig.xml"))
        def stage(root,tree,dst,custom):
            if root==current_root and not custom:
                branch=tree.find(".//plugin[@name='Translate 0.9.5 / 0.9.6 tuning']")
                sources=[f.get("source") for f in branch.findall("files/folder")]
            else:
                sources=["core"]
                for i,group in enumerate(tree.findall(".//optionalFileGroups/group")[1:-1]):
                    choices=group.findall("plugins/plugin")
                    choice=next(p for p in choices if p.find("typeDescriptor/type").get("name")=="Recommended")
                    if custom and i>=6:
                        choice=choices[[2,1,4,5,0,2][i-6]]
                    sources.append(choice.find("files/folder").get("source"))
            for source in sources:
                shutil.copytree(root/source,dst,dirs_exist_ok=True)
            plugins=dst/"SKSE/Plugins"
            assert len(list((plugins/"KineticRig/Rigs").glob("1[89]-Motion-*.ini")))==12
            return plugins

        for custom in (False,True):
            selected=stage(folder,xml,folder/str(custom),custom)
            ini=selected/"KineticRig.ini"
            if custom:
                text=ini.read_text()
                for key,value in zip(("Breast","Butt","Abdomen","Thighs","Calves","SOSTNG"),(163,129,76,178,151,125)):
                    assert key+"Jiggle=100" in text
                    text=text.replace(key+"Jiggle=100",key+"Jiggle="+str(value))
                ini.write_text(text)
            dst=folder/("updated-"+str(custom))
            shutil.copytree(folder/str(custom),dst)
            migrated=stage(current_root,current_xml,dst,custom)
            subprocess.run([new.with_name("checks.exe"),"--migrate",migrated],check=True)
            assert (migrated/"KineticRig.ini").read_bytes()==ini.read_bytes()
            (migrated/"KineticRig.ini").rename(migrated/"previous.ini")
            saved=ConfigParser()
            saved.read(migrated/"KineticRig/User.ini")
            assert saved["Tuning"]["TuningVersion"]=="0.9.7"
            sliders=[int(saved["Regions"][key+"Jiggle"]) for key in ("Breast","Butt","Abdomen","Thighs","Calves","SOSTNG")]
            assert sliders==([163,117,76,16,13,73] if custom else [100,74,100,9,9,58]),sliders
            for fps in (30,60,120):
                trace=folder/"motion.bin"
                trace.write_bytes(b"".join(struct.pack("<fff",0,0,.65*math.sin(4*math.pi*i/fps)) for i in range(6*fps)))
                def run(exe,root,installation):
                    out=folder/"poses.bin"
                    subprocess.run([exe,root/"core/SKSE/Plugins",installation,trace,out,str(fps)],check=True)
                    poses,angles,extras=[Path(str(out)+suffix).read_bytes() for suffix in ("",".angles",".extra")]
                    # Exclude the hip at each actor weight. All breast and belly bytes should agree.
                    same=b"".join(data[i:i+36]+data[i+48:i+60] for data in (poses,angles) for i in range(0,len(data),60))
                    rows=[p[24:27]+e for p,e in zip(struct.iter_unpack("45f",poses),struct.iter_unpack("27f",extras))]
                    assert len(rows)==6*fps
                    rms=[math.sqrt(sum(x*x for row in rows[3*fps:5*fps] for x in row[a:b])/(2*fps))
                         for a,b in ((0,3),(3,6),(6,9),(9,30))]
                    return same,rms
                before,old_rms=run(old,folder,selected)
                after,new_rms=run(new,current_root,migrated)
                assert before==after and before
                errors=[round(100*(b/a-1),2) for a,b in zip(old_rms,new_rms)]
                print(version,custom,fps,"hip/thigh/calf/combined helper RMS change (%)",errors,flush=True)
                assert max(map(abs,errors))<5
