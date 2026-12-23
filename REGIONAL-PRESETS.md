# Regional presets and saved NBCPP data

For the current editor, preview, private assignments and engine controls read [the 0.9.13 guide](ROADMAP-0913.md). The import instructions below cover the original file-based workflow.

Kinetic Rig can give one NPC a personal chest preset, a faction's leg response and the installed settings for everything else. Each region has its own winner. All simulation and assignment decisions run inside Kinetic Rig.

See the [regional editor, HIMBO and SMP instructions](PHYSICS-099.md) to create assignments or migrate optional FSMP settings.

## Try the included presets

1. Install the complete 0.9.13 FOMOD. Leave NBCPP and CBPC disabled. Keep your skeleton, body meshes and any SMP components you use.
2. Load a save with physics enabled. Open **SKSE Menu Framework → Kinetic Rig → Preset preview → Import NBCPP**. In the VR panel use **Presets**.
3. Choose **Scan saved data**, then **Save presets only**. With no personal input you should see 60 choices and zero assignment rows. The scan reads a bundled stock data file and optional personal data only when requested.
4. Resume play briefly. Choose **Load Preset → Imported → Regions-001**, pick a file, then try **Physics → Test player motion for 3 seconds** in third person. Revert the preview after testing. A player preview or saved player default takes precedence over regional assignments.

## Move an existing setup

Back up the old SKSE/Plugins/NBCPP data folder before removing the old installation. MO2 may put personal files in Overwrite or a separate output mod. Copy the **contents** into a new personal mod, preserving the following layout under Data. Include the files you have.

```text
SKSE/Plugins/KineticRig/Import/NBCPP/
    ManagedNPCs.json
    UserRules.json
    Settings.ini
    DistributeActive.ini
    Shape.ini
    Integrations.ini
    EngineOverrides.ini
    Reset.ini
    UserPresets/<region>/<name>.txt
    Presets/<region>/<name>.txt
    Rules/<pack>.json
```

The 60 defaults are included. Copy any additional preset and rule packs used in assignments. UserPresets wins over Presets, which wins over bundled data. No third-party DLL, CBPC master configuration or generated conditional CBPC files are needed. Keep the source backup outside the game.

1. Choose **Use automatic rules** if you previously loaded a single rules file. A manual rules selection suspends the imported set.
2. Open **Import NBCPP → Scan saved data**. Check the counts and KineticRig.log. Zero rows means there are no regional assignments to activate. Reset rules are separate.
3. Choose **Save presets and activate assignments**. Resume play. If testing the player, clear any saved player default and revert any active preview. Check the player status, or enable LogProfiles for NPC details.
4. Keep the generated files together in your personal mod. Check **Import-report.txt** for skipped settings and the log for unresolved plugins or records. After confirming a reload, the input copy can be removed.

Each import creates a fresh numbered folder in **Presets/Imported**. Activation also creates **Assignments/Imported/Regions-001.ini** and sets **[Import] RegionalRules** in **KineticRig/User.ini**. The number increases on subsequent imports. Only the selected set runs alongside automatic assignments. Saving presets alone leaves the current selection in place. **Import NBCPP → Disable imported rules** clears that selection and keeps the files. To restore an earlier set, put its filename under RegionalRules with the game closed.

## Size rules from Shape.ini

Include Shape.ini with your saved data and activate assignments. The importer stores enabled CBPC zones as standalone regional presets. SmallAt and LargeAt stay in game units. They are separate from the 0–100 calibration controls. ZoneThreshold sets the minimum summed bone weight for a measured vertex. Steps controls how many intervals sit between the two endpoint presets. An invalid range skips that zone and appears in the report.

For automatic ranges, Kinetic Rig compares active actors using the same measured zone and vertex cutoff. With at least five samples it uses the 10th and 90th percentiles. With fewer samples or a flat range, the midpoint gets a 15% margin in each direction. Measurements near the current step stay there until the size moves at least 0.65 steps away. The sample group changes as actors enter and leave simulation.

The optional [Fallback] entries identify a model by its path. The low and high weight variants share a key. Values follow the source order of chest, butt, belly, thighs and genital size. Use -1 to leave a zone unassigned, or 0 to 1 for a fixed blend. ForceFallback prefers a matching value over measurement. MeasureWorn chooses the slot 32 model for lookup if available. Otherwise the actor's skin model supplies the key. The lookup never opens a file named by a preset.

