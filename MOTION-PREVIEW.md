# Kinetic Rig 0.9.9 • Preset preview

## Find the motion sliders

Choose **Kinetic Rig / Motion sliders** in SKSE Menu Framework or **Motion** in VR Quick Select. The six rows cover breasts, butt, abdomen, thighs, calves and SOS/TNG. Jiggliness is the installer’s bounciness setting. The other column sets gravity. At 100% jiggliness and -1 gravity each region follows the installed preset. **Reset regional defaults** restores those values. The page works with either installation path, including when physics is paused.

## Measure a menu hitch

On **Motion sliders** or **Physics**, click **Reset menu timing**, leave the page idle for 15 seconds and note the peak and count. Reset again and drag one slider for a few seconds. Try a separate run for opening or saving a file. Note which action coincides with a hitch, the peak in milliseconds and how many callbacks took at least 4 ms.

The counters cover Kinetic Rig menu callbacks across pages, including time spent waiting for the shared settings lock. They exclude the rest of the framework, GPU rendering, background saves and game simulation outside those callbacks. A low peak during a hitch narrows the search. It cannot rule out all other work in the plugin.

## Load presets automatically

Follow [PRESETS.txt](PRESETS.txt) to use a personal preset at game load. The game scans Data/SKSE/Plugins/KineticRig/Presets/ recursively. Rule files go directly in Data/SKSE/Plugins/KineticRig/Assignments/ for automatic selection. Use **Use automatic rules** to restore those files after testing a single rules file. Check KineticRig.log for conflict warnings and winners.

## Try a file in game

1. Install SKSE Menu Framework 3 and the Kinetic Rig 0.9.9 FOMOD. Choose **Accept defaults** for medium jiggle in all six regions or **Custom** for individual choices. Both routes support live tuning.
2. Load a save, switch to third person and wear clothes that allow motion. In **Kinetic Rig / Physics**, check that a mode is selected and Breast motion is above 0%. If another engine owns the chest, switch those bones back to Kinetic Rig in the relevant mod first.
3. Open **Kinetic Rig / Preset preview**. In the dedicated VR panel choose **Presets**. Choose **Load Preset**, then **Responsive.ini**. The file is queued as soon as you click it. For a repeatable comparison, choose **Preview + 3 second motion test**. Resume play if the menu stays open. Stand still for four seconds. Repeat with **Firm.ini** to compare.
4. Use **Preview file** for normal movement without the test. The preview changes only the player, on the next unpaused update. NPC assignments, armor overrides and other physics owners remain in effect. Body-specific files only affect matching bodies.
5. Use **Revert preview** to return to the saved choice or normal assignments. A temporary selection ends on loading another save or starting a game. **Save preview for player** stores the relative filename in [Bodies] PlayerPreset in SKSE/Plugins/KineticRig/User.ini. This is an installation setting shared by saves using that INI. **Clear player default** removes it and restores normal assignments.

## Save a custom preset

1. Start from the installed rig or preview a base file such as Responsive.ini. Adjust the six pairs of jiggliness and gravity sliders on **Kinetic Rig / Motion sliders** (VR **Motion**). The **Physics** page also supplies breast motion, breast damping and contact strength.
2. Open **Preset preview** (VR **Presets**) and choose **Save Preset**. Type a name such as Tavern Walk using letters A–Z, numbers, spaces, hyphens or underscores. The .ini extension is optional. Leave the field blank for an automatic name, including in VR.
3. Choose **Save as new file**. Kinetic Rig creates `Data/SKSE/Plugins/KineticRig/Presets/Custom/Tavern Walk.ini` and selects it for preview. An existing file is never overwritten. With MO2 check Overwrite or your configured output mod for new files.
4. Use **Load Preset → Custom** to return to it later. **Save preview for player** stores the selected filename as your player default. **Save Preset** creates a new file and leaves the stored player default alone.

