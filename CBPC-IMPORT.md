# Import CBPC motion in Kinetic Rig 0.9.15

Open **SKSE Menu Framework → Kinetic Rig → Preset preview → Import CBPC** after loading a save. In VR open **Presets**. If the button is missing, check that the winning DLL is the 0.9.15 build with **CBPC import** in the startup line of KineticRig.log.

## Choose the source files

Keep **cbp.dll disabled**. Kinetic Rig checks both loaded modules and the game's virtual SKSE/Plugins directory. The importer reads text and leaves the originals unchanged.

1. For a single preset or a disabled mod, copy its **CBPConfig** and **CBPCMasterConfig** text files into a personal mod under `SKSE/Plugins/KineticRig/Import/`. Include any base files it depends on. Choose **Scan KineticRig/Import**.
2. If the text files are already visible directly under `Data/SKSE/Plugins/`, choose **Scan SKSE/Plugins**. This uses the files your mod manager presents to Skyrim.
3. Resume play if the menu says it is waiting. Review the counts and names. KineticRig.log lists inputs and skipped files. Each scan reads one directory, with no subfolders, and accepts names starting with either prefix and ending in .txt or .ini. When several files set the same value, the last filename in alphabetical order wins. Use a separate folder for one coherent set if you see unexpected duplicates.

## CBPC Equipment Physics 1.3.0

1. Install the equipment mod's **Loose** or **Tight** settings and the placements you use. Keep the corresponding skeleton and equipment display setup. Leave cbp.dll disabled.
2. Choose **Scan SKSE/Plugins**. Check individual **Equipment** rows or click **Select all equipment**. Rows marked **(player)** follow the original IsPlayer() restriction. Choose any other hair or gear nodes you want to keep in the same selection.
3. Click **Enable selected attachments**. Resume play, equip a weapon and walk with it sheathed. Check the active, absent and empty mount counts. Unused placement nodes wait until they carry geometry. A mod using a different skeleton branch needs a matching mapping.

The converter supports the supplied MOV weapon, shield, bow, bolt and quiver mounts. It approximates stiffness, damping, rotation and travel while keeping the existing equipment position at rest. Importing a different variant creates a fresh selection. Leave any items managed by another equipment physics engine unchecked.

## Shape Physics 1.2.0

For a fixed preset, copy selected **CBPCBounceinterpolationconfig_Shape** files from the Shape Physics 3BA option into an otherwise empty `SKSE/Plugins/KineticRig/Import/` directory. Choose one Unified profile or one file per region. For example, combine **ShapeSmartChestBody100** and **ShapeSmartGlutesBody100** with the matching thighs and abdomen files. Choose **Scan KineticRig/Import**, review the regions and preview the body preset. Overlapping values are rejected. Some profiles supply only amplitude, leaving the installed spring settings in use.

The main Plugins scan ignores this library because it contains many alternatives for each region. The converter captures the selected settings once. It does not follow the Shape Physics MCM's live interpolation, perform automatic outfit switching or provide CBPC's script API. Use the [SMP handoff](REFERENCE.md#shape-physics-gt-softbody-and-ostim) for supported SMP setups.

## Choose what to apply

**Body motion** — Uncheck any groups you want to leave at their installed values. For example, keep just Hips, Legs.Thigh and Legs.Calf checked to preserve your installed breast response. Choose **Import and preview body**. Kinetic Rig creates a new file such as `Presets/Imported/CBPC-001.ini` under `SKSE/Plugins/KineticRig/`. Try walking and stopping. Choose **Save preview for player** or **Revert preview**. Reverting leaves the INI available for later use. You can also use it in [assignments](PROFILES.md#actor-assignments). Normal armor, ownership and conditional rules still apply.

**Hair, clothing and accessories** — Check only the named nodes you want Kinetic Rig to drive. Choose **Enable selected attachments**. This applies to all eligible actors with matching nodes and persists immediately. Each activation creates a new file under `Attachments/` and replaces the active selection in the Import section of KineticRig/User.ini. Choose all desired nodes together, up to 64. To turn this off, reopen **Import CBPC** and choose **Disable imported attachments**. Reopen and scan again if you also want a body preset.

In MO2, check Overwrite for generated INIs. Keep them with your personal settings when upgrading. The game uses the generated files after import. Rescan and import again to pick up changes to the originals.

## When an item stays still

| Item setup | What to check |
| --- | --- |
| Separate CBPC hair, skirt, cape, jewelry or other accessory bones | A CBPCMasterConfig file must map the actual skeleton node to an alias in **[ConfigMap]**. A CBPConfig file must define motion for that alias. Equip the item and check the active and absent counts in Preset preview. Look for **Imported attachments** and the bound names in KineticRig.log. |
| Clothing weighted to the body | Check body motion in ordinary clothes. An outfit needs weights on the moving bones. Covered medium and heavy armor default to Off. [Override the specific outfit](MOTION-PREVIEW.md#assign-a-preset-to-an-armor-from-a-specific-mod) if appropriate. Separate imported attachment nodes stay independent of the armor table. |
| SMP hair or cloth | Keep the item's SMP engine, mesh and XML installed. Leave its nodes unchecked. The importer cannot detect individual SMP ownership. DynamicHairPhysics.dll reserves all recognized hair nodes when loaded. |
| Item disappears during a Native 3BA switch | Check the reported slot and choose a free collision armor slot. See [Native 3BA](NATIVE-3BA.md) for reset behavior. |

For example, a mod might contain this pair of files. These names are illustrative and must match the mesh.

`CBPCMasterConfig_Gear.txt`

    [ConfigMap]
    Hair01=HairSpring=IsFemale()
    Skirt 01=ClothSpring
    L Earring=CharmSpring

`CBPConfig_Gear.txt`

    HairSpring.stiffness 0.03
    HairSpring.damping 0.045
    HairSpring.linearX 0.7 0.3
    ClothSpring.stiffness 0.04
    ClothSpring.linearY 0.45
    CharmSpring.stiffness 0.06
    CharmSpring.rotationalZ 0.04

Only recognizable secondary names are offered. The mesh must expose an actual node. A texture, a mesh name, an XML constraint or a collision sphere alone cannot create a moving bone. If a mod is missed, report its name and version, the matching ConfigMap and motion lines, the active and absent counts, and whether changing 3BA modes matters.

## Conversion limits

Kinetic Rig estimates spring frequency, damping, nonlinear stiffness, linear and rotational gains, cross-axis spread, travel, amplitude and gravity from supported values. A pair runs from CBPC's weight 100 then 0 to Kinetic Rig's 0 then 100. A single value applies to both ends. The result depends on the installed rig and sliders. A pair of bones shares one response, preferring left over right and front thigh over rear. The body converter covers the single and three-part chest, hips, abdomen, thighs and calves.

In v0.9.15, **Rig options → Crowd performance** controls attachment rates and the shared bone limit. Clothes weighted to existing body bones need no extra imports. Leave FSMP-controlled nodes out of the selection. See [crowd performance](REFERENCE.md#crowd-performance) for priority and fallback behavior.

Imported attachments use bounded springs without collision geometry. Complex cloth constraints, hair strand simulation, script calls, collision definitions, SOS/TNG settings, armor multipliers and automatic preset switching are outside the conversion. Files with Conditions are skipped. Attachment mappings accept unrestricted nodes, IsPlayer(), IsFemale(), IsMale() and NOT IsFemale(). More complex mapping conditions are skipped. Use the original engine for items that rely on features the importer cannot reproduce.
