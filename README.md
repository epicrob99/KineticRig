# Kinetic Rig 0.9.6

Kinetic Rig is licensed under the [GNU General Public License version 3](LICENSE) (GPL-3.0-only). Third-party components retain their own licenses. See [third-party notices](licenses/).

Install **KineticRig-0.9.6-FOMOD.zip**. The installer includes the menu fix, 48 Motion presets and optional Native 3BA compatibility choices. Disable older Kinetic Rig DLL patches and the separate Motion preset pack after preserving any personal edits. The [preset guide](PRESETS.txt) covers setup and conflict warnings.

## Choose a setup

**Accept defaults** is selected first. It applies Medium jiggle to all six regions and skips both tuning screens. **Custom** lets you pick gravity and bounciness for each region. Both routes end with the optional Native 3BA Integration screen. Choose Standard physics only to leave the original body scripts in place.

After installation, open **SKSE Menu Framework → Kinetic Rig → Motion sliders** to adjust jiggliness and gravity without reinstalling. The sliders scale the installed response. [See the recommended settings](#shared-motion-setup).

## SOS and TNG compatibility

The full installer includes a helper-only motion profile for compatible attached adult NPC meshes. **Physics → Inspect SOS/TNG target** reports the targeted NPC's slot 52 armor, skin references and helper ownership. See [the troubleshooting guide](SOS-TNG.md) for missing meshes, TNG's own repair command and how to disable overlapping motion.

## Load presets and rules in game

Open **Kinetic Rig / Preset preview** in SKSE Menu Framework 3 or **Presets** in the VR panel. **Load Preset** previews one file on the player. **Save Preset** writes all 15 motion sliders to a new INI under Presets/Custom. **Load rules** remembers the selected assignment file across game sessions. **Use automatic rules** restores normal loading. Start with **Examples / Conditions.ini**. Choose **Motion sliders** (VR **Motion**) for independent jiggliness and gravity controls for breasts, butt, abdomen, thighs, calves and SOS/TNG. See [the live preview guide](MOTION-PREVIEW.md) for examples and diagnostics.

**Automatic discovery** scans Data/SKSE/Plugins/KineticRig/Presets/ and its subfolders for Kinetic Rig preset INIs. For automatic application put rule INIs directly in Data/SKSE/Plugins/KineticRig/Assignments/. Choose **Use automatic rules** if you previously selected a single rules file. Select **Physics → Reload presets** and resume gameplay. Presets saved with 0.9.4 still load and use the installed SOS/TNG response.

Search **KineticRig.log** beside the SKSE log for **[WARN]** and **winner**. The log identifies competing entries by file and line. If two mods supply the same virtual file, the mod manager determines which copy is visible to the game. Check its conflicts view for those files.

### GRIP compatibility test

When GRIP.dll is loaded, Kinetic Rig reads GRIP.ini at game load and on **Reload presets**. It follows the Touch setting FirstPersonArm. Auto uses first-person arms unless ImprovedCameraSE.dll, EnhancedCamera.dll or IFPV.dll is loaded. FirstPerson uses the separate arms in first person. Body and Both keep the body skeleton to avoid duplicate contacts. Third person always uses the body. Missing, hidden or invalid hand and forearm poses fall back to the corresponding body bone.

With GRIP events enabled, a touch or grab extends the player's stock hand capsules to the configured HandOffset, up to 10 units. Both hands use the same reach because the event names alone do not identify a hand. Release and touch end restore normal reach. The camera selection also works with GRIP events disabled. Custom capsules with different geometry stay unchanged. Kinetic Rig still respects armor and physics ownership. It cannot drive nodes currently delegated to SMP or SBP.

To disable the integration, add the following optional section to SKSE/Plugins/KineticRig.ini. Use Enabled=1 and MatchPalm=0 to keep the camera fix alone. Click **Reload presets** after changing either INI.

```ini
[GRIP]
Enabled=0
MatchPalm=0
```

For testing, use a nearby NPC in clothes with Kinetic Rig motion enabled. Open Physics and check the GRIP line. In standard first person expect up to four redirected sources. In third person expect zero. With GRIP's default controls, hold Left Alt empty-handed, reach toward the NPC, then let go. Compare first and third person. Check the GRIP line in KineticRig.log for the camera policy. If problems persist, report camera mod, view, GRIP settings, active physics owner and whether the failure is a missed touch, a pose issue or a crash.

Kinetic Rig is a standalone CPU secondary motion and collision plugin for Skyrim. The installer includes original CBBE 3BA, UBE and BHUNP rig definitions, collision shapes and armor adjustments. The CBPC configuration importer has been removed. No legacy presets or conversion step are required. This project began after earlier work in the same workspace and has not undergone formal clean-room review.

## Installation and upgrade

1. Keep your matching SKSE, Address Library, Visual C++ x64 runtime, skeleton, body meshes, body scripts and chosen SMP setup. Keep mod dependencies required by those scripts. Use a test MO2 profile for the alpha.
2. Disable CBPC. Kinetic Rig refuses to start while cbp.dll is present. Preset-only mods for that plugin have no effect on Kinetic Rig. Leave any files supplied by the body mods in place.
3. Replace the previous Kinetic Rig installation with KineticRig-0.9.6-FOMOD.zip. Save any personal INI changes in a separate higher-priority mod first. Choose **Replace** in MO2 so a previous script cannot survive a merge. Check the virtual Data directory for the new KineticRig.ini and **Scripts/KineticRigNative.pex**. The core installs one script. The optional native 3BA choices install five additional scripts. Check MO2 Overwrite for stale files.
   **Native 3BA Integration** is optional on the last screen. For CBBE 3BA 2.48 and the OBody collision fix, select **Native 3BA + OBody Collision Physics Fix**. Place Kinetic Rig after both mods in the MO2 left pane. See the [native installation and rollback guide](NATIVE-3BA.md) before upgrading a save. Original CBPC callers outside this integration still need a port, including BHUNP switching.
4. Start with automatic body selection. For a UBE player on a custom race, set Player=UBE in the [Bodies] section if detection chooses 3BA. Player and NPC selection are independent. See [PROFILES.md](PROFILES.md) for tuning and BHUNP selection.
5. With SKSE Menu Framework 3 installed, open **Kinetic Rig / Physics**. Check the detected CPU instruction set, active rig files and player body. The counters distinguish cached switches from full bindings. KineticRig.log beside skse64.log contains profile diagnostics. Set LogProfiles=1 for NPC details.

The primary target is Steam 1.7.104. The same CommonLibSSE-NG DLL also targets 1.6.1170, 1.5.97 and VR 1.4.15. This build has host checks only.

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

Custom opens Gravity by size and Bounciness. Each screen lists breasts, butt, belly, thighs, calves and SOS/TNG. The SOS/TNG choice requires a compatible attachment. Choosing Disabled on Bounciness leaves those bones to another mod, regardless of gravity. These choices follow the available groups on female rigs, including 3BA, UBE, BHUNP and Generic. Generic has a single breast bone per side and hips. Missing regions are skipped. Size is a manual preference. It does not measure a BodySlide preset. Kinetic Rig still fits contact geometry separately.

| Area | Recommended gravity | Recommended jiggle | Motion style |
| --- | --- | --- | --- |
| Breasts | Medium | 4 Medium | Realistic, B at weight 0 and C at weight 100, Add Gravity |
| Butt | Off | 4 Medium | Blend |
| Belly | Off | 4 Medium | Elastic, big |
| Thighs | Off | 4 Medium | Standard thigh response |
| Calves | Off | 4 Medium | Standard calf response |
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
| Preset preview | Adjust six regions, load or save presets, choose rules, run a motion test or rescan files |
| Rig options | Player and NPC body, logging, distances, visibility, skipped updates, mesh fitting, contacts, chain behavior and armor slots |
| Safeguards | Rotation history, length and rotation limits, reset thresholds, recovery and delayed pose rejection |

Adjust a control and resume play. The engine uses the new setting on its next eligible update. Global settings are saved in SKSE/Plugins/KineticRig.ini. File previews are temporary until explicitly saved. If saving fails, a warning appears and the live setting still takes effect. Preset files, actor assignments and armor rule tables remain editable separately. Use **Reload presets** after editing those files.

### Updating an existing 0.9.5 installation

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

Choose **Replace** on upgrade. Old 40-Clothes, 40-Light and 40-Heavy rig files can override the new tuning. Keep personal adjustments in a separate MO2 mod.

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

Kinetic Rig reads SKSE/Plugins/KineticRig.ini, numbered INIs in SKSE/Plugins/KineticRig/Rigs and assignment INIs in SKSE/Plugins/KineticRig/Assignments. Old Kinetic Rig Profiles files, previous main INI sections and third-party physics presets are ignored. Recreate personal settings in the new format. Each body defines explicit bone groups, response rates, damping, displacement limits and geometry. A shared file supplies animated hands and forearms. Assignments/00-Armor.ini defines the equipment rules.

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
