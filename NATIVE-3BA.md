# Native 3BA Integration · 0.9.14

This optional integration is for CBBE 3BA 2.48 with its original 3BBB.esp. It uses SKSE Menu Framework 3 for controls. The OBody option targets **3BA With Obody Collision Physics Fix 0.0.2**. Other versions and custom scripts are unverified. The ordinary physics installation remains available for other setups.

## If the connection stalls

Wait with the game unpaused. The bridge alternates between a direct quest call and a Papyrus lookup. After 12 attempts it checks every 15 seconds. **Retry 3BA connection** restarts the short interval after you resume. It only reconnects the bridge. It does not clear your actor list. Missing links to the original manager or actor list are looked up again. The DLL validates the controller, actor list, 24 records and settings before accepting a response.

Check the Native 3BA status, the 3BA attempt lines in KineticRig.log and Papyrus.0.log if enabled. A record mismatch needs matching 3BBB.esp and scripts. Standard physics works without the optional overlay.

## Install and upgrade

1. Make a separate MO2 test profile and a manual save. Keep a copy of that save and its SKSE co-save. Finish any active SMP switch and close the old MCM before saving. Back up your personal Kinetic Rig INIs.
2. Keep CBBE 3BA, 3BBB.esp, the skeleton, meshes, SMP items, spell scripts and any other dependencies of your setup. Keep your working Faster HDT-SMP installation for SMP switching. Disable cbp.dll. Install SKSE Menu Framework 3.
3. Open **KineticRig-0.9.14-FOMOD.zip**. All installation modes offer the same integration choices on the last screen. Reselect your previous integration when [upgrading](REFERENCE.md#upgrade-from-095-or-096).
   
   | Option | Behavior |
   | --- | --- |
   | Standard physics only | Default. No native 3BA integration. Existing body scripts remain in place. Legacy CBPC calls cannot switch Kinetic Rig. |
   | Native 3BA Integration | Native switching and menu. Automatically request the collision reset when OBody.dll or OBody.esp is detected and hdtSMP64.dll is loaded. |
   | Native 3BA + OBody Collision Physics Fix | Use this if you have the collision fix. Automatic mode requests the same reset even when OBody detection fails. |
4. Place Kinetic Rig **after CBBE 3BA and the OBody fix in MO2's left pane**. On the native choices Kinetic Rig must win Mus3BAddonMCM.pex, Mus3BPhysicsManager.pex, MusActorPhysicsAlias.pex and MusSOSManagerGlobal.pex. KineticRig3BA.pex and SKSE/Plugins/KineticRig/Native3BA.ini must also be visible. Check Overwrite. A third-party script replacing one of these files needs a separate port.
5. Load the test save, let the game run, then open **Kinetic Rig / Native 3BA** in SKSE Menu Framework. Wait for **3BA ready** before testing switches. Confirm the imported choices and actor list. If the page is missing, check the framework, installer option and KineticRig.log beside skse64.log.

Do not uninstall SkyUI from a working mod list as part of this upgrade. The new controller derives from Quest and has no SkyUI MCM calls. Other mods can still require SkyUI. The original 3BBB.esp contains a legacy SKI_PlayerLoadGameAlias attachment. The integration leaves that plugin and SkyUI's global scripts alone. A missing alias script can log a warning without SkyUI, and previously registered MCM entries may remain in existing saves. A fully SkyUI-free load order has not been tested.

## Controls and persistence

- The old hotkeys are imported as SKSE scan codes. The default is keypad plus (78) for the player and keypad 9 (73) for NPCs. Set a key to -1 to unbind it. If both keys are identical the player takes precedence. The NPC action uses the actor under the crosshair or casts the existing area spell in multiple mode.
- Player and NPC controls have separate gender filters, spell toggles and collision armor slots 48, 50, 51 or 60. The NPC cup selects the A–D equipment family. These are SMP equipment choices, independent of the installer jiggle. Slot and cup changes apply on the next equip.
- The actor list shows saved SMP users. Select a name to remove its SMP equipment. Clearing all listed actors requires confirmation. Changes to equipment run after the game unpauses. Let switches and quest updates finish before saving.
- The DLL reads six group flags from SKSE/Plugins/StorageUtilData/CBBE 3BA/PhysicsManager.json. If the file is incomplete or unreadable it keeps the saved flags. The first manual group change creates a per-save override. **Restore groups from PhysicsManager.json** returns to the file defaults. The DLL never rewrites that shared file.
- Key, slot, spell, logging, reset and group settings use the original quest properties plus two new override fields. Actor membership uses the original ActorPhysicsList FormList. Changes persist in the next game save. Reloading another save imports that save's values. The native code checks the controller, list and equipment links before allowing changes.
- Enabling a group releases the corresponding Kinetic Rig motion while that actor uses SMP. Disabling it permits Kinetic Rig motion subject to the actor's other rules. Match the six groups to your SMP XML configuration. A loaded SMP DLL does not prove that an XML file controls a particular bone.
- Before equipping collision armor, Kinetic Rig checks its slots for an unrelated worn item. A conflict cancels the switch and reports the occupied slot. Choose another collision slot to keep a wig, cape or accessory equipped.
- Reset pose releases Kinetic Rig's own applied transforms and renews cached motion state. The separate collision fix issues one **smp reset** after 250 ms of quiet following a successful collision armor change. Restoring the actor list or changing the group selection alone leaves SMP running. A global reset can interrupt hair and cloth briefly. Use the OBody collision reset control to disable or force the fix.
- The integration preserves the original spell entry points and hands off the six optional chain helpers plus their secondary helper. RaceMenu, OBody morph assignment, unrelated quest behavior, and the original scene event handlers stay with their mods. The native ownership model is separate from CBPC. BHUNP and UBE use their usual rigs and have no new menu adapters in this release.

## Test before continuing a playthrough

Check player and NPC hotkeys, regular and area spells, actor removal, a mixed group selection, switching after an OBody morph, and save/reload with at least one SMP actor. Confirm that assignments and slots survive and that the old MCM is no longer needed. Inspect KineticRig.log for detection, list restoration and reset messages. Report any doubled movement, missing actor or stuck equipment.

Host tests verify script field compatibility and logic. Live Skyrim migration, equipment, SMP resets, save serialization and VR input remain unverified. To roll back, restore your previous MO2 profile and pre-upgrade save with its matching co-save. Do not remove the integration mid-save and assume that the previous scripts will recover its state.
