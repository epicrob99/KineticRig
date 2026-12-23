"""Analyze or bake an FSMP XML without modifying the source, Python 3.10+."""
import argparse
import configparser
from copy import deepcopy
import json
import math
from pathlib import Path
import re
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZIP_DEFLATED

ROOT=Path(__file__).resolve().parent
STOCK=ROOT/'SmpStock.json'
if not STOCK.exists():
    STOCK=ROOT.parent/'migration/SmpStock.json'
PARAMS=('weight','gravity','range','stiffness','damping')
ZONES={'breasts':('breast','pec '),'butt':('butt',),'belly':('belly',),'legs':('thigh','calf'),
       'genitals':('genital','schlong','scrotum','testicle'),'vagina':('vagina','pussy','clitoral'),
       'hands':('hand','forearm','finger')}

def boolean(value):
    return configparser.ConfigParser.BOOLEAN_STATES[str(value).lower()]

def catalog(folder):
    data=json.loads(STOCK.read_text())
    if folder:
        for sub in ('Presets','UserPresets'):
            for f in sorted((folder/sub).rglob('*.txt')):
                doc=configparser.ConfigParser(interpolation=None,inline_comment_prefixes=(';','#'),strict=False)
                doc.read_string('[meta]\n'+f.read_text(encoding='utf-8-sig'))
                if doc['meta'].get('format')!='2':
                    continue
                region=doc['meta']['region'].lower()
                name=doc['meta']['name'].lower()
                data[region+'/'+name]=dict(next((doc[s] for s in doc.sections() if s.lower()=='smp'),{}))
    return data

def settings(folder,actor,selections,adjust):
    presets=catalog(folder)
    choices={}
    tweaks={}
    if actor and folder and (folder/'ManagedNPCs.json').exists():
        record=json.loads((folder/'ManagedNPCs.json').read_text(encoding='utf-8-sig'))['npcs'].get(actor,{})
        for section in ['presets','smpPresets']:
            choices.update({k.lower():v.lower() for k,v in record.get(section,{}).items() if v})
        tweaks={k.lower():{f[3:].lower():v for f,v in values.items() if f.lower().startswith('smp')}
                for k,values in record.get('tweaks',{}).items()}
    for selection in selections:
        k,v=selection.lower().split('=',1)
        choices[k]=v
    for item in adjust:
        field,v=item.lower().split('=',1)
        region,key=field.split('.',1)
        if key not in (*PARAMS,'frozen'):
            raise ValueError('Unknown adjustment '+key)
        tweaks.setdefault(region,{})[key]=v
        choices.setdefault(region,'normal')
    result={}
    for region,name in choices.items():
        key=region+'/'+name
        if region not in ZONES or key not in presets:
            raise ValueError('Unknown region or preset '+key)
        values=presets[key]
        mult=tweaks.get(region,{})
        factors={k:float(values.get(k,1))*float(mult.get(k,1)) for k in PARAMS}
        if any(not (0<=v<=10) for v in factors.values()):
            raise ValueError('SMP multiplier outside 0 to 10')
        factors['frozen']=boolean(values.get('frozen',False)) or boolean(mult.get('frozen',False))
        result[region]=factors
    return result

