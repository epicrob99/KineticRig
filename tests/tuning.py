"""Validate installed combinations, with actual Kinetic Rig host replays."""
import itertools
import math
import shutil
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path


def motion(fps=60):
    # Settle, then vary cadence independently on all axes and stop abruptly.
    for frame in range(10*fps):
        t = frame/fps-3
        if 0 <= t < 5:
            yield (.19*math.sin(2*math.pi*1.6*t),
                   .15*math.sin(2*math.pi*2.4*t),
                   .37*math.sin(2*math.pi*(1.1*t+.3*t*t)))
        else:
            yield (0., 0., 0.)


def install(package, directory):
    with zipfile.ZipFile(package) as z:
        xml = ET.fromstring(z.read("fomod/ModuleConfig.xml"))
        assert xml.find("./requiredInstallFiles") is None
        assert xml.find("./conditionalFileInstalls") is None
        assert not any(n.lower().endswith(("/skse/plugins/kineticrig.ini","/skse/plugins/kineticrig/user.ini")) for n in z.namelist())
        z.extractall(directory)
    groups = []
    assert xml.findtext("moduleName")=="Kinetic Rig 0.9.13"
    assert ET.parse(directory/"fomod/info.xml").findtext("Version")=="0.9.13"
    pages=xml.findall("./installSteps/installStep")
    assert [p.get("name") for p in pages]==["Installation mode","Gravity by size","Bounciness","Native 3BA Integration"]
    assert pages[0].find("visible") is None and pages[-1].find("visible") is None
    assert all("3ba" not in ET.tostring(page, encoding="unicode").lower() for page in pages[:3])
    all_groups=list(xml.iter("group"))
    assert len(all_groups)==14 and all(g.get("type")=="SelectExactlyOne" for g in all_groups)
    first=all_groups[0].findall("plugins/plugin")
    assert [p.get("name") for p in first]==["Accept defaults","Translate 0.9.5 / 0.9.6 tuning","Custom"]
    assert [p.find("typeDescriptor/type").get("name") for p in first]==["Recommended","Optional","Optional"]
    assert [f.get("source") for f in first[2].findall("files/folder")]==["core"]
    for branch,expected in zip(first,([0,3],[0,3],[0,1,2,3])):
        flags={f.get("name"):f.text for f in branch.findall("conditionFlags/flag")}
        visible=[]
        for i,page in enumerate(pages):
            if i in (1,2):
                assert page.find("visible").get("operator")=="And"
            if all(flags.get(f.get("flag"))==f.get("value") for f in page.findall("visible/flagDependency")):
                visible.append(i)
        assert visible==expected
    upgrade=first[1]
    assert "Merge" in upgrade.findtext("description") and "KineticRig.ini" in upgrade.findtext("description")
    assert [f.attrib for f in upgrade.findall("files/folder")]==[f.attrib for f in first[0].findall("files/folder")]
    assert not upgrade.findall("files/file")
    print("PASS translation option installs the complete mod and offers integration")
    names=["Breasts","Butt","Belly","Thighs","Calves","SOS/TNG"]
    for page in pages[1:3]:
        assert [g.get("name") for g in page.iter("group")]==names
    recommended=[]
    choices = all_groups[-1].findall("plugins/plugin")
    assert len(choices)==3 and len(choices[0].find("files"))==0
    assert choices[0].find("typeDescriptor/type").get("name")=="Recommended"
    assert [p.name for p in (directory/"core/Scripts").glob("*.pex")]==["KineticRigNative.pex"]
    for mode,choice in enumerate(choices[1:]):
        selected = directory/("native-test"+str(mode))
        for folder in choice.findall("files/folder"):
            shutil.copytree(directory/folder.get("source"), selected/folder.get("destination"), dirs_exist_ok=True)
        assert {f.stem for f in (selected/"Scripts").glob("*.pex")} == {
            "MusActorPhysicsAlias","Mus3BAddonMCM","Mus3BPhysicsManager","KineticRig3BA","MusSOSManagerGlobal"}
        assert f"ForceOBodyFix={mode}" in (selected/"SKSE/Plugins/KineticRig/Native3BA.ini").read_text()
        for file in (selected/"Scripts").glob("*.pex"):
            data=file.read_bytes().lower()
            assert b"cbpcpluginscript" not in data and b"ski_configbase" not in data
    for i, group in enumerate(all_groups[1:-1]):
        assert group.get("type") == "SelectExactlyOne"
        choices = group.findall("plugins/plugin")
        assert len(choices) == (5 if i < 6 else 8 if i==11 else 7)
        assert sum(p.find("typeDescriptor/type").get("name") == "Recommended" for p in choices) == 1
        default=next(p for p in choices if p.find("typeDescriptor/type").get("name")=="Recommended")
        assert default.get("name")==("Medium" if i==0 else "Off" if i<6 else "4. Medium")
        recommended.append(default.find("files/folder").get("source"))
        folders = []
        for p in choices:
            f = p.find("files/folder")
            assert f.get("destination") == ""
            src = directory/f.get("source")
            files = [file.relative_to(src) for file in src.rglob("*") if file.is_file()]
            assert len(files) == 1 and files[0].suffix == ".ini"
            assert "body=" not in (src/files[0]).read_text().lower()
            if folders:
                assert (folders[0]/files[0]).exists()
            folders.append(src)
        groups.append(folders)
    assert len(groups)==12 and choices[-1].get("name")=="Disabled"
    shortcut=first[0].findall("files/folder")
    assert [f.get("source") for f in shortcut]==["core"]+recommended
    for f in shortcut:
        shutil.copytree(directory/f.get("source"),directory/"defaults"/f.get("destination"),dirs_exist_ok=True)
    assert len(list((directory/"defaults/SKSE/Plugins/KineticRig/Rigs").glob("1[89]-Motion-*.ini")))==12
    for target in ("defaults", "core"):
        data=directory/target
        cfg=data/"SKSE/Plugins/KineticRig"
        assert "TuningVersion=0.9.7" in (cfg/"Defaults.ini").read_text()
        assert len(list((cfg/"Presets/Motion").rglob("*.ini")))==48
        assert len(list((cfg/"Presets").rglob("*.ini")))==52
        assert {p.name for p in (cfg/"Assignments").glob("*.ini")}=={"00-Armor.ini","10-Examples.ini"}
        assert not list(cfg.rglob("*Steady.ini")) and not list(cfg.rglob("*TavernStaff.ini"))
        assert (data/"KineticRig/Examples/20-TavernStaff.ini").is_file()
        assert (data/"KineticRig/Examples/Steady/SKSE/Plugins/KineticRig/Presets/Personal/Steady.ini").is_file()
        assert (data/"KineticRig/PRESETS.txt").is_file()
        assert b"Kinetic Rig/Motion sliders" in (data/"SKSE/Plugins/KineticRig.dll").read_bytes()
    for branch in first:
        assert "SKSE Menu Framework" in branch.findtext("description")
        assert "Data/SKSE/Plugins/KineticRig/Presets/" in branch.findtext("description")
    print("PASS bundled menu fix, 52 selectable presets and isolated examples")
    print("PASS Accept defaults and Custom visibility, six medium defaults and all three integration choices")
    shutil.copytree(directory/"core", directory/"selected")
    return groups


