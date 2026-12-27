# Kinetic Rig 0.9.15 reference

[Quick start](README.md) · [Installation](#installation-and-upgrade) · [Upgrading from 0.9.5 or 0.9.6](#upgrade-from-095-or-096) · [Startup problems](#if-skyrim-exits-immediately) · [VR](#skyrim-vr-menu) · [Live controls](#live-controls) · [Armor](#armor-response) · [Build](#build)

Kinetic Rig is licensed under the [GNU General Public License version 3](LICENSE) (GPL-3.0-only). Third-party components retain their own licenses. See [third-party notices](licenses/).

## Crowd performance

In **Rig options → Crowd performance**, set target simulation rates for bodies and imported attachments independently. Rates apply to admitted NPCs. The default ranges are measured from the player. A target of zero runs on every captured update. A slow game frame or a global SkipUpdates setting can lower the effective rate.

| Who | Body | Independent attachments | Contacts |
| --- | ---: | ---: | --- |
| Player and NPCs through 480 units | Every update | Every update | Up to four per bone |
| Medium through 1,200 | 30 Hz | 30 Hz | Up to two inside the contact range |
| Far through 2,048 | 15 Hz | 15 Hz | Off by default |
| Far and behind the camera | 10 Hz | 10 Hz | Off by default |

The behind-camera test uses the camera's forward direction, with player facing as a fallback. It does not test occlusion. The contact range defaults to 900 units. FarContacts only has an effect when that range extends into the far tier. Dynamic budget can further reduce NPC detail or admission under load. The player and admitted close NPCs retain full detail. A recognized interaction or scene promotes the actor, subject to ownership and contact range.

Kinetic Rig interpolates displacement and rotation between spring updates. Lower rates can soften motion and delay a response. Set all six rates to 0 to compare full-rate integration. With SleepIdle enabled, settled bones at reduced rates can sleep after half a second without a receiver. Changes in target, parent axes, scale, ownership, tuning or contact eligibility wake them. Movement and rotation safety limits still apply. The player never sleeps.

Body-weighted clothes follow the body. Independent imported springs share a separate cap of 1,536 bones. When the cap is tight, whole eligible sets go to the player, then followers, then other NPCs. Within each group positions in front of the camera take precedence, then distance and actor ID. A set that cannot fit waits for space. Known SMP claims and script stops still apply. Avoid importing nodes already driven by an external cloth solver. Kinetic Rig cannot identify every third-party XML.

To override a default, place its line under `[Population]` in `SKSE/Plugins/KineticRig/User.ini`.

```ini
[Population]
BatchBranches=1
SleepIdle=1
FarContacts=0
MediumHz=30
FarHz=15
BehindHz=10
ClothMediumHz=30
ClothFarHz=15
ClothBehindHz=10
AttachmentBudget=1536
InspectionUs=200
MeshMultiplier=3
```

BatchBranches writes the final local transforms first, then updates the highest changed nodes. Turn it off to troubleshoot a custom skeleton. The player motion test temporarily uses individual updates so it can read each write immediately.

InspectionUs is a soft microsecond budget for routine NPC inspections. Zero allows unlimited routine work. The oldest due NPC can still run. Player, new skeleton, equipment, node update and explicit refresh work bypass the budget. MeshMultiplier scales the periodic NPC mesh fallback from 1 to 10 times the configured tier interval. Kinetic Rig keeps the last fit between scans. It also checks for OBody morph changes through RaceMenu when available.

**Physics** displays collection, capture, staging and publication times in microseconds. Routine inspection time is included in collection. Bone counts refer to the last completed solve. The write and branch counters describe pose publication. Time spent by FSMP or rendering falls outside these counters.

## Crowds and bone editing

**Upgrading to 0.9.15**. Install the complete FOMOD on a separate test profile. Back up personal INIs, presets, saves and SKSE co-saves. Replace the previous package and reselect the same integration. The DLL and native scripts must match. Remove the optional always-off example 90-ClothedNPCs.ini if you want motion to resume outside crowds.

**Crowd control**. In Rig options, turn on **Pause clothed NPCs in crowds**. The defaults below also work in SKSE/Plugins/KineticRig/User.ini.

```ini
[Population]
CrowdClothes=0
CrowdNPCs=12
CrowdRange=2048
InteractionGuard=1
```

Use 1 to enable CrowdClothes. The threshold accepts 1–256 NPCs and the radius accepts 1–8192 game units from the player. The counter uses loaded, living, high-process adult NPCs in range, including followers and NPCs behind you. It runs before camera filters, line of sight and the physics budget. NPCs count regardless of outfit. At or above the threshold, nearby NPCs classified as Clothes lose Kinetic Rig body motion and contact response. The player, other armor classes, independent attachment physics and external simulators keep their settings. Animated contact sources stay available. Moving outside the radius, falling below the count or switching it off restores the usual rules. The Physics page shows the count and number paused. Motion range and actor limits still apply.

**Inspect an NPC**. Aim at the actor and use Physics → Inspect target physics. Resume and reopen the menu. KineticRig.log also records the result. For a 3BA target, look for six weighted chest bones. A zero count can also mean inaccessible skin data. Compare a known weighted outfit and check the actual BodySlide output. If no actors are active, check the actor and combat limits, motion range, visibility and controller ownership. For a baseline, set Updates to skip to 0 and Breast damping to 100%.

**Bone editor and collision view**. Open this panel in Rig options. Choose Read player bones or Read target bones, resume with physics enabled and reopen the panel. Pick a node and compare front, side and top projections. Gold previews the selected radius, cyan marks sources and green marks other receivers. Circles along a capsule approximate its extent. This is a snapshot of the rig on one actor, independent of actual contact hits. The diagram uses the ImGui 1.90 framework API or the VR panel. Other APIs retain numerical data.

Choose Save bone, resume and read again. Edits multiply the selected bone's motion, stiffness, damping, contact gain and collision radius for **all actors with the same body type**. Mesh fitting and regional sliders can further affect the result. These controls cannot create absent bones, weights or colliders. Use Reset draft to 100% and Save bone to remove an adjustment. Personal overrides live under [BoneOverrides] in User.ini. An example for left Breast02 at 75% motion is `3ba|L Breast02=75,100,100,100,100`. Use the regional editor for individual NPCs.

**Interaction and landing checks**. With hcInteraction.dll loaded, InteractionGuard=1 yields the chest when external transforms depart from the bound pose. Kinetic Rig resumes after the pose returns and stays clear for 120 ms. Other animation mods changing the same bones may also trigger this guard. Switch it off in Rig options to compare. It cannot limit motion applied by another DLL. The solver also bounds high-speed vertical impulses for breast bones. Report the interaction, preset and inspection log if stretching or twitching persists.

## 0.9.13 experimental release

**Regional FSMP starts off.** Kinetic Rig handles locally owned regions unless you opt into FSMP selection under **Rig options**. You can exclude individual regions and switch the feature off without deleting your saved choices. External physics controllers keep ownership of their active bones. The NBCPP importer now reads EngineOverrides.ini and offers a separate opt-in import for Reset.ini.

See the [combined 0.9.10–0.9.13 guide](ROADMAP-0913.md) for BodySlide and outfit conversion, shape calibration, advanced distribution, temporary regional previews, save-specific choices, engine ownership, the live FSMP editor, GT Ultra preferences and recovery. Hotkeys use pairs of modifiers in [Hotkeys] in KineticRig/User.ini. Automatic resets and backups are opt-in.

Use a separate test profile and save with the matching SKSE co-save. Keep the previous installer and personal output. See [what was tested in Skyrim](ROADMAP-0913.md#validation-boundary) before trying the optional integrations.

Open **Preset preview → Regional editor** to give the player, nearby NPCs or groups independent motion and contact settings. Use **Inspect player physics** or **Inspect target physics** to see the regional assignments and active bones.

HIMBO now has a native physics profile and a local weight generator. The release also adds optional RaceMenu filters, size-based blends, OStim participant rules, GT Ultra preview, an FSMP XML tool and per-actor file maps. Read the [0.9.13 setup and limitations](ROADMAP-0913.md) before enabling these features. This build still needs live testing. It includes no user meshes, NBCPP plugin or CBPC runtime.

Upgrading from 0.9.8 or 0.9.8.1? Install the complete 0.9.15 FOMOD, disable the previous contact hotfix and keep your personal output. Reimport saved NBCPP data to generate the new filters.

## Testing hand and forearm contact

The stock hand and forearm capsules now follow the XP32 bones toward the knuckles and wrist. Previously the wrist could miss even when the palm was visibly touching a breast. This affects all regions that receive arm contacts.

1. Test in third person with an unarmored character, **Contact strength** at 100% and a positive **Contact range**. Use a pose that brings the palm to the chest. The motion test alone does not create a touch.
2. Compare **Breast receivers** and **Breast contact frames** on the main Kinetic Rig page before and after the pose. Receivers counts active breast bones with contact shapes and positive strength. Zero means to check the body rig, armor, NoCollision, range and SMP/SBP ownership.
3. Contact frames counts fresh frames with a detected overlap on an applied breast bone. Compare the change during the pose. The NPC count combines nearby NPCs. Other sources can also register a hit. The counters reset when the active rigs are cleared. An increase without visible motion warrants checking the mesh weights and other animation or physics plugins.

The supplied arm shapes approximate palms and forearms. They do not track individual fingertips or add collision against scenery. The three-bone profiles still exclude same-actor breast-to-breast contact.

## Regional presets and one-time migration

Open **Kinetic Rig → Preset preview → Import NBCPP → Scan saved data**. The full installer includes 60 stock choices. To migrate personal data, first copy your saved files to **SKSE/Plugins/KineticRig/Import/NBCPP/**. Choose **Save presets only** or **Save presets and activate assignments**. Neither NBCPP nor CBPC is required. Disable both plugins. See [regional presets](REGIONAL-PRESETS.md) for file layout, limitations and rollback.

Upgrading from 0.9.7? Preserve User.ini, assignments, personal presets and your previous installer choices. Install the full 0.9.15 FOMOD. The tuning format remains 0.9.7, so versioned sliders keep their scale.

## Upgrade from 0.9.5 or 0.9.6

Install **KineticRig-0.9.15-FOMOD.zip** as one complete mod. Kinetic Rig translates your saved sliders on the first successful launch. You don't need a separate update mod.

1. **Back up the active `SKSE/Plugins/KineticRig.ini` before updating.** Include any personal presets, rules and imports. In MO2 check Overwrite and any configured output folder for the winning files.
2. Choose **Translate 0.9.5 / 0.9.6 tuning** for Medium installer defaults. If you used different bounciness or gravity levels, choose **Custom** and reselect those levels for the closest match. Both routes convert your saved sliders. Reselect your Native 3BA option on the last screen.
3. In MO2 choose **Merge** into the existing mod. If Vortex or another manager removes the old INI during replacement, restore it at the original path before starting Skyrim. The plugin can only translate settings it can read.
4. Launch once and check `SKSE/Plugins/KineticRig/User.ini` for `TuningVersion=0.9.7` under `[Tuning]`. Future edits go there. Keep this file and your personal presets when updating. The original INI stays intact.

### Why are my slider numbers lower?

0.9.7 produces more movement at the same percentage. For example, at Medium, **129% butt jiggle becomes 96%** and **178% thigh jiggle becomes 16%**. The goal is similar movement. Legs have different spring behavior, so the match varies by animation. Breast and belly settings, gravity, damping and contact strength carry over unchanged. Zero stays off.

| Saved 100% jiggle | Converted value |
| --- | ---: |
| Butt, installer levels 1–3 | 91% |
| Butt, installer levels 4–7 | 74% |
| Thighs | 9% |
| Calves | 9% |
| SOS/TNG | 58% |

The plugin treats missing versions as old tuning. If you already tuned an **unversioned 0.9.7 preview**, put `TuningVersion=0.9.7` under `[Tuning]` in that settings file before launch. For a preview preset, put the same key under `[Sliders]`. Existing unversioned personal settings are backed up as `User.ini.pre-0.9.7` before conversion. Saved presets convert in memory and the original files stay intact.

## New installations and future updates

Choose **Accept defaults** for Medium jiggle and Medium breast gravity, or **Custom** to choose each region. All routes install the full mod. On a fresh install the sliders use the new response at 100%.

The installer supplies `SKSE/Plugins/KineticRig/Defaults.ini`. The game reads those defaults, then any old `SKSE/Plugins/KineticRig.ini`, then `SKSE/Plugins/KineticRig/User.ini`. No installer option ships either personal file. Keep the folder where your mod manager saves new files enabled. See the [preset guide](PRESETS.txt) for rules and conflict warnings.

## Does character weight affect physics?

Yes. A profile with two values uses the first at Skyrim weight 0 and the second at 100. Weight 50 uses the midpoint. Equal endpoints and single values stay constant. The default breast profile goes from Realistic B to C, so weight already affects it. Two characters of the same weight can have very different shapes.

For a separate size adjustment, turn on **Physics → Adapt breast motion to mesh**. The player readout shows the percentage applied to the tuned motion input. This optional setting starts off to preserve existing tuning. It also works on NPCs, and it follows updated body meshes after a morph. Flat measurements pause breast motion and breast contacts. Small chests receive less drive and larger ones can receive up to 125%. Other regions keep their existing settings.

This estimate uses visible 3BA, BHUNP and UBE body vertices in standard BodySlide coordinates. It compares both sides of the chest with the center and rib cage. Unusual proportions or custom meshes can give inaccurate estimates. Missing or unreadable geometry falls back to the installed response. The option is independent of **MeshFit** and does not modify saved presets. Turn it off to restore the original response.

## Import CBPC presets, hair and gear

Open **SKSE Menu Framework → Kinetic Rig → Preset preview → Import CBPC**. Keep **cbp.dll disabled**. Scan your CBPC text files, then preview a body preset or enable selected hair, clothing, accessory and equipment nodes. For **CBPC Equipment Physics**, use **Select all equipment** to select its installed placements. See [CBPC import and missing motion](CBPC-IMPORT.md) for setup, Shape Physics profile import and rollback.

## Shape Physics, GT Softbody and OStim

**Physics → Shape Physics / GT SMP detection** starts on. With hdtSMP64 loaded, Kinetic Rig yields body motion per actor when it identifies a GT Softbody mesh or scene armor, or a supported Shape Physics SMP controller. The player notice and handoff count show when this happens. Native 3BA keeps its own group choices for 3BA controllers. Imported equipment remains independent. GT Softbody is separate from the existing SBP renderer integration.

Keep the other mod's SMP requirements and meshes installed. This detection uses visible nodes and known equipment, so a custom controller or inactive XML can give the wrong result. Check the Shape Physics MCM and Kinetic Rig player status. Leave options that require the CBPC runtime off, including the Shape Physics temporary CBPC-to-SMP switch during OStim. The optional [Shape profile importer](CBPC-IMPORT.md) creates a static preset.

On OStim starts, scene changes and ends, Kinetic Rig discards queued poses and waits 350 ms before rebuilding the tracked skeletons. This covers player and NPC threads and briefly pauses Kinetic Rig for all tracked actors. The guard never equips, removes, hides or moves an actor. If an NPC still disappears, record the scene, whether the whole actor or only the body vanished, and whether GT special NPC bodies were enabled. Compare the same scene with GT's special NPC body switch off. Include KineticRig.log with the report.

## Stronger lower-body motion in 0.9.7

Install the full FOMOD to get the new profiles. If you previously turned everything up to 200%, start **Butt, Thighs and Calves at 100%** on the Motion sliders page. Keep the breast settings you already like. Thighs respond more strongly than calves, and the optional SOS/TNG helpers have more travel within their existing limits. The breast and abdomen settings are unchanged.

Try **Physics → Test player motion for 3 seconds**, then resume play for four seconds. The new **Player travel** readout covers all six regions. A dash pair means the plugin recorded no successful pose writes for that region. See [motion diagnostics](MOTION-PREVIEW.md#report-missing-movement) if a region stays still.

## Choose a setup

**Accept defaults** is selected first. It applies Medium jiggle to all six regions and skips both tuning screens. **Custom** lets you pick gravity and bounciness for each region. Both routes end with the optional Native 3BA Integration screen. Choose Standard physics only to leave the original body scripts in place.

After installation, open **SKSE Menu Framework → Kinetic Rig → Motion sliders** to adjust jiggliness and gravity without reinstalling. The sliders scale the installed response. [See the recommended settings](#shared-motion-setup).

## SOS and TNG compatibility

The full installer includes a helper-only motion profile for compatible attached adult NPC meshes. **Physics → Inspect target physics** reports the targeted NPC's slot 52 armor, skin references and helper ownership. See [the troubleshooting guide](SOS-TNG.md) for missing meshes, TNG's own repair command and how to disable overlapping motion.

## Load presets and rules in game

Open **Kinetic Rig / Preset preview** in SKSE Menu Framework 3 or **Presets** in the VR panel. **Load Preset** previews one file on the player. **Save Preset** writes all 15 motion sliders to a new INI under Presets/Custom. **Load rules** remembers the selected assignment file across game sessions. **Use automatic rules** restores normal loading. Start with **Examples / Conditions.ini**. Choose **Motion sliders** (VR **Motion**) for independent jiggliness and gravity controls for breasts, butt, abdomen, thighs, calves and SOS/TNG. See [the live preview guide](MOTION-PREVIEW.md) for examples and diagnostics.

**Automatic discovery** scans Data/SKSE/Plugins/KineticRig/Presets/ and its subfolders for Kinetic Rig preset INIs. For automatic application put rule INIs directly in Data/SKSE/Plugins/KineticRig/Assignments/. Choose **Use automatic rules** if you previously selected a single rules file. Select **Physics → Reload presets** and resume gameplay. Presets saved with 0.9.4 still load and use the installed SOS/TNG response.

Search **KineticRig.log** beside the SKSE log for **[WARN]** and **winner**. The log identifies competing entries by file and line. If two mods supply the same virtual file, the mod manager determines which copy is visible to the game. Check its conflicts view for those files.

### GRIP compatibility test

When GRIP.dll is loaded, Kinetic Rig reads GRIP.ini at game load and on **Reload presets**. It follows the Touch setting FirstPersonArm. Auto uses first-person arms unless ImprovedCameraSE.dll, EnhancedCamera.dll or IFPV.dll is loaded. FirstPerson uses the separate arms in first person. Body and Both keep the body skeleton to avoid duplicate contacts. Third person always uses the body. Missing, hidden or invalid hand and forearm poses fall back to the corresponding body bone.

With GRIP events enabled, a touch or grab extends the player's stock hand capsules when HandOffset exceeds their normal 7-unit reach, up to 10 units. Both hands use the same reach because the event names alone do not identify a hand. Release and touch end restore normal reach. The camera selection also works with GRIP events disabled. Custom capsules with different geometry stay unchanged. Kinetic Rig still respects armor and physics ownership. It cannot drive nodes currently delegated to SMP or SBP.

To disable the integration, add the following optional section to SKSE/Plugins/KineticRig/User.ini. Use Enabled=1 and MatchPalm=0 to keep the camera fix alone. Click **Reload presets** after changing either INI.

```ini
[GRIP]
Enabled=0
MatchPalm=0
```

For testing, use a nearby NPC in clothes with Kinetic Rig motion enabled. Open Physics and check the GRIP line. In standard first person expect up to four redirected sources. In third person expect zero. With GRIP's default controls, hold Left Alt empty-handed, reach toward the NPC, then let go. Compare first and third person. Check the GRIP line in KineticRig.log for the camera policy. If problems persist, report camera mod, view, GRIP settings, active physics owner and whether the failure is a missed touch, a pose issue or a crash.

Kinetic Rig is a standalone CPU secondary motion and collision plugin for Skyrim. The installer includes original CBBE 3BA, UBE, BHUNP and HIMBO rig definitions, collision shapes and armor adjustments. Importing settings is optional. This project began after earlier work in the same workspace and has not undergone formal clean-room review.

## Installation and upgrade

1. Keep your matching SKSE, Address Library, Visual C++ x64 runtime, skeleton, body meshes, body scripts and chosen SMP setup. Keep mod dependencies required by those scripts. Use a test MO2 profile for the alpha.
2. Disable CBPC. Kinetic Rig refuses to start while cbp.dll is present. Keep any text files you want to import and leave files supplied by the body mods in place.
3. Choose the installation mode described above. Back up personal files before replacing an existing installation. Disable older DLL patches and check the virtual Data directory for **SKSE/Plugins/KineticRig/Defaults.ini** and **Scripts/KineticRigNative.pex**. The core installs one script. The optional native 3BA choices install five additional scripts.
   **Native 3BA Integration** is optional on the last screen. For CBBE 3BA 2.48 and the OBody collision fix, select **Native 3BA + OBody Collision Physics Fix**. Place Kinetic Rig after both mods in the MO2 left pane. See the [native installation and rollback guide](NATIVE-3BA.md) before upgrading a save. Original CBPC callers outside this integration still need a port, including BHUNP switching.
4. Start with automatic body selection. For a UBE player on a custom race, set Player=UBE in the [Bodies] section if detection chooses 3BA. Player and NPC selection are independent. See [PROFILES.md](PROFILES.md) for tuning and BHUNP selection.
5. With SKSE Menu Framework 3 installed, open **Kinetic Rig / Physics**. Check the detected CPU instruction set, active rig files and player body. The counters distinguish cached switches from full bindings. KineticRig.log beside skse64.log contains profile diagnostics. Set LogProfiles=1 for NPC details.

The primary target is Steam 1.7.104. The same CommonLibSSE-NG DLL also targets 1.6.1170, 1.5.97 and VR 1.4.15. In-game testing for this build was limited to 1.7.104.

### If Skyrim exits immediately

Version 0.9.6 fixes a startup exit when the usual log cannot open. It also fixes the FOMOD XML error at line 1, position 39. Keep your existing Native 3BA choice when replacing the old version.

1. In MO2's Data tab, confirm that the new KineticRig.dll wins and Scripts/KineticRigNative.pex is visible. On Steam 1.6.1170, check for SKSE/Plugins/versionlib-1-6-1170-0.bin from Address Library for AE. Remove any older DLL-only Kinetic Rig patches from the test profile.
2. Start through SKSE once. Press Win+R and open `%TEMP%\KineticRig-startup.log`. Check its timestamp and the version on the first line. This trace starts when SKSE calls the plugin's load function. If the normal KineticRig.log is unavailable, the trace also receives regular diagnostics.
3. If the game still closes, report the last few lines of the fresh trace, or say that no new trace appeared. A missing trace can mean the DLL never reached its load function or Windows could not write to the temporary directory. Test once with just KineticRig.dll hidden in a copy of the profile. Stop at the main menu and report whether it opens.

### Skyrim VR menu

Install [SKSE Menu Framework 3](https://www.nexusmods.com/skyrimspecialedition/mods/120352) with VR support and [ImGui VR Helper](https://www.nexusmods.com/skyrimspecialedition/mods/183466) alongside SKSEVR and VR Address Library. The full FOMOD includes the VR menu support.

Open the helper's overlay and hold a thumbstick click for Quick Select. Choose **Kinetic Rig** with the trigger. Point and pull the trigger to select a tab or edit a control. Use the thumbstick to scroll. The Native 3BA tab requires either Native 3BA installer choice. The regular framework panel (default F1) also retains the Kinetic Rig pages. Both views edit the same settings.

If the entry is absent, check KineticRig.log beside the SKSEVR log. Look for `VR menu update`, `registered Kinetic Rig for Quick Select` and, after selecting it, `drew Kinetic Rig panel`. If the last line appears but the headset is blank, use the helper's default Shift+F8 diagnostic shortcut and include its report with the logs. The framework supplies the render callback. The helper supplies VR focus, controller input and the headset panel.

## Shared motion setup

Custom opens Gravity by size and Bounciness. Each screen lists breasts, butt, belly, thighs, calves and SOS/TNG. The SOS/TNG choice requires a compatible attachment. Choosing Disabled on Bounciness leaves those bones to another mod, regardless of gravity. These choices follow the available groups on female rigs, including 3BA, UBE, BHUNP and Generic. Generic has a single breast bone per side and hips. Missing regions are skipped. The installer size choice is manual. The optional in-game breast adjustment and contact geometry fitting run independently.

| Area | Recommended gravity | Recommended jiggle | Motion style |
| --- | --- | --- | --- |
| Breasts | Medium | 4 Medium | Realistic, B at weight 0 and C at weight 100, Add Gravity |
| Butt | Off | 4 Medium | Blend |
| Belly | Off | 4 Medium | Elastic, big |
| Thighs | Off | 4 Medium | Softer spring with more follow-through |
| Calves | Off | 4 Medium | Quicker spring with shorter travel |
| SOS/TNG | Off | 4 Medium | Standard helper response |

Off removes the additional downward pull and leaves jiggle active. Small approximates the reduced breast gravity option. Medium targets the standard gravity option. Large and Extra large increase that load by 18% and 36%. The extra sizes and butt and belly gravity are Kinetic Rig extensions. Gravity response varies with the selected motion, pose and travel limits.

| Level | Breasts at low and high weight | Butt | Belly |
| --- | --- | --- | --- |
| 1 Very jiggly | Very Softness D to D | Very Soft big | Very Soft big |
| 2 Jiggly | Very Softness C to D | Intermediate Very Soft | Intermediate Very Soft |
| 3 Soft | Realistic C to C | Very Soft small | Very Soft small |
| 4 Medium | Realistic B to C | Blend | Elastic big |
| 5 Supported | Elasticity B to C | Elastic big | Moderately big Elastic |
| 6 Snug | Elasticity B to B | Intermediate Elastic | Moderately small Elastic |
| 7 Firm | Elasticity A to A | Elastic small | Elastic small |

A gives the least movement and D the most. The letters describe motion at the two weight endpoints. Each style has a distinct spring response, so the relative amount of movement can change with cadence. Reinstall the FOMOD to change choices. Back up custom INIs first. Armor and actor rules still apply. For a direct comparison use 100% jiggliness and -1 gravity, which follows the installed files. Thighs, calves and SOS/TNG scale movement input from 175% at level 1 to 40% at level 7.

The FOMOD includes 48 selectable breast profiles under Presets/Motion/. Choose a folder named VerySoft, Realistic or Elasticity and a filename from A-A.ini through D-D.ini. The left letter is weight 0, the right is weight 100. To give the player Realistic B to D, add this line to SKSE/Plugins/KineticRig/Assignments/30-Player.ini and reload presets.

    Preset = Motion/Realistic/B-D.ini | Ref:0x14

For a global choice instead, copy one file from SKSE/Plugins/KineticRig/Presets/Motion into SKSE/Plugins/KineticRig/Rigs as **22-Motion-Override.ini** in a separate mod and reload. Remove the override to use the installer choice again. The selected gravity, butt and belly settings stay active. See [validation](VALIDATION.md) for the scope of the measured fit.

## Native 3BA Integration

The new **Kinetic Rig / Native 3BA** page in SKSE Menu Framework 3 replaces the 3BA SkyUI configuration menu for the optional integration. The bridge reads the existing quest settings, armor links, group defaults and SMP actor list. It retains spell entry points and applies switches through a separate native ownership mask. The OBody mode batches collision resets. The shared PhysicsManager.json is read-only. Use a separate test save because live migration has not been verified. See [NATIVE-3BA.md](NATIVE-3BA.md).

## Live controls

Install SKSE Menu Framework 3 separately for the in-game controls. Kinetic Rig can also run with the saved INI and no menu. Open the framework with its configured hotkey and select **Kinetic Rig**.

| Page | Controls |
|---|---|
| Physics | Pause, scheduling, actor limits, budget, SBP, motion, damping, contact strength and motion test |
| Motion sliders | Six pairs of jiggliness (bounciness) and gravity controls, plus reset and menu timing |
| Preset preview | Import CBPC motion, adjust six regions, load or save presets, choose rules, run a motion test or rescan files |
| Rig options | Player and NPC body, logging, distances, visibility, skipped updates, mesh fitting, contacts, chain behavior and armor slots |
| Safeguards | Rotation history, length and rotation limits, reset thresholds, recovery and delayed pose rejection |

Adjust a control and resume play. The engine uses the new setting on its next eligible update. Global settings are saved in SKSE/Plugins/KineticRig/User.ini. File previews are temporary until explicitly saved. If saving fails, a warning appears and the live setting still takes effect. Preset files, actor assignments and armor rule tables remain editable separately. Use **Reload presets** after editing those files.

### Updating an existing installation

Back up personal settings, then replace the previous installation with the full FOMOD and disable the old menu patch. Keep the same Native 3BA choice for an existing save. Restart Skyrim and look for **Motion sliders** under **Kinetic Rig**. In KineticRig.log the registration message should contain **Motion sliders=true**.

The Motion sliders page works while physics is paused or the preset browser is open. Motion resumes on the next eligible update after unpausing. Changes to global controls save in the background after 300 ms without another edit. Wait for **Saving settings...** to disappear before quitting. A saved preset with a [Sliders] section opens as a temporary player preview. Use **Preset preview → Save Preset** to keep those changes.

If the menu stutters, see [how to measure a hitch](MOTION-PREVIEW.md#measure-a-menu-hitch).

## Asynchronous delivery

If a result is late, Kinetic Rig can reapply the last valid pose to the current animation base for less than 90 ms. Turns, teleports and chain validation still apply. Update skipping is curtailed after 50 ms. Three consecutive expired packets trigger 60 Direct updates before retrying the queue. A failed or timed-out worker switches to a separate Direct solver for the session without changing the configured mode.

The solver now builds a slot index for each result. Delivery checks independent blocks in parallel and finishes chains spanning two blocks after both are ready. Skyrim scene changes stay on the game thread. Captured jobs reuse coefficients until a binding or tuning change. Two levels of collision filtering reduce candidate work without changing contact order.

All six safeguards remain enabled. The existing 0.9.0 settings, armor table and filename assignments work unchanged. Keep Asynchronous selected to use the new delivery path.

## Presets and safeguards

The FOMOD keeps Steady and TavernStaff in **Data/KineticRig/Examples/** outside the automatic scan paths. To opt into Steady, copy the **Steady/SKSE** tree into a personal MO2 mod. It contains Personal/Steady.ini and this player rule in Assignments/85-Steady.ini.

    Preset = Personal/Steady.ini | Ref:0x14

The preset applies when the armor rules choose Individual. To change its name, rename the file and update the assignment. Select **Kinetic Rig / Physics → Reload presets**. The [tuning guide](PROFILES.md#create-a-custom-preset) covers body and armor variations.

Open **Kinetic Rig / Safeguards** to adjust motion during turns, chest segment length, added rotation, sudden animation changes, recovery and delayed pose rejection. All are enabled by default. The [verification notes](VALIDATION.md) describe the turn replay and remaining game checks.

## Armor response

| Worn item | Covered | Revealing |
|---|---|---|
| Heavy or medium | Off | Firm |
| Light | Firm | Medium |
| Clothes or no torso item | Individual | Individual |

When moving from a release older than 0.9.5, use a full installation. Old 40-Clothes, 40-Light and 40-Heavy rig files can override the new tuning. Keep personal adjustments in a separate MO2 mod.

To target armor from a particular plugin, equip it, highlight a file in **Preset preview** and use **Copy armor rule**. Paste the result into your active rules file and rescan. See [the armor example](MOTION-PREVIEW.md#assign-a-preset-to-an-armor-from-a-specific-mod). Kinetic Rig checks slot 32 by default. It recognizes medium armor and revealing items by configured keywords or item overrides. Untagged armor counts as covered. Off applies to Kinetic Rig only. To customize the table, add an INI beside Assignments/00-Armor.ini and select **Reload presets**. See [Armor rules](PROFILES.md#armor-rules) for examples and how to correct individual outfits.

## Scheduling and assignments

Both Actors and CombatActors now default to 256, including the player. If you keep an older INI, update both entries or set the sliders in the Physics menu. Dynamic budgeting protects player detail and reduces NPC work after sustained overload. It recovers in steps as frame times improve. Disable Dynamic budget to benchmark a fixed population.

**Per-actor presets** can be assigned by placed reference, NPC base, class or faction. Create an INI under SKSE/Plugins/KineticRig/Assignments. For example, `Preset = Gentle.ini | Faction:0xDEE93~Skyrim.esm` selects vanilla inn servers. Add `Preset = Firm.ini | Base:0x13BA2~Skyrim.esm` on the next line to give Saadia her own tuning. Click **Reload presets**. The main installer enables the armor table and leaves the example actor assignments commented out. To use the TavernStaff example, copy Data/KineticRig/Examples/20-TavernStaff.ini into the Assignments folder of your personal mod. If Immersive Wenches is missing, its target is skipped with a log warning. [The guide](PROFILES.md#actor-assignments) covers groups, precedence and custom presets.

Asynchronous remains the default. The optional **Adaptive** mode switches to Direct after a sustained light workload and returns to Asynchronous when the workload increases. The Physics page shows game frame time, main-thread cost, solver time, applied pose age, queue misses, dropped packets and budget pressure.

**Optional Soft Body Physics integration** works without bundling SBP or shaders. On a profile with SBP, enable its prerequisites including a compatible renderer such as Bottled Shaders. Confirm the SBP renderer in its own menu. Kinetic Rig checks for the loaded plugin, shader API and a sampled SBP frame in the current game's softbody.log. It yields a supported female 3BA or UBE player only after that signal. Without confirmation it continues simulating. Turn off detection if you want Kinetic Rig to ignore SBP. Disable overlapping body physics in SBP in that case.

SBP 0.89.21 exports no live actor roster. By default set SBP full-physics NPCs to zero. To share a crowd, match the SBP NPC count and range in both menus. Kinetic Rig estimates the nearest eligible actors. The sets can differ, particularly under load. A cooperating script can supply exact NPC references. The renderer check establishes that a frame was sampled, and cannot detect a silent stall. See [PROFILES.md](PROFILES.md) for details.

## CPU simulation

All physics calculations now run on the CPU, including spring integration, collision detection, contact resolution, rotation and chain constraints. The required FOMOD payload installs one DLL, the KineticRigNative script, the main INI and the body profiles. Start with the supplied INI and reapply personal tuning. Existing numbered rig overrides remain supported.

The solver automatically selects AVX-512 or AVX2 for collision filtering when supported by the CPU and operating system. A scalar path handles older CPUs. All paths use FP32 and the same contact and spring equations.

In **Kinetic Rig / Physics**, choose **Asynchronous** (default) to let a worker solve the batch and display its result on a later update. Choose **Direct** to finish the pose in the current update. This blocks the game thread while the solver runs. Switching back to Direct drains pending work first. **Paused** disables simulation.

The solver retains the earlier contact and motion features. It resolves up to four simultaneous contacts per bone. An XPBD pass limits relative displacement between neighboring chest nodes. An update checks slot ownership, generation, target travel and age before applying an asynchronous pose. Distance tiers reduce work for NPCs farther away.

The plugin fits collision spheres to weighted vertices from the visible body when a supported skin buffer is available. This follows applied RaceMenu and OBody morphs, including changes that leave the actor's weight unchanged. Kinetic Rig does not require OBody or a preset-name database. SKSE node updates, actor refresh requests and periodic resampling cover different update paths. If the body is hidden by clothing or the required data is unavailable, original INI shapes remain available. The BHUNP profile targets Advanced v3 and v4 in the 3.34 distribution.

### Checking the fit

Open **Kinetic Rig / Physics** after the player is visible. Check the body label and the player count in **Mesh-fitted nodes**. A supported uncovered body can fit 15 regions. A zero count means the plugin is using authored shapes for that actor. For a custom installation set LogProfiles=1 and look for Mesh records beside the actor ID in KineticRig.log. See [PROFILES.md](PROFILES.md) for settings and [VALIDATION.md](VALIDATION.md) for reproducible measurements.

## Native configuration

Kinetic Rig reads the layered settings described above, numbered INIs in SKSE/Plugins/KineticRig/Rigs and assignment INIs in SKSE/Plugins/KineticRig/Assignments. Old Kinetic Rig Profiles files and previous main INI sections are ignored. CBPC text is read only on request. Each body defines explicit bone groups, response rates, damping, displacement limits and geometry. A shared file supplies animated hands and forearms. Assignments/00-Armor.ini defines the equipment rules.

KineticRigNative provides actor and node switches, combined motion and contact mixing, editable sphere and capsule slots, actor rebinding, rig reload and a release string. See [SCRIPT-AUDIT.md](SCRIPT-AUDIT.md) for the integration guide and limitations.

The actor budget includes the player and is capped at 256. A batch can contain 8,192 simulated bones and 16,384 shape records. Capacity errors pause simulation and produce a log entry.

## Limits

This release is a replacement for motion and contacts on the supplied rigs. It does not reproduce previous presets, specialized anatomical deformation, every scene event, C++ plugin messaging, VR haptics or checks for another plugin by name. The solver retains up to the four deepest contacts per bone and fits spheres, so it cannot reproduce arbitrary surface detail. The supplied contact sources are hands, forearms, hips and the middle chest pair. Add custom sources for other meshes and accessories. General script overrides are session-local. The optional 3BA integration restores its own saved assignments at load. Automatic detection is heuristic. OBody changes to visible vertex positions can affect contact geometry. Preset-specific spring and damping adjustments still require native overrides. See [VALIDATION.md](VALIDATION.md) for test scope.

## Build

The VR client uses Dear ImGui 1.92.5 and the [ImGui VR Helper client SDK](https://github.com/alandtse/imgui-vr-helper/tree/4792f67cb2290baa507a278c99cdb0e42496ced6/api) under LGPL-3.0-or-later. The source archive includes the build scripts and pinned download hashes. After preparing dependencies, the native targets can be rebuilt and relinked with a modified SDK from the external directory. See licenses for the terms.

Use Windows x64, Visual Studio 2026 with MSVC 19.52, the Windows SDK, PowerShell 7, Python 3.9+ and the Creation Kit Papyrus tools with game script sources. Run the following from this directory.

```powershell
./tools/build.ps1 -Skyrim 'D:/SteamLibrary/steamapps/common/Skyrim Special Edition' -MeshMods 'D:/MO2/mods'
```

Use -Python with a full interpreter path if python is not on PATH. Omit -MeshMods to skip local NIF name checks. The verification command exercises the detected CPU path and the scalar reference. The build downloads checksum-pinned dependencies. The Papyrus tools run from a private build directory with .NET 4 runtime selection. No dependency on another project in the workspace is required. Build output goes under build and dist. Third-party notices are under licenses.
