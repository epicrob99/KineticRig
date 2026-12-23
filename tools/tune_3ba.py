"""Generate shared defaults, conditional tuning pages and optional integration for Kinetic Rig."""
from pathlib import Path
import json
import sys
import xml.etree.ElementTree as ET

# Each row is Hz XYZ, damping ratios XYZ, gains XYZ, quadratic XYZ,
# velocity drag, equilibrium drop and rest trim range. The second 15
# entries repeat this structure for independent rotation. Gains use the
# output axes, while spring coefficients use the incoming motion axes.
FITS = json.loads(Path(__file__).with_name("3ba-response.json").read_text())
REGIONS = {"Breasts": ("Chest.Base", "Chest.Center", "Chest.Tip"),
           "Butt": ("Hips",), "Belly": ("Abdomen",),
           "Thighs": ("Legs.Thigh",), "Calves": ("Legs.Calf",),
           "SOSTNG": ("Addon.Proximal", "Addon.Middle", "Addon.Distal", "Addon.Secondary")}
# Preserve each group's authored inertia at level four. Sag uses skeleton units.
EXTRA = {"Legs.Thigh": (.54, .18), "Legs.Calf": (.44, .10),
         "Addon.Proximal": (.23, .015), "Addon.Middle": (.28, .022),
         "Addon.Distal": (.32, .030), "Addon.Secondary": (.40, .09)}
BOUNCE = (1.75, 1.50, 1.25, 1., .80, .60, .40)
DEFAULT_LEVEL = 3
SIZES = ("Off", "Small", "Medium", "Large", "Extra large")
LEVELS = ("Very jiggly", "Jiggly", "Soft", "Medium", "Supported", "Snug", "Firm")
CHEST = (("Soft", 1, 1), ("Soft", .7, 1), ("Realistic", .7, .7),
         ("Realistic", .4, .7), ("Elastic", .4, .7), ("Elastic", .4, .4), ("Elastic", .1, .1))
OTHER = (("Soft", 1), ("Soft", .75), ("Soft", .5), ("Blend", .6),
         ("Elastic", 1), ("Elastic", .75), ("Elastic", .5))
BELLY = OTHER[:3] + (("Elastic", 1), ("Elastic", .83), ("Elastic", .66), ("Elastic", .5))
CHEST_TEXT = ("Very Softness D to D", "Very Softness C to D", "Realistic C to C",
              "Realistic B to C", "Elasticity B to C", "Elasticity B to B", "Elasticity A to A")
OTHER_TEXT = ("Very Soft, big", "Between big and small Very Soft", "Very Soft, small",
              "Transition from Very Soft to Elastic", "Elastic, big",
              "Between big and small Elastic", "Elastic, small")
# Limits are in local skeleton units. Keep headroom for static load and contact.
LIMITS = {"Chest.Base": (2.5, 2.4, 3.8), "Chest.Center": (2.5, 2.4, 3.6),
          "Chest.Tip": (2.2, 2.1, 3), "Hips": (3, 3, 3.4), "Abdomen": (3, 1, 3)}


def fmt(values):
    return ",".join(f"{v:.5g}" for v in values)


