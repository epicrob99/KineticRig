# Kinetic Rig 0.9.9 test build

**For 0.9.13**, enable regional FSMP in Rig options before using XML maps. See [current switching and recovery instructions](ROADMAP-0913.md) and [engine and reset migration](REGIONAL-PRESETS.md).

Install the complete FOMOD. Leave NBCPP and CBPC disabled. Back up your own SKSE/Plugins/KineticRig files and use a separate test profile and save. Reapply the installer choices you used on 0.9.8. The tuning scale remains 0.9.7. Reimport saved NBCPP data to use newly supported filters. Old generated files stay unchanged.

## Give a character different settings by region

1. Load the game, stand near the NPC and let physics run for a few seconds. Under **Preset preview**, select **Use automatic rules** if a single assignment file was selected. Clear a saved player preset or revert the player preview for player testing.
2. Open **Preset preview → Regional editor**. Choose the player, a group, OStim participants or a nearby NPC by name and reference ID. Only stable placed references can be saved individually. The list updates during gameplay. Generated FF references remain eligible for group rules.
3. Choose a region and a starting preset. **Installed rig** keeps the installed response as the starting point. For the 60 included choices, first use **Import NBCPP → Scan saved data → Save presets only**. Choose a file for the region you selected.
4. Adjust motion, stiffness, damping, axis gains, radius and contact response as applicable. 100% keeps that setting. Radius 0 removes contact geometry. The side selector applies to the new adjustments. Existing left and right edits in the starting preset are preserved.
5. Click **Save and assign region**. Resume play. Repeat for another region. **Remove this regional override** returns that target and region to the other rules. A direct editor assignment wins over editor groups. At the same group priority, later saves win. Armor, ownership and whole-preset controls still apply.

The editor writes new files to Presets/Regional and manages Assignments/zz-KineticRig-Editor.ini. It copies the previous rules to Backups/Editor-*.bak before each subsequent edit. To restore, close Skyrim and copy the desired backup over the editor INI. Keep the associated presets. In MO2 preserve the generated files in your own output mod. The editor imports applicable Tune sections from the selected preset. Whole-preset sliders and new node definitions remain separate.

**Physics → Inspect player physics** or **Inspect target physics** shows the body, armor, owner, measured sizes, active bones, contact shapes and effective selections. Resume play with the target under your crosshair and reopen the menu. KineticRig.log receives a copy. The motion test simulates movement only. Use a real contact pose to test collision.

## HIMBO body physics

The new profile supports 11 XP32 helpers for the chest, belly, butt, thighs and calves. Male add-on motion remains independent. A skeleton alone cannot make an unweighted body move. Auto recognizes HIMBO body shapes and checks for actual helper weights. For a custom shape with compatible weights, try **Rig options → Player body** or **NPC body → HIMBO**. This selection applies to male actors. Female actors use automatic detection when this choice is selected.

### Generate a personal body mod

Skip this step if the body already has matching helper weights. The generator is experimental. It targets the standard Skyrim SE HIMBO body layout, including the matching boxers shape, with a male XP32 skeleton. It uses approximate anatomical falloff. It does not convert outfits or first-person meshes.

1. Build your preferred HIMBO in BodySlide. Find the winning folder containing malebody_0.nif and malebody_1.nif, including any MO2 Overwrite. Use your actual output pair. Identify the winning male skeleton.nif.
2. With Python 3.10+ installed, open a terminal in the installed mod's KineticRig folder, where himbo.py resides. Adapt the three paths below. No Python packages are required.

```powershell
python himbo.py "D:\My BodySlide Output\meshes\actors\character\character assets" "D:\XP32\meshes\actors\character\character assets\skeleton.nif" "D:\My-HIMBO-Physics.zip"
```

3. Install the new ZIP as a separate personal mod winning both body files. Keep your original TRI files. Repeat after rebuilding the body, using a new output name. The tool creates a fresh file and refuses to overwrite a ZIP. Keep generated meshes private.
4. Test the unarmored adult actor in third person. Look for **HIMBO helpers with weights 11/11** in the inspector. Check shoulders, waist, leg seams and boxers during walking, crouching, turning and weight changes. Test armor separately. Unweighted replacement meshes will not acquire physics from the body underneath. Disable the personal ZIP to return to your original meshes.

The tool validates the SSE format, node anchors and matching vertex and partition layouts. Radically different silhouettes, alternate skeletons and other body revisions may need hand-painted weights. Testing your own build in game is important.