def replay(exe, root, groups, sizes, levels, fps=60, shortcut=False):
    selected = root/("defaults" if shortcut else "selected")
    assert shortcut or len(sizes)==len(levels)==6
    for folders, index in zip(groups, sizes+levels):
        shutil.copytree(folders[index], selected, dirs_exist_ok=True)
    plugins = "SKSE/Plugins"
    rigs = selected/plugins/"KineticRig/Rigs"
    assert len(list(rigs.glob("1[89]-Motion-*.ini"))) == 12
    path, result = root/"motion.bin", root/"poses.bin"
    path.write_bytes(b"".join(struct.pack("fff", *v) for v in motion(fps)))
    disabled=bool(levels and levels[-1]==7)
    subprocess.run([exe, root/"core"/plugins, selected/plugins, path, result, str(fps)]+(["disabled"] if disabled else []), check=True)
    extra=Path(str(result)+".extra").read_bytes()
    assert len(extra)==10*fps*(2 if disabled else 9)*12
    data = result.read_bytes()
    assert len(data) == 10*fps*15*12
    return data,extra


def slider_replay(root, exe, fps):
    """Drive the installed Medium settings at walking cadence, then come to rest."""
    plugins = root/"sliders"
    shutil.copytree(root/"defaults/SKSE/Plugins", plugins, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("Motion"))
    ini = plugins/"KineticRig/User.ini"
    original = (plugins/"KineticRig/Defaults.ini").read_text()
    path, out = root/"stride.bin", root/"stride.out"
    path.write_bytes(b"".join(struct.pack("3f", 0, 0,
        .65*math.sin(4*math.pi*i/fps) if i<6*fps else 0) for i in range(9*fps)))
    reference = previous = None
    for scale in (0, 50, 100, 150, 200):
        text = original
        for key in ("Butt", "Abdomen", "Thighs", "Calves", "SOSTNG"):
            text = text.replace(f"{key}Jiggle=100", f"{key}Jiggle={scale}")
        ini.write_text(text)
        subprocess.run([exe, root/"core/SKSE/Plugins", plugins, path, out, str(fps)], check=True)
        frames = list(struct.iter_unpack("45f", out.read_bytes()))
        extra = list(struct.iter_unpack("27f", Path(str(out)+".extra").read_bytes()))
        assert len(frames)==len(extra)==9*fps
        chest = [(f[:9], f[15:24], f[30:39]) for f in frames]
        if reference is None:
            reference = chest
        assert chest == reference, "non-chest sliders changed breast response"
        # Mid-weight left butt, abdomen, front thigh, rear calf and seven helpers.
        rows = [f[24:30]+e for f,e in zip(frames,extra)]
        rms = [math.sqrt(sum(row[k]**2 for row in rows[3*fps:5*fps]
                             for k in range(i,i+3))/(2*fps)) for i in range(0,33,3)]
        assert max(abs(x) for row in rows[-fps//2:] for x in row)<.001, "failed to settle"
        if previous is None:
            assert max(rms)<1e-6
        else:
            assert all(b>a for a,b in zip(previous,rms)), (fps,scale,previous,rms)
        previous = rms
        if scale in (100,200):
            print(f"Medium {fps} Hz {scale}% RMS butt, belly, thigh, calf:",
                  *(f"{x:.5f}" for x in rms[:4]))
            assert all(lo*scale/100 < x < hi*scale/100 for x,lo,hi in
                       zip(rms, (.12,.25,.04,.019), (.22,.41,.08,.04))), (fps,scale,rms)


def validate(package, exe, turns):
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        groups = install(package, root)
        last = {}
        scores = [[] for _ in range(12)]
        default_sizes=[2,0,0,0,0,0]
        shortcut=replay(exe,root,groups,[],[],shortcut=True)
        assert replay(exe,root,groups,default_sizes,[3]*6)==shortcut
        replay(exe,root,groups,[4]*6,[3]*5+[7])
        print("PASS identical default and custom medium motion, SOS/TNG off with gravity")
        for size, level in itertools.product(range(5), range(7)):
            data,extra = replay(exe, root, groups, [size]*6, [level]*6)
            other=list(struct.iter_unpack("27f",extra))
            for i,z in enumerate(other[179][2::3]):
                if size==0:
                    assert abs(z)<1e-6
                    scores[3+i].append(sum(frame[i*3+k]**2 for frame in other[180:] for k in range(3)))
                else:
                    assert z<last[level,15+i],(size,level,i,z)
                last[level,15+i]=z
            frames = list(struct.iter_unpack("45f", data))
            if size==0:
                for region, nodes in enumerate(((0,1,2),(3,),(4,))):
                    scores[region].append(sum(frame[15*w+3*n+axis]**2 for frame in frames[180:]
                                              for w in range(3) for n in nodes for axis in range(3)))
            for k, z in enumerate(frames[179][2::3]):
                assert abs(z)<1e-6 if size==0 else z < last[level,k], (size,level,k,z)
                last[level,k] = z
        for row in scores:
            assert all(x>y for x,y in zip(row,row[1:])), row
        for fps in (30,60,120):
            slider_replay(root,exe,fps)
            replay(exe, root, groups, default_sizes, [3]*6, fps)
            replay(exe, root, groups, [4,2,1,3,0,2], [0,5,6,2,1,4], fps)
        shutil.copytree(root/"core/KineticRig/Examples/Steady/SKSE", root/"selected/SKSE", dirs_exist_ok=True)
        for sizes,levels in [(default_sizes,[3]*6),([4]*6,[0]*6),([0]*6,[6]*6)]:
            replay(exe, root, groups, sizes, levels)
            subprocess.run([turns], cwd=root/"selected", stdout=subprocess.DEVNULL, check=True)
    print("PASS 48 bundled Motion presets and three selected turn suites")
    print("PASS 210 regional pairings, three weights, mixed choices, 30/60/120 Hz, presets and four body mappings")


if __name__=="__main__":
    validate(*sys.argv[1:])