def response(group, level, override=None):
    chest = group.startswith("Chest.")
    if chest:
        family, low, high = override or CHEST[level]
    else:
        family, low = (BELLY if group=="Abdomen" else OTHER)[level]
        high = low
    if family == "Blend":
        row = [(x+y)/2 for x,y in zip(FITS["Soft"][group], FITS["Elastic"][group])]
    else:
        row = FITS[family][group]
    hz, damp, gain, curve = (row[i:i+3] for i in range(0, 12, 3))
    limits = LIMITS[group]
    upper = (3, 3, 1.55) if group=="Hips" else limits
    # The soft base joint reaches its downward rotation stop under load.
    down = {"Chest.Base": 1.84, "Chest.Center": 2.32, "Chest.Tip": 2.1}.get(group, 2.75) if family=="Soft" else 2.75
    spin = row[15:]
    # Increase acceleration response without scaling gravity or contact. The
    # soft hip profiles already approach their travel stops near 2 Hz.
    inertia = (1.1 if level < 3 else 1.35) if group == "Hips" else 1
    return [f"FrequencyHz={fmt(hz)}", f"DampingRatio={fmt(damp)}",
            f"LinearGain={fmt(gain)}", f"Quadratic={fmt(curve)}",
            f"Inertia={inertia}", "DriveSmoothingMs=0", f"VelocityDrag={row[12]}",
            f"SagScale={row[13]}", f"SagTrimRange={row[14]}", f"Motion={low} | {high}",
            f"AngularHz={fmt(spin[:3])}", f"AngularDampingRatio={fmt(spin[3:6])}",
            f"RotationGain={fmt(spin[6:9])}", f"AngularQuadratic={fmt(spin[9:12])}",
            f"AngularVelocityDrag={spin[12]}", f"AngularSagScale={spin[13]}",
            f"AngularTrimRange={spin[14]}", f"MirrorYaw={int(group!='Abdomen')}",
            f"MinRotation=-2.75,-2.75,-{down}", "MaxRotation=2.75", "AngularContact=0.2",
            f"MinOffset={fmt([-v for v in limits])}",
            f"MaxOffset={fmt(upper)}"]


def profile(region, gravity, index, override=None):
    if region=="SOSTNG" and not gravity and index==len(LEVELS):
        return "[Profile]\nFormat=1\nPriority=18\nAddon=SOS\n\n[Tune Addon.*]\nSimulate=0\n"
    label = SIZES[index] if gravity else LEVELS[index]
    if override:
        label = f"{override[0]}, weight 0 to 100"
    lines = [f"; {region} / {label}", "[Profile]", "Format=1", "Addon=SOS" if region=="SOSTNG" else "Sex=Female",
             "Priority=22" if override else "Priority=19" if gravity else "Priority=18"]
    for group in REGIONS[region] + (("Chest.Single",) if region=="Breasts" else ()):
        lines += ["", f"[Tune {group}]"]
        if group in EXTRA:
            inertia, drop = EXTRA[group]
            if gravity:
                lines.append(f"Sag={drop*(0, .4, 1, 1.18, 1.36)[index]:.6g}")
            else:
                lines.append(f"Inertia={inertia*BOUNCE[index]:.6g}")
        elif gravity:
            size = (0, .4, 1, 1.18, 1.36)[index]
            if group.startswith("Chest."):
                size = (0, 1, 1, 1.18, 1.36)[index]
                trim = (0, -1, 1, 1.18, 1.36)[index]
                lines.append(f"SagTrim={trim}")
            lines += [f"Sag={size}"]
        else:
            lines += response("Chest.Center" if group=="Chest.Single" else group, index, override)
    return "\n".join(lines)+"\n"


