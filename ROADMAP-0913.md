# Kinetic Rig 0.9.13 experimental build

This combined test build covers the four development milestones since 0.9.9. Use a disposable mod manager profile and separate test save. Keep a copy of your older mod, output, saves and SKSE co-saves. Use the complete FOMOD with NBCPP and CBPC disabled. For older preset data see [regional migration](REGIONAL-PRESETS.md). The 0.9.7 tuning scale is unchanged.

## 0.9.10 · HIMBO, outfits and collision

The body-only command in [the 0.9.9 guide](PHYSICS-099.md) still works. Two new modes accept a HIMBO mod root containing CalienteTools, an XP32 male skeleton and a new ZIP name. Run these examples from the installed KineticRig folder with Python 3.10 or newer. Use your own paths.

**For future BodySlide builds**, generate a ShapeData overlay once for your installed HIMBO version.

```powershell
python himbo.py "D:\Mods\HIMBO" "D:\XP32\meshes\actors\character\character assets\skeleton.nif" "D:\MyHimboProjects.zip" --bodyslide
```

Install the ZIP after HIMBO so its source meshes win. Start BodySlide through your mod manager, build the desired HIMBO body and batch build its matching outfits with your preset. Keep your TRI files. The original project names, slider data and output paths remain in use. Recreate the overlay if HIMBO or XP32 changes. Removing the overlay requires rebuilding the affected outputs.

**For existing output**, point the converter at the folder directly above meshes. Install the resulting ZIP after the original BodySlide output. Disable it to undo the conversion.

```powershell
python himbo.py "D:\Mods\HIMBO" "D:\XP32\meshes\actors\character\character assets\skeleton.nif" "D:\MyHimboOutfits.zip" --outfits "D:\Mods\BodySlide Output"
```

Choose one workflow per mesh. Both modes follow the HIMBO SliderSets projects. Add `--only farmclothes03` to the second command for a small trial. Read KineticRig/HIMBO-Conversion.txt in the ZIP for processed and skipped files. A project without a compatible XP32 anchor or a matching output pair can be skipped. Only select the actual HIMBO output mod. The project path alone cannot prove which replacer last wrote an outfit. Keep your generated meshes private.

The tool approximates weight falloff. For truncated outfit weights it can normalize complete packed influences with total weight between 0.8 and 1.01. First-person assets and arbitrary outfit projects outside the recognized HIMBO sets are excluded. Check movement, shoulder seams, crotch seams, armor clipping, stiff plates, weight 0/50/100 and equipment changes in game. BodySlide's final exported weights still need visual verification.

**Rig options → Calibrate region** sets the small, medium and large thresholds for a normalized mesh measurement. At those points a size-blended preset receives 0%, 50% and 100%. A fallback of -1 uses actor weight. Set 0–100 for a fixed fallback. Enable measurement for inspection to see raw and calibrated values under **Physics → Inspect target physics**. Measurement alone does not create a blend. Use an imported Body distribution or automatic Shape rule. The fit slider multiplies the global mesh fit amount. Final radius scales fitting-enabled contact shapes after fitting. Start at 100%. Large radii can cause idle contact.

