# Kinetic Rig

Kinetic Rig replaces CBPC for body movement and collisions in Skyrim SE and AE. It includes profiles for **CBBE 3BA, UBE, BHUNP and HIMBO**.

**[Download v0.9.14 for your mod manager](https://github.com/epicrob99/KineticRig/releases/download/v0.9.14/KineticRig-0.9.14-FOMOD.zip)** · [Release notes](https://github.com/epicrob99/KineticRig/releases/tag/v0.9.14)

**This release is experimental.** Use a separate mod manager profile and test save. Keep each save with its matching `.skse` file.

## v0.9.15 source changes

The player and nearby NPCs retain full-rate motion. Distant NPCs use lower simulation rates with interpolated poses. **Rig options → Crowd performance** lets you tune bodies and imported clothing separately. The Physics page shows how many bones are updating, interpolating or asleep.

See the [100-NPC 3BA clothing replay](benchmarks/CROWD-0.9.15.md) and [crowd performance settings](REFERENCE.md#crowd-performance). The download above is the earlier v0.9.14 release.

## New in v0.9.14

- **Give the crowd a break.** In **Rig options**, enable **Pause clothed NPCs in crowds** and choose the NPC count and radius. Defaults are 12 NPCs within 2,048 units. The switch starts off and never pauses the player.
- **Find a quiet rig.** Aim at an NPC, choose **Physics → Inspect target physics**, resume briefly and reopen the menu. Check body weights, armor rules and active bones.
- **Tune a single bone.** Under **Rig options → Bone editor and collision view**, read the player or target, resume, then pick a bone. Saved edits apply to everyone with that body type.
- The optional 3BA connection retries after slow loads. The solver softens hard landings. A new guard yields chest motion during external poses when Touching You is loaded.

[Settings, upgrade notes and testing limits](REFERENCE.md#crowds-and-bone-editing)

## What you can do

- **Tune movement in game.** Set bounce and gravity separately for the chest, belly, butt, thighs and calves. Save your settings as a preset.
- **Match movement to outfits.** Clothes keep your settings, light armor reduces movement, and full-coverage heavy armor stops it. Revealing outfits have separate rules.
- **Run physics in crowds.** Kinetic Rig uses the CPU and prioritizes your character when scenes get busy. It can track up to 256 characters, including you.

## What's new since v0.9.6

| Feature | What you can do in v0.9.14 |
| --- | --- |
| Regional editor | Try a change on one body part under **Preset preview → Regional editor**. Apply it to a group or one NPC, even for a single playthrough. |
| Preset imports | Bring over [NBCPP presets and assignments](REGIONAL-PRESETS.md) or supported [CBPC settings](CBPC-IMPORT.md) for bodies, hair and equipment. |
| HIMBO support | [Convert your HIMBO body and outfits](ROADMAP-0913.md) for physics. This release fixes missing movement in some converted outfits. |
| Faster HDT-SMP (FSMP) | Choose which body parts FSMP handles. This option is **off by default**. Switching it off keeps your choices. |
| Recovery and backups | Run a check, reset a character's physics or back up settings under **Physics → Recovery and backups**. You can turn on automatic resets and backups here too. |

Physics now starts even when you skip the main menu and load directly into a location.

## Getting started

Install SKSE and Address Library for your Skyrim version, plus the Visual C++ x64 runtime. Keep your compatible skeleton, body meshes and scripts. Add [SKSE Menu Framework 3](https://www.nexusmods.com/skyrimspecialedition/mods/120352) for the in-game controls below.

1. **Disable CBPC and NBCPP.** Kinetic Rig won't start if `cbp.dll` is present. Keep any files you want to import.
2. Install the **FOMOD** ZIP with MO2 or Vortex. Choose **Accept defaults** and **Standard physics only** for a fresh install. See [Native 3BA](NATIVE-3BA.md) for 3BA switching or [upgrade steps](#upgrading-from-v096) for an existing setup.
3. Launch through SKSE. In third person, wear ordinary clothes and open **SKSE Menu Framework → Kinetic Rig → Physics → Test player motion for 3 seconds**. Resume play, then try **Motion sliders**.

### Upgrading from v0.9.6

Back up `SKSE/Plugins/KineticRig.ini` and your personal presets. Choose **Translate 0.9.5 / 0.9.6 tuning** for Medium settings or **Custom** to reselect your old levels. Keep the same Native 3BA choice. Make sure the old INI is still available on first launch so Kinetic Rig can convert your sliders. [Full upgrade instructions](REFERENCE.md#upgrade-from-095-or-096)

## Help and details

Skyrim 1.7.104 testing covered startup, saving and reloading, and converted HIMBO outfits. VR, live FSMP switching, GT Ultra, OStim and keyboard shortcuts still need in-game testing.

[Troubleshooting and full reference](REFERENCE.md) · [Advanced setup and recovery](ROADMAP-0913.md) · [Benchmarks](https://github.com/epicrob99/KineticRig/tree/main/benchmarks) · [Build instructions](REFERENCE.md#build)

[GPL-3.0-only](LICENSE) · [Third-party notices](licenses/)