def generate(stage):
    xml = stage/"fomod/ModuleConfig.xml"
    tree = ET.parse(xml)
    ET.register_namespace("xsi", "http://www.w3.org/2001/XMLSchema-instance")
    steps = ET.SubElement(tree.getroot(), "installSteps", order="Explicit")
    first = ET.SubElement(steps, "installStep", name="Installation mode")
    groups = ET.SubElement(first, "optionalFileGroups", order="Explicit")
    group = ET.SubElement(groups, "group", name="Choose a setup", type="SelectExactlyOne")
    options = ET.SubElement(group, "plugins", order="Explicit")
    shortcuts=[]
    for mode, title in (("defaults", "Accept defaults"),
                        ("upgrade", "Translate 0.9.5 / 0.9.6 tuning"), ("custom", "Custom")):
        option = ET.SubElement(options, "plugin", name=title)
        custom=mode=="custom"
        summary = {
            "defaults": "Install the full mod with Medium jiggle, Medium breast gravity and no added gravity elsewhere.",
            "upgrade": (
                "Install the full 0.9.13 mod with Medium defaults. On first launch, convert saved jiggle percentages "
                "to approximate the old movement. Other settings carry over. If you previously chose custom installer levels, "
                "use Custom and reselect them for a closer match. Reselect your integration on the last screen.\n\n"
                "Back up SKSE/Plugins/KineticRig.ini before updating. In MO2 choose Merge into the same mod. "
                "If your manager removes the file, restore it at that path before launching. "
                "The game needs the file to read your values."),
            "custom": "Choose gravity and bounciness separately for breasts, butt, belly, thighs, calves and SOS/TNG. "
                      "For an upgrade, preserve SKSE/Plugins/KineticRig.ini and choose your previous levels."
        }[mode]
        ET.SubElement(option, "description").text = summary + (
            "\n\nAll options convert older settings automatically and keep versioned 0.9.7 settings. "
            "Menu edits save to SKSE/Plugins/KineticRig/User.ini. Use SKSE Menu Framework 3 under Kinetic Rig > Motion sliders."
            "\n\nIncludes 48 Motion presets. Import saved NBCPP data via Preset preview > Import NBCPP without either external physics plugin. For optional CBPC text import, keep cbp.dll disabled and open Preset preview > Import CBPC. "
            "See Data/KineticRig/CBPC-IMPORT.md. Put native preset INIs in Data/SKSE/Plugins/KineticRig/Presets/ (subfolders allowed). "
            "Put matching rules directly in Data/SKSE/Plugins/KineticRig/Assignments/.")
        files=ET.SubElement(option,"files")
        ET.SubElement(files,"folder",source="core",destination="")
        if not custom:
            shortcuts.append(files)
        flags = ET.SubElement(option, "conditionFlags")
        ET.SubElement(flags, "flag", name="MotionSetup").text = mode
        ET.SubElement(ET.SubElement(option, "typeDescriptor"), "type",
                      name="Recommended" if mode=="defaults" else "Optional")
    for gravity, page in [(True, "Gravity by size"), (False, "Bounciness")]:
        step = ET.SubElement(steps, "installStep", name=page)
        visible = ET.SubElement(step, "visible", operator="And")
        ET.SubElement(visible, "flagDependency", flag="MotionSetup", value="custom")
        groups = ET.SubElement(step, "optionalFileGroups", order="Explicit")
        kind = "Gravity" if gravity else "Jiggle"
        for region in REGIONS:
            chest = region=="Breasts"
            addon = region=="SOSTNG"
            title = "SOS/TNG" if addon else region
            group = ET.SubElement(groups, "group", name=title, type="SelectExactlyOne")
            plugins = ET.SubElement(group, "plugins", order="Explicit")
            default = (2 if chest else 0) if gravity else DEFAULT_LEVEL
            labels = SIZES if gravity else LEVELS + (("Disabled",) if addon else ())
            for index, label in enumerate(labels):
                if gravity:
                    name = label
                    desc = ("No additional downward pull. Jiggle stays active.",
                            "Light downward pull for a smaller shape.",
                            "Standard pull for a medium shape.",
                            "More drop for a fuller shape.",
                            "Strongest drop for a very full shape.")[index]
                elif label=="Disabled":
                    name = label
                    desc = "Leave SOS/TNG motion to another mod. This also disables added gravity for this region."
                else:
                    name = f"{index+1}. {label}"
                    if region in ("Thighs", "Calves", "SOSTNG"):
                        desc = f"{BOUNCE[index]:.0%} of the standard movement input."
                    else:
                        text = (CHEST_TEXT if chest else OTHER_TEXT)[index]
                        if region=="Belly" and 3<=index<=5:
                            text = ("Elastic, big", "Elastic, moderately big", "Elastic, moderately small")[index-3]
                        desc = "Motion style — " + text + "."
                        if chest:
                            desc += " The two letters describe low and high actor weight."
                plugin = ET.SubElement(plugins, "plugin", name=name)
                scope = ("Requires a compatible adult SOS/TNG mesh and helper skeleton. No provider is installed."
                         if addon else "Applies to female rigs with matching bones.")
                ET.SubElement(plugin, "description").text = f"{title}. {desc} {scope}"
                key = f"choices/{region}/{kind}/{index+1}"
                folder = stage/key/"SKSE/Plugins/KineticRig/Rigs"
                folder.mkdir(parents=True, exist_ok=True)
                number = 19 if gravity else 18
                (folder/f"{number}-Motion-{region}-{kind}.ini").write_text(
                    profile(region, gravity, index), encoding="ascii")
                ET.SubElement(ET.SubElement(plugin, "files"), "folder", source=key, destination="")
                if index==default:
                    # The shortcut and the recommended custom choices share the exact files.
                    for files in shortcuts:
                        ET.SubElement(files, "folder", source=key, destination="", priority="10")
                ET.SubElement(ET.SubElement(plugin, "typeDescriptor"), "type",
                              name="Recommended" if index==default else "Optional")
    step = ET.SubElement(steps, "installStep", name="Native 3BA Integration")
    groups = ET.SubElement(step, "optionalFileGroups", order="Explicit")
    group = ET.SubElement(groups, "group", name="3BA controls and SMP switching", type="SelectExactlyOne")
    options = ET.SubElement(group, "plugins", order="Explicit")
    choices = [
        ("Standard physics only", "Keep existing body scripts. Choose this without CBBE 3BA 2.48 or SKSE Menu Framework 3. The original 3BA switch scripts cannot control Kinetic Rig.", None),
        ("Native 3BA Integration", "Replace 3BA MCM with Kinetic Rig / Native 3BA. Requires 3BBB.esp from 3BA 2.48 and SKSE Menu Framework 3. Detect OBody automatically. Allow these scripts to win conflicts. Back up your save first.", 0),
        ("Native 3BA + OBody Collision Physics Fix", "Choose this with 3BA With Obody Collision Physics Fix 0.0.2. Includes native controls and requests the SMP reset after collision armor changes even if OBody is not detected. Use after 3BA and the fix. Requires SKSE Menu Framework 3. Back up your save first.", 1),
    ]
    for name, desc, force in choices:
        plugin = ET.SubElement(options, "plugin", name=name)
        ET.SubElement(plugin, "description").text = desc + " For VR menus install SKSE Menu Framework 3 and ImGui VR Helper. Choose Kinetic Rig in Quick Select."
        section = ET.SubElement(plugin, "files")
        if force is not None:
            ET.SubElement(section, "folder", source="native/Scripts", destination="Scripts")
            folder = f"native/mode{force}"
            target = stage/folder/"SKSE/Plugins/KineticRig"
            target.mkdir(parents=True, exist_ok=True)
            (target/"Native3BA.ini").write_text(f"[Native3BA]\nForceOBodyFix={force}\n", encoding="ascii")
            ET.SubElement(section, "folder", source=folder, destination="")
        ET.SubElement(ET.SubElement(plugin, "typeDescriptor"), "type",
                      name="Recommended" if force is None else "Optional")
    ET.indent(tree, space="  ")
    # Nexus XmlScriptType removes only double-quoted encoding attributes
    # before re-encoding to UTF-16. ElementTree's default uses single quotes.
    with xml.open("wb") as out:
        out.write(b'<?xml version="1.0" encoding="utf-8"?>\n')
        tree.write(out, encoding="utf-8", xml_declaration=False)


def presets(stage):
    # Indexed on every installer route. No assignment is created.
    root = stage/"core/SKSE/Plugins/KineticRig/Presets/Motion"
    weights = dict(A=.1, B=.4, C=.7, D=1.)
    for name, family in (("VerySoft", "Soft"), ("Realistic", "Realistic"), ("Elasticity", "Elastic")):
        (root/name).mkdir(parents=True, exist_ok=True)
        for left, low in weights.items():
            for right, high in weights.items():
                target = root/name/f"{left}-{right}.ini"
                target.write_bytes(profile("Breasts", False, 0, (family, low, high)).encode("ascii"))


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
    presets(Path(sys.argv[1]))