The file records all 15 motion sliders in [Sliders]. Older 13-slider files inherit the installed SOS/TNG values. The new SOS/TNG pair only affects active helpers on compatible meshes. If you selected a base preset for preview, the new file also includes its groups, tuning and selectors. Otherwise it uses the installed rig. Rules, armor ownership, performance settings and safeguards stay separate. The installed body rig and FOMOD choices still matter.

When previewing a saved slider file, these controls edit a temporary copy on the player. Use **Save Preset** again to keep edits as a new file. Reverting or reloading the file discards unsaved edits. Switching to **Automatic assignments** and choosing **Preview file** brings back the global controls. For ordinary presets without [Sliders], the sliders continue to change global defaults. A saved slider file assigned by a rule uses its own values in place of those defaults, only on matching actors.

## Write a preset by hand

Place an enabled Kinetic Rig Format=1 preset under Data/SKSE/Plugins/KineticRig/Presets. Subfolders are supported. Copy Responsive.ini to Personal/My Walk.ini and edit that copy to start. **Rescan files** reloads the rig library and assignments on the next unpaused update. Reopen the menu to see changes. Files must be visible to the running game through the mod manager. Check KineticRig.log for rejected profiles.

The picker lists Kinetic Rig presets. Numbered rigs, actor assignment files, other engines' configuration formats and your KineticRig/User.ini serve different purposes. The FOMOD includes 48 Motion breast responses for matching groups on any supported female body. Old 3BA/ paths resolve to Motion/ when the original path is absent.

## Browse and compare

Both browsers start under Data/SKSE/Plugins/KineticRig. **Load Preset** opens Presets and **Load rules** opens Assignments. Select a folder to enter it, **Up one folder** to return or **Refresh** after adding a file. Navigation stops at the corresponding root. **Cancel** keeps the current selection. Use loose INI files visible to Skyrim. On an error, read the file and reason, select **OK**, edit the file and try it again. A rejected selection leaves the previous setup in use.

## Try conditional rules

Choose **Load rules → Examples → Conditions.ini**. With ordinary clothing and no assigned preset, the example gives a UBE wearer Gentle and other wearers Responsive. It also assigns Medium to the player in covered light armor. The file includes the normal medium and heavy armor restrictions. Check the player status line after resuming.

**Load rules** remembers one file across saves, restarts and rescans. The path is relative to Assignments and stored in [Rules] File in KineticRig/User.ini. This choice applies to all saves sharing that INI. It replaces the automatic stack and suspends the saved player default so you can see the rules. You may still preview a player file. The armor table only applies if included in the selected file.

**Use automatic rules** clears the stored selection and restores the top-level Assignments files in filename order plus the stored player default. Files in subfolders stay out of the automatic stack. If the stored selection goes missing or becomes invalid, Kinetic Rig reports the problem, falls back to automatic rules and retries the saved path on the next rescan or game load. A rejected manual selection leaves the current configuration intact.

Use a separate line for each choice. Here is a small example.

    When = Gentle.ini | Armor:Clothes, Body:UBE, Preset:Default
    When = Responsive.ini | Actor:NPC, Faction:0xDEE93~Skyrim.esm, Armor:Clothes
    When = Firm.ini | Ref:0x14, Armor:Light, Coverage:Covered
    When = Medium.ini | Base:0xA2C8E~Skyrim.esm, Armor:Heavy, Preset:Off

Each comma means AND. The last matching When line wins. The engine evaluates the input preset once, after individual and armor assignments and any allowed player preview. One When line cannot feed another. An explicit When can override Off, so include the desired armor or coverage condition. Ownership by SMP or SBP still applies.

