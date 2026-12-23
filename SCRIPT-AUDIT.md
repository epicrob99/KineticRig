# Body script integration in 0.9.6

The [native 3BA guide](NATIVE-3BA.md) describes the current optional adapters. The original audit below describes the earlier unadapted scripts and explains why the integration exists. The core API retains KineticRigNative and now reports 0.9.6. The optional bridge registers KineticRig3BA. Neither mode registers CBPCPluginScript. The direct Kinetic Rig API remains available independently of the optional scripts.

## Historical audit of 0.9.2

This review covers the local MO2 Default profile. It checked loose-file priorities, supplied sources and compiled Papyrus scripts. It included 15 CBBE 3BA scripts, 18 UBE 2.0 scripts, two higher-priority 3BA overrides and three OBody HotSwap scripts. Four RaceMenu UI helpers occur in both body packages. This is a static review. An installed script may be dormant if its quest, effect, plugin or optional integration is inactive. No third-party scripts are distributed here.

**As in 0.5.0, this release is incompatible with callers compiled against the old Papyrus class.** The DLL registers one class, KineticRigNative. Rig detection, mesh fitting and simulation still work without calls from the body mod. Its existing switch scripts cannot control Kinetic Rig until adapted. Their missing calls may log VM errors. A stale script file cannot restore the old native registrations.

## Where time can go

| Component | Trigger and work | Kinetic Rig action |
|---|---|---|
| CBBE 3BA 2.48, Mus3BPhysicsManager and MusActorPhysicsAlias | Reads six SMP group flags from PhysicsManager.json and restores a saved actor list on load. All six groups are enabled in the inspected file. A switch issues up to 23 different start or stop requests. If reset is enabled, a stop can also perform 22 position writes, 22 rotation writes and six checks for alternate parent nodes. | An adapted caller can switch eligible nodes in one batch. Restore Kinetic Rig's own transforms when still present. Keep authored resets, the saved list and group choices in 3BA. |
| Mus3BAddonMCM and toggle spells | Manage keys, crosshair target, menu, multiple targets, slot selection and equipping or removing SMP items. | Keep the existing UI, actor selection and equipment logic. |
| 3BA With Obody Collision Physics Fix | Overrides both the MCM and manager. Adds a console `smp reset` after the NPC and player switch functions and after applying the saved list. | Preserve the patch. A reset may contribute to switching delay. Measure it separately before changing its behavior. |
| MusSOSManagerGlobal, SL and OStim handlers | Scene callbacks toggle up to six additional nodes and can reset their transforms. | These calls also need a port. Scene integrations stay with their owners. |
| UBE 2.0 race controllers and RegisterCustomRaceScript | Register race and vampire head-part mappings at initialization. | Keep race registration independent of physics. |
| UBE_RaceMenuMorphs, overlays, shared CBBE helpers | Create sliders, load and save presets, update morphs and register paints. | Leave RaceMenu and NiOverride state intact. |
| UBE_TNG_53Q, UBE_TNG_53M and SOS_ActorMagicEffect_Script | Manage a player spell, race or addon changes, armor and slot coverage. The TNG effect schedules a one-shot 0.1-second check after relevant events. | Leave these to the equipment mods. Kinetic Rig inspects equipped armor separately. |
| OBody HotSwap | Looks up a preset, removes old faction memberships, assigns new ones and may issue paired bounce and collision refreshes. | Port the refresh pair to RebindActor. A faction can select a native rig override. Legacy preset files are ignored. |

No direct calls to the old class were found in the inspected UBE scripts. UBE can still use the same mapped bones as 3BA. Neither body package showed a per-frame Papyrus physics solver. The main benefit is expected during switches or restoration of many actors. See [VALIDATION.md](VALIDATION.md) for the isolated timings.

## Porting a caller

Compile against papyrus/KineticRigNative.psc. Replace individual start or stop requests with SetBonePhysics for one node or SetNodePhysics for a group. Update imports and recompile scripts that use the previous class. No third-party scripts are rewritten by the installer.

```papyrus
String[] pair = new String[2]
pair[0] = "L Breast01"
pair[1] = "R Breast01"
Bool accepted = KineticRigNative.SetNodePhysics(target, pair, False)
; Reapply the same list with True when the external owner releases it.
```

SetNodePhysics accepts 1 to 128 exact names, matched without regard to case. An empty name or missing actor rejects the whole command. True as a return value means the request was accepted. A node might still be absent or disabled by its profile. SetActorPhysics(target, False) suspends the entire actor and True clears that suspension while retaining per-node decisions.

The VM callbacks queue edits by actor ID. The game thread handles skeleton access, pose restoration and slot ownership. The final request for each node before collection wins. Resuming a bone gives it a new simulation token. Other bones retain their history. The stop list is shared by callers and cleared on game load. Replay persistent state from the owning integration.

| Operation | Call |
|---|---|
| Refresh motion and collision together | RebindActor(target) |
| Reload the numbered INIs and population options | ReloadRigs() |
| Set both named channels in one operation | SetRigMix(target, "Support", 0.25, "Fit", 0.75) uses weights from 0 to 1. Invalid weights reject both edits. |
| Add or replace a sphere or tapered capsule | PutVolume(target, bone, slot, points, scaleWeight, receiver). Use four floats per endpoint in X, Y, Z, radius order. Supply one endpoint for a sphere and two for a capsule. Slot must be nonnegative and scaleWeight is 0 to 1. |
| Delete that custom volume | RemoveVolume(target, bone, slot, receiver). False selects a source slot and True a receiver slot. Geometry is shared by the roles on a dual-role bone. |
| Report an SBP NPC list | SetSBPNPCs(targets, True) replaces the estimate with up to five NPC references. Use an empty array for no NPCs or False to resume estimation. Send the complete list whenever membership changes. The list is session-local, independent of player eligibility and gated by SBP detection. No third-party adapter is bundled. |
| Read the release | ReleaseVersion() returns "0.9.2". |

## In-game checks still needed

1. Install in a test profile and check that only the Kinetic Rig API script is present from this package. Disable cbp.dll. Use one physics owner per bone.
2. With a ported caller, stop a player group and an NPC group independently, then resume. Watch the cached switch and full binding counters in the physics menu. Confirm that unaffected actors keep moving.
3. Reload a save and confirm the adapter replays saved ownership before SMP controls those nodes. Verify the right rear calf alias used in BHUNP 3.34.
4. Change an OBody preset and inspect fitted regions and faction overrides with LogProfiles=1. Also test UBE race changes, equipment and morphs. The native node-update listener and periodic resampling remain independent of the Papyrus API.

The inspected BHUNP3BControllerScript resets transforms and equips SMP items alongside its old switch calls. Preserve equipment and reset logic in a port. No BHUNP scripts, meshes or presets are included.