## Optional integrations

- **RaceMenu** supplies named morph values for Morph, MorphMin and MorphMax rules. Missing data does not satisfy a named filter. The measured blends below use weighted skin geometry directly.
- **Body and Shape blends** support Blend=Body groups and enabled automatic Shape.ini zones for the player and/or NPCs. The native scale uses the spread of weighted points near a representative helper for each zone, rounded to the configured steps. It falls back to actor weight when a zone cannot be measured. It differs from NBCPP's calibration. Auto Shape is the lowest priority. Groups and personal rules can override it. Custom thresholds, forced fallback maps and scan settings are reported separately.
- **OStim** is optional. With scene rules present, Kinetic Rig asks OActor.GetThreadID for the player and nearby actors in contact range. A participant's settings apply after an asynchronous membership check. Scene:Player requires the same thread as the player. Membership expires without fresh replies. Imported scene presets support the CBPC mode name in Integrations.ini using native Kinetic Rig physics. The SMP switching mode, GT scene switching and arbitrary scene actions are excluded.
- **GT Ultra preview** is experimental. Use a disposable test save with FSMP, GT Softbody, the GT plugin and both femalenudesuit BodySlide meshes installed. In Physics, select **Preview GT Ultra on player** or **Preview GT Ultra on target**. Only one adult female player or unique female NPC can be previewed at a time. The preview temporarily changes the actor base's skin, retains the other skin parts and hands motion to GT. Resume play, inspect and use **End GT Ultra preview** before saving or changing profiles. This is a temporary preview with no permanent GT assignment import.
- **Reset player physics (includes FSMP)** rebinds the player on resume and requests a soft reset from DynamicHDT if installed. Use an FSMP version providing that function. Automatic NBCPP reset policies are not imported.

## Optional SMP XML tool

Kinetic Rig runs on its own. These steps apply only to characters or equipment that already use Faster HDT-SMP. The tool uses Python 3.10+ and a loose XML from your own installation. It never edits the original. Use a separate profile. Do not assign the same bones to two engines.

Run from the installed KineticRig folder. Start with an inspection. Here Body.xml represents your actual file.

```powershell
python smp_lab.py "D:\My Mod\SKSE\Plugins\Body.xml" --preset Breasts=Big
```

To bake a personal override from saved actor selections, specify the original Data-relative XML path and a unique simple output filename. The optional input folder contains ManagedNPCs.json, Presets and UserPresets. The tool uses the bundled SMP choices, optional user files and personal SMP tweaks. A separate smpPresets choice takes precedence over the general regional choice. You can also specify --preset Region=Name and --adjust Region.Parameter=multiplier.

```powershell
python smp_lab.py "D:\My Mod\SKSE\Plugins\Body.xml" --source "SKSE\Plugins\Body.xml" --input "D:\My NBCPP Data" --actor Player --adjust Breasts.Damping=1.1 --output MyPlayerBody.zip
```

- Replace Player with a quoted plugin-local reference such as "MyFollowers.esp|0x812" to target one NPC. A mapped ZIP includes a new XML and a .krmap file. Install it after Kinetic Rig. On actor binding or outfit changes, Kinetic Rig queues a nonpersistent DynamicHDT.SwapPhysicsFile request from the specified original XML to the generated one. The exact source path must match. See KineticRig.log for results. Multiple maps for one actor and original are rejected. FSMP and its matching DynamicHDT script must support the API.
- Omit --actor and use explicit --preset selections to make a global loose-file override instead. It affects everyone using that file. Disable the personal output mod with Skyrim closed and restart to roll back.
- The tool handles common bone mass, gravity factor, linear and angular damping, freezing, spring stiffness, joint damping and motion limits. It matches common bone names and generic constraints. Review the generated XML before use, especially with unusual names or inherited defaults. It does not cover every custom XML dialect, live slider editing or automatic conflict arbitration with other swappers.

## Remaining differences

This is a step toward standalone NBCPP feature parity. The native solver has its own units, coverage and safety limits. It does not implement every advanced CBPC field, arbitrary custom zones, save-local individual assignments, the complete shape calibration and distribution UI, all engine switch policies, automatic reset and hotkey schedules, permanent GT selections, full backup management, a live SMP lab, or every troubleshooting and performance panel. The optional integrations, generated meshes and in-game UI still need gameplay testing.