- Output can be a relative preset path, Individual, Default or Off. A file's own selectors still have to match.
- Armor accepts None, Clothes, Light, Medium or Heavy. Use ArmorType rows to classify medium armor and Coverage rows to mark revealing keywords or items. See the example for both.
- Body, Race and RacePlugin support wildcards. Actor accepts Player or NPC. Sex accepts Female or Male. Coverage accepts Covered or Revealing.
- Ref, Base or NPC, Class, Faction and Item match placed actors, NPC records, classes, factions and worn armor. Use typed FormIDs or editor IDs. Multiple Faction fields require every listed membership.
- Preset or PresetType matches the effective Kinetic Rig file, Default or Off. This is distinct from the name of a BodySlide or OBody shape.

## Assign a preset to an armor from a specific mod

Equip the armor and resume play for a moment. Open **Preset preview**, select the desired file in the File list and choose **Copy armor rule**. The worn item line shows the armor record detected by Kinetic Rig. Paste the copied line into your selected rules INI, then rescan. With automatic rules, put it in `Assignments/90-MyArmor.ini` beside the original armor table. For example, a fictional outfit plugin could use

    ArmorPreset = Custom/Tavern Walk.ini | Armor:0x812~Test Outfit.esp

Use the local hexadecimal FormID of the ARMO record and its originating ESP, ESM or ESL filename. The current load-order prefix is resolved at runtime. The mod manager's display name and the ARMA mesh record do not identify the armor. An exact match overrides the armor table for the winning piece, including a heavy armor Off row. A matching When line can override the result. For a conditional choice instead, try

    When = Custom/Tavern Walk.ini | Item:0x812~Test Outfit.esp, Body:UBE, Actor:Player

By default Kinetic Rig checks torso slot 32. Configure other slots in **Rig options** if necessary. When several items qualify, only the winning item is tested. Heavier pieces win, followed by covered pieces in a tie.

## Regional defaults

Outside a saved slider preview, the twelve defaults affect matching simulated groups on the next physics capture and save automatically under [Regions] in KineticRig/User.ini. Jiggliness controls movement input from 0 to 200 percent, with 100 preserving the preset. Gravity at -1 follows the authored setup, 0 removes gravitational pull, and positive values scale the pull up to 200 percent. A group without authored gravity uses a small reference drop when you set a positive value. Contact response and safety limits remain active. Missing groups and bones owned by other engines do not gain motion.

**Reset regional defaults** restores all six pairs to 100 and -1. It leaves the separate Physics controls and the selected files in place.

## Report missing movement

Choose **Physics → Test player motion for 3 seconds** while standing still in third person. A temporary vertical pulse drives each active player region. The chest and legs receive the full pulse, the butt and abdomen receive 40%, and SOS/TNG helpers receive 20% to accommodate their smaller limits. The test respects ownership and safety limits. It leaves your save and sliders unchanged.

After four unpaused seconds, check the result in the menu or the **Motion test** line of KineticRig.log next to the SKSE log. The plugin also records a short **Motion sample** after loading profiles.

- **Player travel** shows the largest change in local offset from each bone's first successful write, in skeleton units. Compare one region across settings using the same pose. Motion, gravity settling and contacts can all affect this reading. A value of 0.000 means movement rounded to zero. Two dashes mean no successful writes. Check the body profile, armor, skeleton and physics ownership. Generic has no thigh or calf groups.
- If travel changes with the slider but the mesh looks static, check whether the body or outfit has weights for the corresponding bones. A preset with its own saved sliders can also replace your global settings.
- The chest counters remain separate. Zero candidate writes mean no active player chest bones were captured.
- Candidates with zero successful writes indicate missing or rejected results. Repeat in Direct mode and compare.
- A positive local peak shows a simulated translation in skeleton units. A positive world peak shows that a scene node moved immediately after its update. Neither proves the mesh was visibly deformed.
- Changed before next capture counts previously displaced bones whose local translations changed before the next physics update. Normal animation can also do this. The count cannot identify another mod.

For a useful report include the load line, body and armor lines, **Motion test** line, camera view, active body mesh and whether Direct behaved differently from Asynchronous. Please omit identifying paths and unrelated logs.
