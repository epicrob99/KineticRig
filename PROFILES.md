# Kinetic Rig 0.9.9 tuning guide

## Installation layout

Use SKSE/Plugins/KineticRig/User.ini for global settings, SKSE/Plugins/KineticRig/Rigs/NN-Name.ini for physics definitions and SKSE/Plugins/KineticRig/Assignments/*.ini for actor assignments. NN is exactly two digits. Save files as UTF-8. The previous Profiles folder and unnumbered rig definitions are ignored. No CBPC preset files are needed.

* 00-Contact.ini supplies hands and forearms for all actors.
* 10-3BA.ini, 10-UBE.ini and 10-BHUNP.ini define the complete female motion groups and local contact geometry for each body.
* 10-Generic.ini is the single-chain fallback.
* Presets/Gentle.ini, Presets/Medium.ini and Presets/Firm.ini are selectable files. Assignments/00-Armor.ini selects the response to worn gear.
* Remove the old 40-Clothes.ini, 40-Light.ini and 40-Heavy.ini files when upgrading. Choose Replace in MO2 and check for loose copies in Overwrite.
* 90-Personal.ini.example is inactive. Copy it to 90-Personal.ini in a higher-priority MO2 mod so upgrades leave your changes intact.

## Preset locations and conflict warnings

Kinetic Rig indexes enabled Format=1 INIs anywhere under Data/SKSE/Plugins/KineticRig/Presets/ when a save loads or you reload presets. Put automatic rules directly in Data/SKSE/Plugins/KineticRig/Assignments/. A selected rules file replaces this set. Nested assignment files remain available through **Load rules**. See [PRESETS.txt](PRESETS.txt) for a minimal player setup.

KineticRig.log beside the SKSE log records **[WARN]** entries even when LogProfiles=0. Duplicate rule targets list each competing source and the final winner in file and line order. Actor-specific overlaps show the winning rule and effective selection when the actor binds. Identical combinations are reported once per rules load, with the first affected actor ID. Valid overrides remain active. Invalid explicit rules files still fail validation.

A full relative preset path takes precedence over a short alias. Case variants of the same relative path resolve by higher Priority, then later filename in case-sensitive order. Separate folders can contain the same leaf name. If a short name is ambiguous and there is no exact path, use the full relative path. A mod manager can hide lower-priority copies of the same virtual path. Check those conflicts in the mod manager.

## Saved files

Use **Save Preset** for a new Presets/Custom INI containing [Profile], an optional copy of the previewed preset sections, and [Sliders]. New snapshots have `TuningVersion=0.9.7` under `[Sliders]` plus 15 integer fields, each present once. Unversioned, 0.9.5 and 0.9.6 snapshots use the [slider conversion](REFERENCE.md#why-are-my-slider-numbers-lower) in memory. Format=1 still describes the preset structure. Existing 13-field snapshots may omit both SOSTNG keys. The six Jiggle fields take 0–200, the six Gravity fields take -1–200, BreastMotion and ContactStrength take 0–150 and BreastDamping takes 50–250. Saved settings apply to a matching actor once, replacing global factors.

**Load rules** saves the Assignments-relative path under [Rules] File in KineticRig/User.ini and restores that file on reload. A selected rules file replaces all top-level rules for as long as it remains selected. Edit that file directly or choose **Use automatic rules** before following examples that add files to the top-level Assignments directory. [The preview guide](MOTION-PREVIEW.md) covers the armor rule clipboard and the fallback for an invalid selection.

## User settings

The SKSE Menu Framework interface updates the running simulation directly and saves the values to SKSE/Plugins/KineticRig/User.ini. It is optional. To edit the INI without the framework, close the game first. If creating User.ini by hand for current sliders, include `TuningVersion=0.9.7` under `[Tuning]`. Missing versions are treated as old values. The version in Defaults.ini applies only to factory settings.

* **Physics** controls pause, scheduling, limits, budget, SBP and motion tuning. Select a running mode to resume. Budget and SBP limits appear when the corresponding option is active.
* **Rig options** controls the player and NPC body, diagnostics, simulation distances, visibility, detail, contacts, chain behavior, mesh fitting and armor slots. The standard body choices are Auto, 3BA, UBE, BHUNP, Generic and HIMBO. An existing custom body label is preserved until you select another. Set a new custom label in the INI. Raising the full-detail range can also raise the medium range. Select an additional armor slot before clearing the last selected one.
* **Motion sliders** shows six rows of jiggliness and gravity controls. **Preset preview** includes the same settings below its two file browsers. See [file selection and When conditions](MOTION-PREVIEW.md#try-conditional-rules). In [Regions], append Jiggle or Gravity to Breast, Butt, Abdomen, Thighs, Calves or SOSTNG. For example, ThighsJiggle=120 and ThighsGravity=60 set 120 percent motion input and 60 percent gravity.
* **Safeguards** controls all six protections. Animation resets have separate distance and angle thresholds.

Changes affect newly captured jobs. If the game is paused, resume play to see the effect. An already queued solve can finish with its previous settings. A body or armor-slot change prompts a fresh inspection. Mesh changes request a new fit. Ordinary changes do not reload the rig library. To update manually edited presets, assignments and armor rules, use **Physics → Reload presets**.

| Section | What to change |
|---|---|
| [Physics] | Enabled=0 pauses the rig. Enabled=1 permits updates. |
| [Bodies] | Player and NPC independently accept Auto, 3BA, UBE, Generic, BHUNP or a custom body label. LogProfiles=1 adds NPC binding diagnostics to KineticRig.log. |
| [Tuning] | BreastMotion=100, BreastDamping=100 and ContactStrength=100 are percentages. The sliders allow 0 to 150, 50 to 250 and 0 to 150 respectively. |
| [Population] | Actors and CombatActors include the player. Both default to 256. The range is 1 to 256. Counts include admitted external owners and actors with only collision sources. MotionRange and ContactRange use game units. Contacts require admission for motion. ViewDegrees ranges from 0 to 360. UseCamera=1 uses camera facing. RequireVisibility=1 adds line of sight. SkipUpdates=0 runs every eligible update. ArmorSlots is a comma-separated list of slots 30 to 61. |

### Safeguards

Use **Kinetic Rig / Safeguards** in SKSE Menu Framework or edit [Safeguards] in KineticRig/User.ini and reload presets. Changes in the menu apply to new jobs. Set an option to zero to turn it off. The engine always rejects invalid transforms and resets motion after a teleport of more than 64 game units.

| Key | Default | Effect |
|---|---:|---|
| RotateHistory | 1 | Converts spring, velocity, angular and contact history to the current parent orientation and adjusts linear motion for scale. |
| LengthTolerancePercent | 12 | Limits stretch and compression of each nonzero segment in a complete three-bone chest chain relative to its animated length. Also caps bending at 45 degrees. Applies at every distance. |
| MaxRotationDegrees | 12 | Caps the added rotation per simulated bone after spring and collision response. Leaves the animation itself intact. |
| ResetRotationDegrees | 75 | Clears history when the parent turns this far in one update. |
| ResetDistance | 32 | Clears history when the target moves farther than this many game units in one update. |
| RecoveryMs | 100 | Fades the last safe motion toward neutral if the solver produces invalid output or a displacement above 6 local units for the chest or 24 elsewhere. A broken parent transform releases its pose immediately. |
| AsyncRotationDegrees | 30 | Rejects a delayed pose at this much parent rotation and clears the affected chain. Smaller turns use the current basis with RotateHistory enabled. |

Generation changes, large scale jumps, pauses and old packets have separate checks. A pose must pass both rotation thresholds when both are enabled. If motion cuts out on quick turns, try increasing AsyncRotationDegrees gradually. Higher values can keep older contact responses visible longer.

### CPU scheduling

Under [Population], Asynchronous=1 lets the worker solve frames in order. Asynchronous=0 runs the solver directly, synchronizing the game thread with the current pose. The in-game menu saves this setting. Select **Direct** or **Asynchronous** to resume after pausing. Each path uses the same history and rig data. CPU vector support is detected at runtime. Previous backend, arithmetic and spatial hash options are ignored.

### Adaptive scheduling and budget

Choose Asynchronous=2 for Adaptive. This mode initially queues work. It needs 45 consecutive light updates with 1 to 128 motion jobs, smoothed frame time within 2 percent of target, positive solve time below 20 percent of the main budget and main work below 60 percent. It returns to queued operation above 192 jobs, under budget pressure, or when frame, solve or main time cross their higher thresholds. Fixed modes ignore this decision.

DynamicBudget=1 uses Skyrim's real frame delta, Kinetic Rig main-thread time and queue deferrals. TargetFPS=60 (30–240) and MainBudgetUs=1500 (100–10000) are soft targets. After 12 consecutive overloaded updates it raises pressure by a step. Recovery takes 90 consecutive updates with headroom per step. Level 1 lowers NPC detail one tier. Level 2 uses far detail for NPCs and removes their contact tests outside FullRange. Level 3 additionally halves the configured actor limit, keeping at least eight when available. The player keeps full detail. DynamicBudget=0 restores the configured cap and distance tiers. The engine can supply fewer high-process actors.

The menu reports smoothed game frame time, last measured main-thread work including capture and application, and the last solve duration in the selected path. Pose age measures time from submission or direct solve start to the end of the update, increasing when a pose is held. It excludes display latency. Misses include full-queue deferrals and updates without usable asynchronous output after startup. Drops count superseded, invalidated, expired or unused packets. They are physics counters independent of rendered frame drops.

### Optional Soft Body Physics

All keys below are in [Population]. SBPAuto=1 checks every 1.5 seconds on a background timer. It looks for softbody.dll or an SRE numbered copy, CommunityShaders.dll with CS_GetVertexDeformationAPI, and the renderer's first sampled Soft Body frame message in the current SKSE softbody.log. A registration message alone is insufficient. Missing evidence, a reported renderer failure, a zero-offset transition or module unload returns ownership to Kinetic Rig. Detection relies on the 0.89.21 log format. If the renderer stalls silently after the first frame, or suppresses messages, this check can be wrong. Verify the Soft body tab and the Kinetic Rig handoff count. SBPAuto=0 disables handoff without changing SBP settings.

SBPNPCs=0 delegates only an eligible player. For nearby actors set SBPNPCs to 1–5 and SBPRange (default 480, allowed 0–8192) to match SBP. The estimate uses nearest eligible female 3BA/UBE actors inside the Kinetic Rig selection. SBP may independently filter, reorder, or throttle them. No renderer API for querying individual SBP ownership was identified. SetSBPNPCs allows an integration to replace this estimate. A handed-off actor keeps its animated contact sources. Kinetic Rig releases its poses, honors independent script stops upon return and issues fresh motion tokens to reject old queue results.

### Body detection

Auto first checks visible body geometry. It recognizes BHUNP Advanced v3 and v4 BaseShape counts of 19,039 and 19,035, UBE at 29,298 and 3BA at 18,436, plus supported explicit shape names. Without a recognized mesh, it checks UBE race identifiers and three-bone chain roots, then falls back to Generic. For a UBE player with 3BA NPCs, try the following if detection misses a custom race.

```ini
[Bodies]
Player=UBE
NPC=Auto
LogProfiles=1
```

For manual BHUNP testing, use Player=BHUNP. Setting NPC=BHUNP affects every NPC. Shared skeleton names alone cannot reliably distinguish 3BA from BHUNP.

## Mesh fitting and distance settings

The following keys go in [Population] in KineticRig/User.ini. Copy only the settings you want to override from Defaults.ini. If you retain settings from 0.3.0, make sure the new body files are installed and winning conflicts.

| Key | Default | Meaning |
|---|---:|---|
| MeshFit | 1 | Use readable skin vertices for groups with MeshFit=1. Set to 0 to keep profile geometry. |
| FitPercent | 72 | Blend measured center and radius into the original sphere. Range 0 to 100. |
| MeshIntervalMs | 1500 | Full-detail sampling interval, limited to 300 through 10000 ms. Medium and far tiers use two and three times this interval. Node updates can trigger an earlier refresh. |
| Asynchronous | 1 | Queue up to two frames and consume the newest completed pose on a later tick. Set to 2 for Adaptive or 0 to solve directly and apply the result in the same update. This blocks the game thread through completion. |
| ContactsPerBone | 4 | Maximum retained contacts, from 1 to 4. A value of 1 selects the deepest contact. |
| ChainSlack | 0.32 | Allowed difference in neighboring chest offsets in skeleton units. Zero disables XPBD. |
| ChainCompliance | 0.00012 | Higher values soften the chain constraint. Zero means rigid beyond the slack. |
| FullRange | 480 | Full detail through this distance, with up to four contacts and 180 Hz integration target. |
| MediumRange | 1200 | Medium through this distance, up to two contacts and 120 Hz. Farther actors use one contact, a 60 Hz target and skip XPBD. |

Integration targets determine the number of subdivisions of each update. The player always gets full detail. ContactRange and MotionRange still limit admission. The default ContactRange is 900, so distant actors have no contacts unless that range is increased. Mesh fitting and distance selection run on the main thread. Queue deferrals count ticks when both frame slots were occupied. A pose from a retired or reused slot is rejected.

### OBody, 3BA, UBE and BHUNP

The shipped profiles opt the chest, hips, abdomen, thigh and calf nodes into fitting. Only the first sphere on each opted-in bone is adjusted. Fit uses weighted skin samples in bone-local space. Each refresh starts from the authored sphere and limits the measured radius to 62–172 percent of that base before blending. Capsule definitions, secondary shapes, hand sources and contact-only pelvic groups retain their authored geometry.

An OBody switch can change fit even when the profile name and actor weight stay the same. Check the player count, change presets, then allow a sampling interval. A visible body and readable vertex positions are required. Render-only deformation, hidden body geometry and replacement outfits can prevent measurement. Use Player=BHUNP or NPC=BHUNP if a variant cannot be recognized. Manual choice supplies the body profile even while clothed. Changing the profile label alone cannot create missing skin data.

## Armor rules

With automatic rules, the file SKSE/Plugins/KineticRig/Assignments/00-Armor.ini defines the defaults. To override any part, create 90-MyArmor.ini in that directory, preferably in a separate MO2 mod. Select **Reload presets** in Kinetic Rig / Physics. No restart, FLM or keyword distributor is required for the rules themselves.

The first action on a row is for covered items. The second is for revealing items.

    ArmorRule = None    | Individual, Individual
    ArmorRule = Clothes | Individual, Individual
    ArmorRule = Light   | Firm.ini, Medium.ini
    ArmorRule = Medium  | Off, Firm.ini
    ArmorRule = Heavy   | Off, Firm.ini

**Individual** uses the actor's reference, NPC base, class or faction preset. **Default** bypasses that assignment and uses ordinary body settings. **Off** stops body motion and contact response for the wearer, including script-added targets. [Imported attachments](CBPC-IMPORT.md) remain independent. Animated contact sources can still touch other actors. This setting leaves SBP, SMP and other plugins unchanged. You can substitute any preset file, including your own. A missing table row falls back to Individual. Invalid rows are logged and skipped.

Skyrim supplies clothing, light and heavy types. Medium armor is a Kinetic Rig category. The default file recognizes ArmorMedium and MediumArmor keywords. It also recognizes twelve revealing keywords used by the installed OSL Aroused and Advanced Nudity Detection plugins. Matches use the actual keywords on the worn ARMO record, including keywords added at runtime. Unmarked items count as covered. Mesh cuts or texture transparency alone are not detected.

**Example overrides** for a separate INI follow. Only include lines you want. The first two IDs are Skyrim's iron and steel plate cuirasses. The last ID is the leather cuirass.

    ; Reclassify two heavy cuirasses as medium
    Group = MyCuirasses | Armor:0x12E49~Skyrim.esm, Armor:0x1395C~Skyrim.esm
    ArmorType = Medium | #MyCuirasses
    ; A revealing mesh replacer for the iron cuirass
    Coverage = Revealing | Armor:0x12E49~Skyrim.esm
    ; Add or correct keyword detection
    Coverage = Revealing | Keyword:MyOpenOutfit
    Coverage = Covered | Keyword:MySolidArmor
    ; Use Gentle for leather regardless of its armor type
    ArmorPreset = Gentle.ini | Armor:0x3619E~Skyrim.esm
    ; Change the actions for all other light pieces
    ArmorRule = Light | Individual, Gentle.ini

ArmorType, Coverage and ArmorPreset each accept items, keywords and previously defined groups. Use Armor: for ARMO records and Keyword: for KYWD. Both accept FormID~Plugin, runtime IDs and EditorIDs. Exact keyword names are case-insensitive and can be specified even when the optional plugin is absent. Item EditorIDs require a usable game lookup. Numeric IDs are more reliable. You can assign the same preset to several actors and items.

**How conflicts resolve**

1. Start with each item's native type and covered status. Apply matching keywords, then item overrides. Type, coverage and preset resolve independently. Later rules win at equal specificity, ordered by filename and line.
2. The default ArmorSlots=32 considers the torso. If more slots are configured, the strongest item wins in the order Heavy, Medium, Light, Clothes. Covered wins a tie, followed by the lowest configured slot. A revealing accessory cannot change the coverage of a separate winner.
3. An explicit ArmorPreset on the chosen piece wins over its table row. ArmorPreset = Auto restores the table. Individual always retrieves the underlying actor assignment.
4. Equipment events request a fresh inspection. Periodic inspection also catches keyword changes. The Physics menu shows the player's classification. With LogProfiles=1, KineticRig.log includes each bound actor's assigned preset, chosen item ID, coverage and effective response. Reload after manually editing the assignment files.

## Actor assignments

Add a file such as SKSE/Plugins/KineticRig/Assignments/50-Inns.ini. Put it in a separate MO2 mod to preserve it through upgrades. Click **Reload presets** after editing. The format uses FLM-style record identifiers, commas, named groups and a vertical bar. Kinetic Rig reads these files itself. No FLM installation or plugin edits are required.

    ; JobInnServer in Skyrim and IW_ISTAVERNWENCH in Immersive Wenches
    Group = TavernStaff | Faction:0xDEE93~Skyrim.esm, Faction:0x2F1582~Immersive Wenches.esp
    Preset = Gentle.ini | #TavernStaff
    ; Bard class
    Preset = Firm.ini | Class:0x1325D~Skyrim.esm
    ; Saadia's NPC base takes precedence over JobInnServer
    Preset = Firm.ini | Base:0x13BA2~Skyrim.esm
    ; Lydia by placed reference
    Preset = Gentle.ini | Ref:0xA2C94~Skyrim.esm

Saadia and Narri have different classes but both belong to JobInnServer in Skyrim.esm. A faction is often a better fit for a job. An NPC may change faction membership in play. The Immersive Wenches example uses the local ID from the tested ESP. Omit that target if the mod is absent or uses different IDs. A missing target logs a warning and other valid targets remain usable.

| Target | Meaning |
|---|---|
| Ref | One placed actor. Use this prefix for references in unloaded cells. |
| Base or NPC | Every actor sharing that NPC base. |
| Class | Skyrim CLAS record on the actor base. |
| Faction | Active membership in the FACT record. |
| No prefix | Infer type from a record available at reload, for example 0xA2C8E~Skyrim.esm for Lydia's NPC base. |

Prefer 0xLocalID~Plugin.esp, .esm or .esl. The plugin supplies the load index, so a full ID before the tilde is also accepted. Local IDs use the low 24 bits for regular files and 12 for light files. A bare 0xID or eight hex digits without a plugin means a runtime FormID and can change with load order. EditorIDs such as Faction:JobInnServer work only if the game exposes the record by that name. Unresolved EditorIDs and mismatched target types produce warnings. Group names and preset paths are case-insensitive. Use a semicolon for inline comments.

**Precedence** is reference, then NPC base, then class, then faction. One preset wins. Files load alphabetically, then top to bottom. The last matching assignment of equal specificity wins. A comma means any listed target. Define groups before use, with a unique name and literal targets. Use #Name in Preset lines to reuse them. To exempt a specific reference from a broader assignment, use the reserved preset Default, as shown below.

    Preset = Default | Ref:0xD7505~Skyrim.esm

This restores ordinary profile selection for Saadia's placed reference. It leaves unrelated tuning, armor adjustments, script switches and SBP ownership intact. Without an assignment the normal profiles apply. Enable Log profile details under Rig options before the next binding to see the reference, base, class, selected preset and applied files in KineticRig.log. The menu counts resolved targets, including overrides, separately from actors currently present.

### Create a custom preset

Save the following as SKSE/Plugins/KineticRig/Presets/Personal/Steady.ini in your own MO2 mod. No numeric prefix or internal preset name is needed. This example tunes the existing chest groups.

    [Profile]
    Format=1
    Priority=35

    [Tune Chest.*]
    FrequencyHz=3.9
    DampingRatio=1.08
    Inertia=0.30
    Motion=0.72
    AngularDampingRatio=1.10
    ContactMin=-0.40
    ContactMax=0.40
    ContactSpeed=32

For a UBE-only preset add Body=UBE under [Profile]. Other selectors work like those in Rigs. Selectable files default to priority 30. An internal Preset key is ignored under Presets. Without a matching assignment the file stays inactive.

Save whichever rules you want under SKSE/Plugins/KineticRig/Assignments/85-Steady.ini and select **Reload presets**. The inactive Steady example in Data/KineticRig/Examples/Steady includes just the first line enabled. Copy its SKSE tree into your own mod to use it.

    Preset = Personal/Steady.ini | Ref:0x14
    Preset = Personal/Steady.ini | Faction:0xDEE93~Skyrim.esm
    ArmorPreset = Personal/Steady.ini | Armor:0x3619E~Skyrim.esm
    ArmorRule = Light | Personal/Steady.ini, Medium.ini

Use a path relative to Presets. Either slash works. An exact path takes precedence. A bare filename can also select a unique nested file. When two subfolders contain the same filename, include the subfolder. Missing or ambiguous files produce a warning and the assignment is skipped. Avoid punctuation used by rules, especially commas, hash marks and semicolons. Absolute paths and parent directory traversal cannot load external files.

When upgrading, keep existing named presets under Rigs until you migrate them. The old label remains usable there, and a unique filename without its extension still works for older assignments. For new files use the full relative filename. The armor table still chooses the effective preset before the rig files apply.

## Personal override

Save a file named 90-Personal.ini in the Rigs folder. The following reduces chest motion only for unarmored female 3BA NPCs without altering collision geometry. Lines beginning with a semicolon or hash are comments.

```ini
[Profile]
Format=1
Priority=90
Body=3BA
Sex=Female
Actor=NPC
Armor=None

[Tune Chest.*]
Motion=0.65 | 0.80
DampingRatio=1.00
```

Format=1 is required. Profiles apply in ascending Priority, then filename order. Priority defaults to 0 in Rigs and 30 in Presets. Enabled=0 disables a file. All selectors must match. Unknown selectors reject the file. Body, Race, RacePlugin, Sex, Actor and Armor support case-insensitive * and ? wildcards. Sex accepts Female or Male. Actor accepts Player or NPC. Armor accepts None, Clothes, Light, Medium or Heavy. Coverage accepts Covered or Revealing. Add an Armor selector as well if an adjustment should only apply when gear is worn. MinWeight and MaxWeight use 0 to 100. Faction takes a plugin and hexadecimal local ID such as MyWardrobe.esp|000810. Only explicitly supplied faction overrides affect the rig.

## Defining a rig

A Group supplies literal comma-separated skeleton names. A Tune section modifies groups already defined and accepts * and ? in the group name. Write the group definitions before any adjustments. A later definition of a node reassigns its group and changes only the specified fields. A missing skeleton node is skipped. Source and Simulate are independent. A stop command suspends motion while preserving any source shapes.

```ini
[Profile]
Format=1
Priority=10
Body=Custom
Sex=Female

[Group Chest.Center]
Nodes=L Breast02, R Breast02
Simulate=1
Source=1
Affected=1
FrequencyHz=3.1,3.0,2.8
DampingRatio=0.96
LinearGain=0.55,0.65,0.76
Motion=0.75 | 0.95
Sphere=0,0,0,2.1 | 0,0,0,3.0
IgnoreSelf=L Breast02, R Breast02
```

A single number applies equally along all axes. Three values are X, Y and Z. Values separated by a vertical bar describe weight 0 and weight 100. Intermediate weights blend linearly. Use numeric 0 or 1 for toggles.

| Setting | Role |
|---|---|
| Simulate, Source, Affected | Enable motion, emit collision shapes, receive contact while moving. |
| FrequencyHz, DampingRatio | Spring response in Hz and damping ratio. A ratio of 1 is critical damping. |
| AngularHz, AngularDampingRatio | Independent rotational response. |
| DriveSmoothingMs | Parent velocity smoothing time, 0 to 100 ms. Default 25. Zero responds immediately. |
| VelocityDrag | Adds parent velocity to the acceleration response, 0 to 2. Default 0. Larger values can produce more lag during travel. |
| AngularVelocityDrag, AngularQuadratic | A positive drag value enables a second spring driven by parent motion, with its own nonlinear stiffness. Zero uses the usual translation-following rotation. In independent mode the rotation strength uses Motion squared up to 1 and Motion above 1. |
| MirrorYaw | Reverse the Z rotation gain for nodes starting with R or NPC R followed by a space. |
| Sag, SagScale | Product sets the upright spring drop in local units before gain and Motion. Converted to a gravity force after all other profiles apply. Defaults are 0 and 1. |
| SagTrim, SagTrimRange | Product sets a projected downward shift in local units before gain without loading the spring. Negative trim lifts the bone. Defaults are 0 and 1. |
| AngularSagScale, AngularTrimRange | Independent angular spring equivalents of SagScale and SagTrimRange. Both default to 0. |
| Motion, Inertia, Quadratic | Output strength, acceleration response and extra stiffness at larger displacement. |
| LinearGain, RotationGain | Per-axis translation gain and rotational gain in radians per unit. |
| MinOffset, MaxOffset, MinRotation, MaxRotation | Translation bounds and displacement bounds feeding rotation. |
| Gravity, Bias, InvertedBias | Gravity acceleration, static Z adjustment and additional bias when inverted. |
| SpreadX/Y/Z, RotateX/Y/Z | Three output coefficients for each input axis. Use a separate key for each axis. |
| Sphere, Capsule | Add a local X,Y,Z,radius sphere or two such endpoints separated by &. Repeat for more shapes. ClearShapes=1 removes earlier geometry. |
| IgnoreSelf, Ignore | Comma-separated source node names to exclude on this actor or all actors. |
| ContactGain, ContactSpeed, Friction, Penetration | Push strength, following rate, contact damping and tolerated overlap fraction. |
| ContactMin, ContactMax, ContactLimit, AngularContact | Push bounds, enforcement of combined travel bounds and rotation due to push. |
| MotionChannel, MotionAtFull | Named Papyrus motion channel and multiplier at 100 percent. The shipped chest channel is Support. |
| ContactChannel, RadiusAtFull | Named shape channel and radius multiplier at 100 percent. The shipped chest channel is Fit. |

To quiet excessive motion, try Breast motion 75% and Breast damping 120%. Briefly set Contact strength to 0% to isolate contact-driven motion. For geometry changes, adjust the numbered files and use Reload presets. Keep backup copies outside the Rigs directory.