Kinetic Rig samples loaded geometry. The visible outfit can differ from the naked body and a morph may be missing from the renderer buffer. Covered areas or sparse weights can leave a measurement unavailable. Check **Physics → Inspect target physics** for the physical size or model fallback and the resulting blend. The default motion fallback is actor weight. Mesh fitting and collision strength continue to use Kinetic Rig settings.

## Engine and recovery settings

EngineOverrides.ini uses the same regional activation button. Each valid player or plugin-local reference gets separate engine rules. CBPC becomes KR. SMP and Off remain distinct. This leaves the actor's preset intact. Regional FSMP starts disabled so SMP requests use local motion until enabled under **Rig options**. See [regional FSMP controls](ROADMAP-0913.md). In a native assignment file, use a line like `Engine.Belly = KR | Actor:Player`. Engine rules and preset rules each select their last matching line. An explicit engine in a selected regional preset takes priority. Inherit keeps the independent engine rule.

For Reset.ini, scan and select **Import reset rules only**. Resume play. This creates a numbered Reset-001.ini under Assignments/Imported and selects it under [Import] RecoveryRules. It leaves both the automatic reset master switch and hotkeys alone. Check **Physics → Recovery and backups** to enable automatic resets. Existing User.ini event, guard and limit overrides win. Select **Import NBCPP → Use native reset rules** to remove the selection. Missing or malformed selected files suspend automatic recovery. Reset rules and regional assignments can be imported independently.

Recovery translates event delays, engine choices, scopes, guard thresholds and rate limits. Involved uses confirmed participants for OStim events and the triggering character for outfit, furniture and follower events. For events without individual actors it means player and followers. Legacy single-key shortcuts, manual actions, plugin-specific settings and notification preferences are excluded.

## Write native assignments

Place a file such as **Assignments/90-Regional.ini** under SKSE/Plugins/KineticRig and choose **Physics → Reload presets**. Use the actual paths from the preset picker. The following example uses two native files that already ship with the installer.

```ini
Region.Breasts = Gentle.ini | Sex:Female, Follower:true
Region.Butt = Firm.ini | Actor:NPC, MinWeight:60
Region.Breasts = Default | Ref:0x14
```

Valid regions are Breasts, Belly, Butt, Legs, Hands, Genitals and Pelvic. The last matching line wins **within each region**. Default cancels an earlier regional choice. Regional rules use matching Tune sections on existing groups. Group creation and whole-preset slider snapshots remain exclusive to the full preset. The imported set loads first so local rules can override it. A specific armor override, a whole-preset When redirect, physics ownership or disabled motion can suppress regional tuning.

## What carries over

- Format 2 motion multipliers, offsets, absolute values, chain and side selectors, weight endpoints, common Simple sliders and personal tweaks. Values are mapped to the installed Kinetic Rig response. Some values are limited by its safety bounds. The result is approximate.
- NPC reference assignments, player selections, enabled version 1 JSON rules and saved weight-based distribution groups. Conditions include sex, race, player, teammate, unique status, weight, factions, placed references and NPC bases. Direct assignments take priority over imported group rules. One source rule can produce several rows.
- Radius adjustments scale existing contact shapes. NoCollision removes those shapes. Legs includes thighs and calves. Genitals targets compatible SOS/TNG helpers. Pelvic adjustments affect existing contact response. The HIMBO profile uses existing weighted helpers. The separate generator adds weights to compatible meshes.
- Keyword filters resolve against actor base and race. Morph ranges require RaceMenu. Blend=Body uses native calibration with actor weight fallback. Scene presets require OStim and participant checks. Example filters include Keyword:ActorTypeNPC, Morph:Breasts, MorphMin:0.2 and Scene:Player.
- The in-game import excludes FSMP XML selections, external scene mesh switching, GT skin assignments, collision scan settings and save-local or load-order-dependent IDs. Use smp_lab.py for SMP choices. Unsupported filters skip the rule. Review skipped fields before applying a personalized setup.

The bundled stock data is adapted from [NBCPP by F-M3ga](https://github.com/F-M3ga/NBCPP/blob/604e70a5a4e8a219ba302b96bcf8946f541bb23b/DefaultPresets.txt) under the [MIT license](licenses/NBCPP.txt).