Imported Shape.ini rules keep manual thresholds in game units, automatic population ranges and model fallbacks. See [size rule migration](REGIONAL-PRESETS.md#size-rules-from-shapeini). HIMBO detection can recover missing per-bone lists from packed vertex influences and skin partition palettes. A skeleton node without any mesh weight stays inactive.

### Checking a clothed actor

Set `LogProfiles=1` under `[Bodies]` in User.ini, reload and resume play. After four seconds, look for `Checked` in KineticRig.log. Search for the actor's eight-digit reference ID. The `Mesh` line shows the worn model, skinned shapes and the helper mask. A garment can have an unrecognized body name and still carry valid weights. For HIMBO, `7FF` means all eleven helpers have weights. `000` means none were detected. A partial mask is normal for some clothes. Check the `Actor` and `Armor` lines too. Heavy armor can switch motion off even with a weighted body. Turn logging back off when done.

Skyrim can store a bone link in the actor's flattened skeleton while leaving the corresponding skin pointer empty. Kinetic Rig now reads these links for detection, fitting and size rules. This works with the existing converted meshes. No rebuild is needed for this fix.

## 0.9.11 · Regional editor and distribution

Under **Preset preview → Regional editor**, choose a body region, a target and an optional starting preset. Open **Advanced settings** for gravity, rotation, angular stiffness and damping and clothing responses. Select **Custom NPC distribution** to combine body, sex, weight, armor, coverage, follower, uniqueness and scene filters. Text fields support race name, faction, class, keyword, armor item and a RaceMenu morph range. All filters must match. Record filters accept editor IDs or plugin-local forms such as `0x812~Example.esp`. Missing or unsupported records cause the rule to be skipped. Check KineticRig.log.

Preview an individual region and resume play to inspect it. End the preview to revert, or save an assignment. The preview ends on a preset reload or game change. A stable reference can use a global file or **Only in this save**. Spawned FF references use save-specific assignments. Save the game after applying or removing a save-specific choice. Keep the .skse file with its save. Private assignments include a copy of the regional tuning and are matched by reference, base and region. They take precedence over file-based regional assignments. A preview takes precedence over both. Armor, whole-player overrides and physics ownership still apply.

Choose **Blend adjustments by → Measured body size** for separate small and large motion and radius values. The calibrated middle point blends halfway. **Actor weight** uses weight endpoints directly. Under **Saved editor assignments**, select a rule to reuse its tuning for a different target or remove it. Removing an assignment keeps its preset files.

## 0.9.12 · FSMP, GT Ultra and OStim

**Regional FSMP is off by default.** Leave it off for Kinetic Rig motion on locally owned bones. This hides the FSMP choice and XML editor and keeps saved FSMP requests dormant. Turning it off after a swap requests the original XML back. A third-party controller or the original XML can still own bones. GT Ultra, Shape Physics detection and separate FSMP reset commands have their own controls.

To opt in, go to **Rig options → Enable regional FSMP**. Uncheck any regions you want to exclude. For example, to allow only chest physics through FSMP, use the following overrides in KineticRig/User.ini and reload. This permits FSMP selection without assigning it to every actor.

```ini
[RegionalFSMP]
Enabled=1
Breasts=1
Butt=0
Belly=0
Legs=0
Genitals=0
Hands=0
Pelvic=0
```

In **Preset preview → Regional editor**, select the actor, region and **Region engine**. Inherit keeps the independent engine rule. Automatic clears that rule for this edit. KR requests local motion. FSMP yields the region when FSMP is loaded. Off stops local motion. While at least one region is enabled, personal XML maps freeze excluded regions and regions set to KR or Off. Clearing every checkbox works like the master switch. This cannot attach an absent physics mesh. External owners and explicit script stops take priority. Check **Inspect target physics** for the requested engine, active bones and receivers. After a switch, check KineticRig.log for the actual XML swap result.

For live FSMP editing, first create a personal per-actor XML map with [smp_lab.py](PHYSICS-099.md) and install it. Use **Rig options → FSMP editor**, choose the actor and original path, select a region and adjust mass, damping, gravity, limits or stiffness. Preview, resume play, then check KineticRig.log for the actual DynamicHDT swap result. Save writes a .krlab file beside the map. Ending the preview restores the saved settings. The editor writes separate XMLs under SMP/Live. Original XMLs stay unchanged. This is designed for ordinary FSMP bone and generic-constraint schemas. Zero-mass anchors remain static. Missing source files, externally changed paths and competing swappers can prevent application. A queued request does not establish successful playback.

For scene-only movement use the OStim participant target or a custom distribution with a scene filter. OStim must report membership. For GT Ultra use **Physics → GT Ultra for this save**, select Always, OStim scenes, OStim with player or Remove preference, then apply to the player or a stable unique eligible actor. Requires FSMP, GT Softbody, its plugin and both femalenudesuit meshes. The saved choice requests a temporary skin on the loaded actor. Removing it and resuming should restore the original. End a manual preview before saving. Test skin restoration and scene exit on a disposable save.

## 0.9.13 · Recovery, shortcuts and backups

Put overrides in `Data/SKSE/Plugins/KineticRig/User.ini`. Copy just the sections and keys you want. Reload presets to apply. Shortcuts need two or three of Ctrl, Shift and Alt plus one key. The game must have desktop focus with physics running and gameplay unpaused. A held key fires once. The primary key can be F1–F24, a letter or number, a numpad digit, Num+, Num-, Num*, Num/, Num. or a decimal or hexadecimal virtual key. Set a binding to 0 to disable it. Invalid and duplicate bindings are disabled.

```ini
[Hotkeys]
Enabled=1
ShowNotifications=1
ResetPlayer=Ctrl Shift F6
ResetTarget=Ctrl Shift F7
ResetFollowers=Ctrl Alt F6
ResetNearby=Ctrl Alt F7
Reload=Shift Alt F6
InspectTarget=Shift Alt F7
SelfTest=Ctrl Shift F8
Backup=Ctrl Alt F8

[AutoReset]
Enabled=0
Load=5, Followers, Both
SceneEnd=8, Followers, Both

[Backups]
Automatic=0
```

**Physics → Recovery and backups** includes manual resets, an automatic reset toggle, a rig self-test and backup controls. Reset target uses the console selection first, then the crosshair. Followers includes the player. Nearby uses the current simulated population. An SMP reset requires DynamicHDT. Inspect target uses the crosshair.

Automatic resets are opt-in. See Defaults.ini for all triggers. Each entry accepts Off or a delay in seconds from 0 to 300, including fractions, scope (Player, Followers or Nearby) and engine (KR, SMP or Both). Involved selects confirmed members of the matching OStim thread for scene events, or the actor that triggered an outfit, furniture or follower event. Unconfirmed participants can be missed. Outfit watches slots 32 and 52. Teleport detects a jump over 2,048 units in the same cell.

Under [ResetGuard], BlowoutDistance defaults to 50 local units for two successive samples. Set JitterAmount to count direction reversals above that amount in three seconds. StuckDistance and StuckSeconds check sustained displacement. Both optional checks start off and require a stationary character outside combat. The guard samples applied Kinetic Rig bones. [ResetLimits] defaults to one automatic reset per actor in 20 seconds and a ten-minute pause on the fourth request within two minutes. Manual resets bypass these limits.

Manual and optional automatic backups go to Backups/Profiles. Automatic copies wait 30 seconds after a saved settings or editor change and skip duplicate content. List backups, select one, preview the changes, resume to see the counts, then confirm and resume again. A changed preview is rejected. The restore creates a Before copy and merges files without deleting extra profiles. See the log for filenames. Backups cover User.ini, editor assignments, imported rules, personal preset subfolders, attachment INIs and .krlab choices. Keep matching XML maps, generated meshes, the original imported data, hand-written rules and co-saves separately. Copy only trusted .krbackup files between profiles. Remove old archives manually with the game closed.

Loading a save can also close a loading screen. If you want only the Load reset, set `Cell=Off` under `[AutoReset]`. Otherwise the earlier reset can put that actor on cooldown.

## Validation boundary

An isolated MO2 test on Skyrim 1.7.104.0 covered direct cell startup, a disposable save and reload, a delayed player reset and four converted HIMBO outfits. The player and an NPC both registered all eleven weighted helpers. Host tests cover shortcut parsing and debounce, reset scheduling, backup restoration, regional co-save data, mesh reconstruction, contacts and XML changes. Check physical keyboard input, visual motion, seams, scene membership, FSMP ownership and save-specific edits in your setup. VR needs separate testing. Keep a known-good save.