def edit(data,options):
    if len(data)>16*1024*1024 or b'<!DOCTYPE' in data.upper() or b'\0' in data:
        raise ValueError('Expected UTF-8 XML without a DTD, up to 16 MiB')
    root=ET.fromstring(data,parser=ET.XMLParser(target=ET.TreeBuilder(insert_comments=True)))
    if root.tag!='system':
        raise ValueError('Expected FSMP system')
    def match(name):
        name=name.lower()
        return next((r for r,parts in ZONES.items() if r in options and any(t in name for t in parts)),None)
    def val(v):
        if not math.isfinite(v):
            raise ValueError('Invalid XML number')
        return format(v,'.8g')
    defaults={}
    counts={}
    changed=0
    for element in root.iter():
        tag=element.tag
        if tag in ('bone-default','generic-constraint-default'):
            defaults[tag[:-8]]={c.tag:c for c in element if isinstance(c.tag,str)}
            continue
        if tag not in ('bone','generic-constraint'):
            continue
        zone=match(element.get('name','')) if tag=='bone' else match(element.get('bodyA','')) or match(element.get('bodyB',''))
        if not zone:
            continue
        f=options[zone]
        counts[zone]=counts.get(zone,0)+1
        inherited=defaults.get(tag,{})
        if tag=='bone':
            mass=element.find('mass')
            if mass is None:
                mass=inherited.get('mass')
            if mass is None or float(mass.text or '0')<=0:
                continue
            keys=['mass','linearDamping','angularDamping','gravity-factor']
        else:
            keys=[a+b for a in ('linear','angular') for b in ('LowerLimit','UpperLimit','Stiffness','Damping')]
        for key in keys:
            prop=element.find(key)
            missing=prop is None
            if missing:
                prop=deepcopy(inherited.get(key))
                if prop is None:
                    if key!='gravity-factor':
                        continue
                    prop=ET.Element(key)
                    prop.text='1'
            before=ET.tostring(prop)
            if tag=='bone':
                x=float(prop.text)
                if key=='mass':
                    value=0 if f['frozen'] else x*f['weight']
                elif key=='gravity-factor':
                    value=x*f['gravity']
                else:
                    value=max(0,min(.999,1-(1-x)/max(.05,f['damping']))) if f['damping']!=1 else x
                if value!=x:
                    prop.text=val(value)
            else:
                factor=f['range' if key.endswith('Limit') else 'stiffness' if key.endswith('Stiffness') else 'damping']
                if factor!=1:
                    for axis in 'xyz':
                        if axis in prop.attrib:
                            prop.set(axis,val(float(prop.get(axis))*factor))
            if before!=ET.tostring(prop):
                if missing:
                    element.append(prop)
                changed+=1
    return ET.tostring(root,encoding='utf-8',xml_declaration=True),counts,changed

def bake(xml,source,output,options,actor):
    payload,counts,changed=edit(xml.read_bytes(),options)
    print('Matched bones and joints by region',counts,'Changed properties',changed)
    if not output:
        return
    if not changed:
        raise ValueError('No applicable edits. Check the XML, names and presets.')
    source=source.replace('/','\\')
    if not re.fullmatch(r'(?i)(meshes|skse)\\[^:|<>"\t\r\n]+\.xml',source) or '..' in source:
        raise ValueError('Specify the original XML path relative to Data')
    dest=source
    if actor:
        if actor!='Player' and not re.fullmatch(r'(?i)[^|;:=/\\\t\r\n]+\.es[mpl]\|(?:0x)?[0-9a-f]{1,6}',actor):
            raise ValueError('Use Player or a plugin|local reference ID')
        if not re.fullmatch('[a-zA-Z0-9_-]{1,64}',output.stem):
            raise ValueError('Use a unique, simple output name for each actor and XML')
        dest='SKSE\\Plugins\\KineticRig\\SMP\\'+output.stem+'.xml'
    with ZipFile(output,'x',compression=ZIP_DEFLATED) as z:
        z.writestr(dest.replace('\\','/'),payload)
        if actor:
            z.writestr(dest[:-4].replace('\\','/')+'.krmap',actor+'\n'+source+'\n')

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('xml',type=Path)
    cli.add_argument('--input',type=Path,help='Copied NBCPP data folder')
    cli.add_argument('--actor',help='Player or Plugin.esp|localRefID. Omit for a global override')
    cli.add_argument('--preset',action='append',default=[],help='Region=Name')
    cli.add_argument('--adjust',action='append',default=[],help='Region.Parameter=multiplier')
    cli.add_argument('--source',default='',help='Original XML path relative to Data')
    cli.add_argument('--output',type=Path,help='New mod ZIP. Omit to inspect only')
    args=cli.parse_args()
    opt=settings(args.input,args.actor,args.preset,args.adjust)
    if not opt and not args.output:
        opt={k:dict.fromkeys(PARAMS,1.)|{'frozen':False} for k in ZONES}
    bake(args.xml,args.source,args.output,opt,args.actor)
