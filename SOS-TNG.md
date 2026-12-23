# SOS and TNG compatibility test for Kinetic Rig 0.9.6

## Installation

Use the 0.9.6 FOMOD. **Accept defaults** includes medium SOS/TNG bounciness with no added gravity. **Custom** exposes both controls. To let another mod handle these bones, choose **Disabled** under SOS/TNG on the Bounciness screen. Keep your existing provider, meshes, skeleton and configuration. Disable older Kinetic Rig DLL patches when upgrading.

The new profile detects attached adult humanoid skins with compatible XPMSSE helper parents. It does not require the Native 3BA option. When that option is present, the existing 3BA scene messages pause and resume the helper group. Kinetic Rig never assigns an add-on, changes an actor's size or forces equipment onto an NPC as part of this feature.

## Two different symptoms

**The mesh is present but static.** Check the winning skeleton, the motion settings and the diagnostic below. A previous Kinetic Rig installation could accept the 3BA scene messages but did not ship motion definitions for these nodes. The new profile simulates the six GenitalsLag helpers and GenitalsScrotumLag independently, leaving the weighted animation bones under provider control. Only helpers with corresponding skin references and matching direct parents are eligible. A plain body with a lone Gen01 reference does not qualify. The response is an original spring setup. It does not import other physics configs or add new contact geometry.

**The mesh is missing.** First check the same NPC in an outfit where the add-on should actually appear. A missing attachment, a hidden mesh, a conflicting outfit or a custom body with incompatible bone names can produce the same report. Test a second NPC of the same race. Keep the provider and body assets enabled when isolating plugin conflicts. Compare with and without the Kinetic Rig patch after a restart, using the same test save. Avoid removing a scripted provider mid-save.

For the installed TNG 4.2.7, open The New Gentleman → Advanced in its MCM, assign the **Debugging key**, exit menus, aim at the affected actor, press the key and choose **I cannot see the genital!**. TNG has its own diagnostic and may try a repair. If no actor is targeted, the command can fall back to the player. Also check the provider's race settings and slot 52 rules. Other versions may use different labels.

For classic SOS, verify the affected NPC's add-on assignment and race eligibility through that provider's controls. Check for conflicts with a torso item or another item occupying slot 52. A blank slot alone does not prove that the provider failed, since providers can attach geometry through a skin record.

## Collect evidence

1. Stand near the NPC in third person and aim at them.
2. In SKSE Menu Framework, open **Kinetic Rig → Physics → Inspect SOS/TNG target**. The player has a separate button. Resume play briefly without moving the crosshair.
3. Read the result in Physics or find **SOS/TNG inspection** in KineticRig.log. Verify the reported actor ID. The inspection reads the model again and uses normal rebinding if the skin links have changed. It does not rebuild the actor or modify the save.
4. Include the diagnostic for the same NPC both with the problematic outfit and without it, together with the provider, version, skeleton and relevant physics mods.

| Result | Interpretation |
| --- | --- |
| Slot 52 | Worn armor form and originating plugin if the engine reports one. This is separate from Kinetic Rig's default torso slot 32. |
| No matching skin | No qualifying skinned geometry was found in this scan. Check the provider and mesh conflicts. The scan cannot establish what was rendered. |
| Skin nodes but no linked helpers | The skeleton may lack the expected helper parents. Check the skeleton that wins in the mod manager. |
| Linked helpers but no active motion | Check armor Off, script stops, scene ownership or an SMP reservation. |
| Active helpers | Kinetic Rig has simulation slots for these nodes. This does not prove that the mesh is visible. |

When hdtSMP64.dll is loaded, the plugin checks the winning SKSE/Plugins/hdtSkinnedMeshConfigs/MaleGenitals.xml for bone declarations. Mask 3F reserves the six helpers, 40 reserves the secondary helper and 7F reserves both. A collision-only shape does not reserve the chain. This is a conservative configuration check, not a runtime ownership API. Other filenames, custom bone layouts and other physics systems can escape detection. If another engine simulates these bones, set Enabled=0 in SKSE/Plugins/KineticRig/Rigs/12-SOS-TNG.ini and reload presets. The profile can also be tuned independently of the other rigs.

## Test limits

Host checks cover the installed TNG meshes, XPMSSE skeletons, helper selection, rule suppression and simulated motion. The reporter's save and load order were unavailable. Classic SOS assets, in-game rendering, animation handoffs and actual provider repair remain unverified.
