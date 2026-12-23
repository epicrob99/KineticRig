from pathlib import Path
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET
from zipfile import ZipFile
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from smp_lab import catalog,settings,edit,bake

xml=b'''<system>
  <bone-default><mass>2</mass><linearDamping>0.55</linearDamping></bone-default>
  <bone name="NPC L Breast"/>
  <bone name="NPC R Butt"/>
  <bone name="NPC L Breast01"><mass>0</mass></bone>
  <generic-constraint-default><linearStiffness x="4" y="2" z="1"/></generic-constraint-default>
  <generic-constraint bodyA="NPC L Breast" bodyB="NPC Spine"><angularLowerLimit x="-1" y="0" z="1"/></generic-constraint>
</system>'''
assert len(catalog(None))==60
with TemporaryDirectory() as tmp:
    folder=Path(tmp)
    (folder/'ManagedNPCs.json').write_text('''{"npcs":{"Player":{"presets":{"Breasts":"Normal"},
       "smpPresets":{"Breasts":"Local"},"tweaks":{"Breasts":{"smpWeight":1.2}}}}}''')
    (folder/'UserPresets').mkdir()
    (folder/'UserPresets/Local.txt').write_text('Format=2\nRegion=Breasts\nName=Local\n[SMP]\nWeight=1.5\nStiffness=2\nGravity=0.75\nDamping=1.5')
    opt=settings(folder,'Player',[],['Breasts.Range=0.5'])
    result,_,changed=edit(xml,opt)
    root=ET.fromstring(result)
    left,other,parent=root.findall('bone')
    assert changed==5 and float(left.findtext('mass'))==3.6 and left.findtext('gravity-factor')=='0.75'
    assert float(left.findtext('linearDamping'))==.7 and len(other)==0 and parent.findtext('mass')=='0'
    assert root.find('generic-constraint/linearStiffness').get('x')=='8'
    assert root.find('generic-constraint/angularLowerLimit').get('x')=='-0.5'
    f=folder/'Base.xml'
    f.write_bytes(xml)
    out=folder/'Chest.zip'
    bake(f,r'SKSE\Plugins\Base.xml',out,opt,'Player')
    with ZipFile(out) as z:
        assert len(z.namelist())==2
        assert z.read('SKSE/Plugins/KineticRig/SMP/Chest.krmap')==b'Player\nSKSE\\Plugins\\Base.xml\n'
        assert z.read('SKSE/Plugins/KineticRig/SMP/Chest.xml')==result
    assert f.read_bytes()==xml
    for archive in Path('.').glob('NBCPP 202114*.zip'):
        with ZipFile(archive) as z:
            sample=z.read(next(k for k in z.namelist() if 'Stable_6of6.xml' in k))
            edited,_,props=edit(sample,settings(None,None,['Genitals=Heavy'],[]))
            assert props>0 and ET.fromstring(edited).tag=='system'
    print('PASS SMP defaults, assignments, overrides, custom tuning, per-actor map and native XML')
