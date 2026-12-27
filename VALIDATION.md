# Kinetic Rig 0.9.15 verification

The [100-NPC benchmark](benchmarks/CROWD-0.9.15.md) uses 3BA profiles, 30 imported eight-bone skirts, synthetic animation and the player. Median update time fell 13.1% in asynchronous mode and 8.5% in direct mode against commit 27c442c. Lower update rates softened distant motion. The report includes raw timing units, test limits and other crowd sizes.

The separate full-rate 3BA and UBE regression replay matched 9,600 earlier contact counts and pose checksums. Host tests cover ancestor replacement, deep parent paths, batched branch propagation, attachment priority, zero budget, settings persistence, 30/60/120 Hz game frames, interpolation, sleeping, approaching the player, contact reactivation, slot recycling, recovery, invalid inputs and teleport resets. Local compatibility checks found all 19 expected moving bones on the 3BA and UBE meshes and passed the 3BA and OBody bridge checks.

Live Skyrim verification remains open. Check near-to-far transitions while turning the camera, equip and remove a skirt, switch OBody presets and verify independent SMP ownership. Compare the Physics counters with BatchBranches enabled and disabled on the same save. Check for pose pops and stale mesh fits. The host replay does not exercise engine scene writes or measure FSMP costs.

## Kinetic Rig 0.9.14 verification

Local tests exercise the count and distance boundaries, player and armor exclusions, equipment retention, released motion slots, script stops, reactivation, settings persistence, exact bone targeting and collision projection. The native bridge test covers retry timing and the two dispatch routes. Compiled script property types and record IDs were checked against local 3BA and OBody fix files. The collision diagram ran in a host ImGui context using SKSE Menu Framework 1.90.8.

In a synthetic 3BA center-bone replay, vertical travel at 600 units per second stopped after half a second. The guarded peak versus the same job with the chest flag off was 1.456 vs 1.768 units at 30 Hz, 1.523 vs 1.842 at 60 Hz and 1.568 vs 1.861 at 120 Hz. Both scalar and AVX2 runs settled. This compares the solver path within this build. It does not quantify visual improvement in Skyrim.

Live verification is still needed for modded saves, Touching You poses, 3BA script startup and crowd transitions. The older in-game observations below are specific to their named releases.

## Kinetic Rig 0.9.13 verification

An isolated portable MO2 profile on Skyrim 1.7.104.0 ran the SKSE plugin in the Bannered Mare with XP32, SKSE Menu Framework and converted HIMBO clothing. CBPC, NBCPP, FSMP and OStim were absent. A separate local test plugin requested a named disposable save and reload and equipped four outfits without saving those changes. It is excluded from the release. The direct start and the reload each produced a seven-rig check with no invalid transforms or detached bones. The player-only KR reset fired after load with Cell and Teleport disabled.

On the weight-15 NPC wearing Farm Clothes 02 the engine exposed all eleven helper transforms through the flattened bone tree and left their skin node pointers empty. With direct pointers alone this actor had zero active helpers. The corrected lookup found eleven moving bones and fitted all eleven. At weight 100 the player reached the same result in Farm Clothes 01 and 02, barkeeper clothing and the blacksmith outfit. The original heavy iron cuirass suppressed motion. These checks establish live binding and recovery for this setup. They do not grade clipping or visual quality.

Use the build/roadmap/Release binaries for this version. Run checks.exe, checks.exe --regional, checks.exe --walk and checks.exe --maintenance. The startup fixture registers a simulated SKSE serialization interface and checks actual co-save callback dispatch including a remapped base, an unresolved form, GT policy data and revert. Check tests/himbo.py D:/MO2/mods --all against local assets. This fixture uses a temporary directory and creates no mod manager output.

The local sweep converted 191 of 192 recognized BodySlide source projects and 183 existing mesh pairs. One Dragon Aspect project had no XP32 anchors and three effects had no output pair. Tests checked every exported shape for neutral transforms, skin weights, packed vertex data, palette contents and topology. The real BodySlide application and the rendered outfits have not been validated. Verify the gameplay cases and rollback described in [the release guide](ROADMAP-0913.md).

The maintenance suite runs the plugin's FSMP routing code against a simulated DynamicHDT callback. It checks accepted, rejected and timed-out swaps, mixed ownership, scene exit, preview rollback and removal of a map. Actual DynamicHDT operation still needs a game session.

The maintenance suite also covers the default FSMP opt-out, individual exclusions and restoring the original XML when disabled. It exercises fractional delays, OStim participant isolation, repeated direction reversals, sustained displacement, limits and recovery file precedence. The regional suite checks EngineOverrides.ini targeting and bystanders, engine rules combined with tuning, scene exit and explicit automatic overrides.

For a local NIF replay, run `python tests/himbo_skin.py build/roadmap/Release/checks.exe path/to/private-overlay.zip` with NumPy installed. Replace the ZIP with `--built HIMBO_ROOT SKELETON OUTPUT_ROOT` to convert and replay existing output in a temporary folder. The script supplies the actual vertex bytes and partition palettes to the C++ helper detector and compares them with NiSkinData. It checks the central-axis spans against NumPy quantiles. This exercises the native calculations without rendering, the live engine pointer layout or the BodySlide GUI.

## Earlier 0.9.9 verification

## 0.9.9 experimental features

Run tests/himbo.py with a local MO2 mods path. The host checks rebuild both weight variants, the HIMBO SOS and Vanilla references, verify 11 helpers and their inverse bind transforms, and compare skin, packed vertex and partition weights, vertex attributes and triangle topology. These are local inputs. No third-party mesh belongs in the distributed installer.

The --regional suite adds unweighted, partially weighted and fully weighted male skins, contacts and release, body-size blend endpoints, keyword and morph ranges, player scene membership, XML map precedence and regional editor save/remove checks. tests/smp_lab.py checks inherited XML parameters, per-actor tweaks, static anchors and XML output. It uses the supplied example if available.

Live checks are still required for actual mesh placement and seams, player and NPC movement, layered outfits, RaceMenu interface exchange, OStim thread membership, FSMP swaps and soft reset, GT Ultra temporary skin and rollback, interaction with other mods, VR, game reload, performance and MO2 output. Use a disposable profile and save. See [test instructions](PHYSICS-099.md).

## Arm contact regression

The local XP32 female skeleton places each hand about 16 units along forearm Z and each middle finger base about 7 units along hand Z. The 3BA hand skin transforms confirm this direction. With hand weight above 0.35, 21 of 644 sampled hand vertices per side fell inside the old capsule and 222 inside the corrected capsule on both local weight meshes. This measures bind-space alignment only.

Run `checks.exe --walk` from the project root. The rotated-pose test keeps the wrist or elbow away from the receiver. It reproduces a miss with the earlier geometry and checks displacement and release with the shipped profiles for both arms, the same actor and another actor, 3BA, UBE and BHUNP, at 30, 60 and 120 FPS. It runs scalar and accelerated solves. Verify the two menu counters, unintentional resting contacts, GRIP reach, mesh deformation and actual animations separately in Skyrim.

## Standalone regional import

Run the Release checks executable with --regional from the project root. The host fixture exercises all 60 stock presets, both menu steps, a user override, export twice without replacement, fresh loading without import or stock data, filter exclusions, conditional and direct priorities, weight blending, independent left and right gains, contact radii, player preview, heavy armor, disable, malformed JSON and selection replacement. The optional archive test in tests/compat_archives.py compares generated files from the supplied 0.1.7.0 archive against the bundled data.

In a separate MO2 profile, test an imported player, two NPCs with different combinations and a bystander. Compare movement and contacts in clothes and heavy armor, after an SMP handoff and after loading a new save. Confirm generated output remains visible after removing the input copy. Check Disable imported rules and a second import. Native tests do not establish visual equivalence, real save behavior or file redirection.

## Integrated update and personal settings

The FOMOD test checks all three setup choices. Translate 0.9.5 / 0.9.6 tuning installs the full core and all 12 recommended motion files. Every route installs Defaults.ini, offers Native 3BA integration and excludes User.ini and the legacy KineticRig.ini.

The native tests cover sparse overrides, changes to defaults, version detection per file, one-time conversion, backups, empty selection resets and removal of the legacy file. Simulated SKSE startup exercises successful registration, failed registration, an unavailable user path and old, current and newer settings. Live MO2 and Vortex installation, virtual file redirects and Skyrim playback still require in-game testing.

## Equipment, size, scene transitions and upgrades

The optional host tests below use local inputs outside the distributed files. Run from the project root after a Release build.

* `python tests/compat_archives.py build/native099/Release/checks.exe` reads the supplied archives. All 47 CBPC Equipment Physics 1.3.0 placements produced motion and settled in Loose and Tight at 30, 60 and 120 FPS. The player-only maps produced no NPC bindings. Both player and NPC maps were checked. Shape Physics 1.2.0 supplied 1,630 text profiles, tested as 412 non-overlapping selections. The scan, conversion and native INI reader accepted all selections. The test also checks the controller identifiers in both Shape scripts and the six OStim event names in GT Softbody 3.40.
* `python tests/fit.py D:/MO2/mods build/bhunp build/native099/Release/checks.exe` samples local body meshes and TRI deltas. At a fixed weight, chest drive percentages on the test 3BA mesh were 0 for BreastsGone and both BreastFlatness variants, 28 for BreastsSmall, 97 for the base, 119 for Breasts and 123 for BreastsNewSH. UBE measured 45 and the two BHUNP bodies 123. These are measurements of specific builds. The algorithm assumes standard model axes and torso height. It falls back to authored settings if the required bands are missing.
* `python tests/upgrade.py` requires the archived 0.9.5 and 0.9.6 release bundles, matching local rig libraries, CMake and Visual Studio. It builds the same slider-aware replay driver against each release's headers and library. It merges a complete 0.9.9 installation over the old one, runs migration twice, removes the original INI from the test installation and compares the results at 30, 60 and 120 FPS. Both Medium and custom cases use the 2 Hz input described below. The test requires byte-identical breast and abdomen translations and rotations at three actor weights. Hip, front thigh, rear calf and pooled SOS/TNG helper RMS translation must each stay within 5% of the old replay. This tolerance applies to those test cases only.

Live testing remains necessary. Check weapon draw and sheath with the actual XPMSSE placements, a mixed Shape and GT scene, GT's optional NPC replacement body, player and NPC-only OStim transitions, and OBody swaps while keeping weight unchanged. Compare with the same scene and OStim thread count before updating. The disappearance report has no confirmed root cause. No third-party runtime or game was launched for these tests.

## CBPC import and attachment checks

Run `checks.exe --import` from the project root. The fixture drives the menu callbacks, scans split files, checks duplicate handling and weight interpolation, saves and reopens a body preset and verifies that repeated imports keep both files. It tests hair, skirt and earring selection with body motion turned off, checks sex and Dynamic Hair Physics exclusions and rejects invalid values and an edited structural target. The solver replay drives each attachment for two seconds and checks bounded motion and settling at 30, 60 and 120 FPS. The packaging script runs this fixture. Use `checks.exe --import "path/to/SKSE/Plugins"` for a read-only scan of a local preset with output in a temporary installation.

The bridge tests cover an occupied slot at each end of the biped range, multi-slot masks and existing 3BA armor. Live verification still needs the affected items. Equip and remove each item with the selection enabled, check the player counts, change outfits, switch 3BA modes, reload a save and disable imports. Verify that conflicting equipment stays worn and that group changes alone leave SMP running. The fixture does not exercise an actual Skyrim scene graph, equipment manager or SMP engine.

## Slider conversion

The version belongs under [Tuning] in personal settings and [Sliders] in a snapshot. The reader treats missing versions, 0.9.5 and 0.9.6 as the previous scale. New files use TuningVersion=0.9.7. Defaults.ini does not supply the version for personal settings. Global and snapshot percentages are absolute alternatives and never multiply each other.

For a matching installer level, divide butt jiggle by the new inertia multiplier (1.1 at levels 1–3 or 1.35 at levels 4–7). For thighs, calves and SOS/TNG, multiply by 0.0906, 0.0878 and 0.58 respectively. The latter factors use the old to new vertical RMS ratio at 60 FPS. SOS/TNG pools all seven helpers because they share one slider. Results round to the nearest whole percent, with a minimum of 1 for positive inputs. Zero remains off. Different frequencies, armor presets, custom rig coefficients and individual helpers can differ.

## Regional response in 0.9.7

The slider replay in tests/tuning.py uses the installed Medium settings and the same capture path as the plugin. It drives a 0.65-unit vertical sine wave at 2 Hz for six seconds followed by three seconds at rest. The figures below are RMS translation in skeleton units from seconds three through five at 60 FPS. The 3BA actor has weight 50, upright axes, no contacts and no added gravity on these regions. The 0.9.6 comparison uses the same replay with the previous installer files.

| Region | 0.9.6 at 100% | 0.9.7 at 100% | 0.9.6 at 200% | 0.9.7 at 200% |
| --- | ---: | ---: | ---: | ---: |
| Butt | 0.1179 | 0.1582 | 0.2320 | 0.3098 |
| Abdomen | 0.3354 | 0.3354 | 0.6666 | 0.6666 |
| Front thigh | 0.0051 | 0.0568 | 0.0103 | 0.1137 |
| Rear calf | 0.0024 | 0.0271 | 0.0048 | 0.0542 |

At 30, 60 and 120 FPS the test checks 0%, 50%, 100%, 150% and 200%, increasing response on all four regions and seven optional helpers, settling and identical chest output while the other sliders change. These figures describe bone motion under a specific input. Actual visible motion depends on animations, mesh weights and equipment. The older reference fit below predates the hip retuning.

## 0.9.6 startup and installer

With the 0.9.5 plugin objects linked to a private log directory, making KineticRig.log a directory caused the Windows test process to exit with 0xC0000409. The [CommonLib initialization code](https://github.com/alandtse/CommonLibSSE-NG/blob/v12.1.0/src/SKSE/API.cpp) opens the default log inside a noexcept call. The new DLL disables that sink, closes each startup record immediately and uses a separate temporary trace. The [Papyrus wrapper](https://github.com/alandtse/CommonLibSSE-NG/blob/v12.1.0/src/SKSE/Interfaces.cpp) looks up the VM during registration. The plugin now queues the callback directly through SKSE at startup.

Tests/loader.py checks the shipping DLL exports and AE metadata. Tests/startup.py relinks the same plugin objects with a private log directory and a simulated 1.6.1170 runtime. It exercises SKSEPlugin_Load, blocked log destinations, CBPC, absent scripts, missing or mismatched Address Library headers, truncation, unavailable interfaces and rejected registrations. A rejected listener after successful Papyrus registration leaves the DLL mapped with callbacks inactive. The test does not run the game VM or resolve game addresses. The player's cause remains unconfirmed.

Tests/fomod.ps1 reads ModuleConfig.xml from the finished archive and runs the [Nexus installer conversion](https://github.com/Nexus-Mods/fomod-installer/blob/master/src/InstallScripting/XmlScript/XmlScriptType.cs) and XmlScript 5 schema validation in .NET. Version 0.9.5 reproduces the invalid NUL at line 1, position 39. Version 0.9.6 uses double quotes around the encoding so the installer removes it before writing UTF-16. Verify installation in Vortex and MO2 and a real SKSE launch on 1.6.1170 separately.

## Single installer and conflict reporting

The installer test checks both setup routes for the patched DLL, all 52 presets and inactive example files. It copies the bundled Steady example into a temporary installation only for the turn replay. The host checks cover automatic nested discovery, exact relative path selection, duplicate path priority, multiple overrides of one target, actor and armor precedence, matching When rows, diagnostic suppression and persisted explicit rules with valid conflicts. These checks do not simulate hidden mod-manager files.

## 0.9.5 menu update

Run checks.exe --smf with the absolute path to a trusted local SKSEMenuFramework.dll (tested with 3.14.0.0, ImGui 1.90.8). The standalone test creates a private test context with the framework exports and no combo picker, draws the regional controls in a 450 × 350 window, checks all 12 sliders for visibility, clicks SOS/TNG gravity and times 1,000 idle frames. The DX11 WARP VR tests exercise the Motion tab and the last slider with simulated controller input, with and without Native 3BA. These tests do not launch Skyrim or measure actual game frame rates.

The regular checks compare 180 Windows INI writes with a simulated continuous drag of 180 changes at 8 ms intervals. The queued path must issue zero writes while dragging, one final write after 300 ms, and preserve the last value on disk. A separate test injects a partial save failure and a newer edit during a write, then forces a flush as on reload. Times exclude the final deferred write from the queued UI cost.

## SOS and TNG compatibility

Run tests/addon_mesh.py with the local MO2 mods directory. It reads skin-instance bone references in ten local TNG meshes, two plain-body controls and parent links in four XPMSSE skeletons. Run checks.exe --addon with the same directory for the installed 3BA, UBE and Softbody MaleGenitals.xml files. Regular checks exercise the seven helper slots, partial linkage, no attachment, rule suppression, script stops, XML conflicts and settling at 30, 60 and 120 Hz. The bridge test includes scene ownership. A separate local inspection of the 20 3BBB.esp bridge armor records found only slots 48, 50, 51 and 60.

The tests validate host behavior and specific installed assets. No classic SOS installation, Skyrim scene or reporter save was available for direct testing. A missing provider mesh remains a separate problem. See [SOS-TNG.md](SOS-TNG.md).

## Saved preset and rule files

A temporary installation exercised Save Preset, cancellation, automatic names, duplicate refusal, restricted filenames, a copied base preset, all 15 slider values, rejection of an invalid range, player edits and independent NPC scaling. The rules test wrote the selected relative path through the Windows INI API and loaded it into fresh library and assignment objects. It exercised missing or malformed files, failed persistence, automatic restoration and clearing the selection. A mocked clipboard captured the exact armor assignment. A synthetic record resolver distinguished regular and light plugins with the same local armor number. Actual in-game clipboard access, MO2 file routing, VR keyboard input and game restarts require gameplay testing.

## Live preset and rule files

Host tests drive the menu callbacks through nested folders, back to the parent and into a malformed preset. They check the line diagnostic, modal close, preservation of a previous valid preset, rejection of partially valid rules, the bundled example, matching across fields, last-match precedence and restoration of the automatic set. Twelve slider edits and a reset round-trip through a temporary INI. Cached physics jobs are checked for all six regions. Actual game frame timing and rendered body motion with the new controls still require an in-game test.

## Motion preview

- Replayed a female UBE player at weight 100 with the reported race, clothes and no armor. Both bindings produced 19 moving bones with the logged middle chest gain and damping. At 60 Hz, a three-second test drive with one-frame delayed delivery produced peak absolute vertical offsets of 0.5858 skeleton units in both default cases, 0.1520 for Firm and 1.5344 for Responsive. These measurements come from a synthetic three-node chain. They do not measure rendered pixels or establish why the user saw no motion in 0.9.2.
- Tested indexed paths, an invalid file, a nested preset, save and reload, reverting, clearing, player isolation, armor suppression and a mismatched body. Also exercised ticket invalidation across loads, bounded skipped updates, recovery after expired packets, held offsets, teleport rejection and reset handling. The tests use host callbacks and a temporary INI.
- In Skyrim, try [the four-second check](MOTION-PREVIEW.md) with the same player in both Asynchronous and Direct. Check the actual mesh, SMF close behavior, save load and animation order in game.

## GRIP 0.9.3 test build

- Read the supplied GRIP.ini with the production parser using checks.exe --grip path/to/GRIP.ini. Checked Auto with and without a full-body camera, explicit modes, overlapping simulated event pairs, hidden or malformed transforms and missing nodes.
- The walking suite puts a player body hand out of range and the first-person palm near a separate NPC. The short capsule misses. The redirected and extended palm contacts the NPC and the response settles after release. The fixture passed on 3BA, UBE and BHUNP on AVX2 and scalar paths.
- These are synthetic poses. GRIP's real event timing, first-person world transforms and interaction with animation hooks require a game session. The original Nexus report was unavailable during this test. No crash or complete incompatibility was established.

## VR menu update

- Queried the built DLL with simulated SKSE interfaces. Both 1.4.15.0 and 1.4.15.1 now pass alongside 1.5.97. Unsupported revisions and editor mode fail. Both plugin exports report 0.9.5.
- Ran vr_checks twice using a mock ImGui VR Helper interface, the real client SDK and an offscreen D3D11 WARP texture. Tested absent and late providers, repeated startup calls, a delayed render target, panel pixels, trigger-driven checkbox and tab changes, explicit focus release, focus loss and reopening. Both the four-tab standard and five-tab Native 3BA layouts passed.
- These checks simulate the framework's render event and the helper's focus and wand data. They do not exercise the game's load order, headset compositor or physical controllers. On a VR system check Quick Select, switch to another overlay and back, then verify the same changed setting in the regular framework panel.

## Optional 3BA bridge

- Built the Windows x64 DLL and compiled the core Papyrus interface and five optional scripts with the Creation Kit compiler. Verified both script overlays and the default selection using the FOMOD schema and simulated folder installation. The default installs only the core script.
- Compared compiled Papyrus property fields with CBBE 3BA 2.48 and 3BA With Obody Collision Physics Fix 0.0.2. All 41 controller, 11 manager and one alias auto-property names and types were retained. The quest controller now derives from Quest. It has no SKI_ConfigBase dependency. The check also verifies original 3BBB.esp quest and FormList IDs, player and manager links, 20 armor references and three spell references.
- The integration tests exercised all 64 group masks, independent scene flags, existing manual restrictions, player and NPC slot mappings, all four cup choices, key changes, spell and menu controls, list commands, clear confirmation, SMP availability and OBody reset policies. The installed PhysicsManager.json parsed as all six groups enabled. The installed SKSE Menu Framework DLL contains the expected control export names.
- The base solver and walking regressions, 210 regional pairings, 48 optional presets and turn tests were rerun. The earlier 0.9.3 performance figures do not measure native switching overhead.
- No live game, MO2 profile or save was changed. These tests cannot validate the Skyrim VM's reattachment of old script instances, pending calls or actual save round trips. Equipment, game input, displayed UI, OBody collision reset behavior, scene handoff and VR remain in-game checks. Follow [the upgrade guide](NATIVE-3BA.md).

Run build/native095/Release/bridge_tests.exe with an optional path to PhysicsManager.json. To repeat the read-only installed checks, run Python on tests/3ba_compat.py with the base 3BA and OBody collision fix mod folders as its two arguments after compiling the scripts.

## 0.9.3 alpha verification

## 3BA motion comparison

The reference was the supplied CBBE 3BA Physics Config Reinstaller 1.33. Its three breast styles and two butt and belly styles were evaluated offline with a host adaptation of the CBPC 1.8.2 general bone update. The comparison covers isolated bone motion. The reference harness, third-party INIs and source are excluded from both release and source archives. Users need no reference files.

The baseline fit used separate sinusoidal sweeps at 1.25, 1.75, 2.25, 2.75, 3.25 and 4 Hz. Translation and rotation have separate spring response, damping, quadratic stiffness and coupling to parent velocity. The breast size profiles control both loaded displacement and a separate rest adjustment. The response table in tools/3ba-response.json holds the resulting Kinetic Rig coefficients. Python is only used to build and validate the packages.

For comparison, tests/tuning.py generates ten seconds of motion at 60 Hz with three seconds at rest, five seconds of lateral and fore-aft waves with a vertical sweep from 1.1 to 4.1 Hz, then an abrupt stop and two seconds of settling. The comparison helped refine travel limits and gravity, so it is a calibration check. The native host loads the packaged INIs at weights 0, 50 and 100. The comparison uses left-side bones and the belly with fixed upright parent axes, unit scale, close detail and no contact. Each breast result pools three bones.

The table gives root mean square error divided by the reference signal's root mean square over the seven seconds after motion starts. Each signal has its settled position subtracted first. Rotation uses half the antisymmetric part of each rotation matrix, which approximates a rotation vector for small angles. Lower is closer. The results describe these inputs only.

| Area and reference | Kinetic Rig jiggle | Gravity | Translation error | Rotation signal error |
| --- | --- | --- | ---: | ---: |
| Breasts, Very Softness D to D | 1 | Medium | 2.26% | 4.66% |
| Breasts, Realistic B to C | 4 | Medium | 5.50% | 5.53% |
| Breasts, Elasticity B to C | 5 | Medium | 2.98% | 0.86% |
| Butt, Very Soft small | 3 | Off | 0.53% | 1.05% |
| Butt, Elastic big | 5 | Off | 0.53% | 0.65% |
| Belly, Very Soft small | 3 | Off | 2.94% | 0.27% |
| Belly, Elastic big | 4 | Off | 0.06% | 0.15% |

Upright breast rest positions at Small and Medium were within 0.001 skeleton units of the corresponding reduced and standard gravity choices in this test. Off is true zero added gravity. Large, Extra large, gravity for butt and belly, and intermediate jiggle levels with no direct counterpart are custom choices. No exact correspondence is claimed for inverted poses, optional extra inversion correction, collisions, full skeletal chains, armor, extreme motion, mesh morphs or asynchronous delivery. Skyrim and the MO2 installer UI have not been run for this release.

## Package tests

The installer test reads the packaged XML, evaluates all three setup choices, checks the tuning pages and verifies the optional integration on every installation route. Accept defaults installs the exact same 12 files as the recommended Custom choices. At 60 Hz the resulting pose files match byte for byte. A separate replay selects Disabled for SOS/TNG with maximum gravity and checks that no helper remains active. Legacy 13-slider presets still load. A partially specified SOS/TNG slider pair fails validation. These checks run outside the actual MO2 and Vortex interfaces.

The package script checks the FOMOD schema, required files and binary hashes. It tests all 35 size and jiggle pairs per region, giving 210 regional checks across six regions. Breast, butt and belly use three actor weights. The extra trace covers a thigh, a calf and seven linked add-on helpers. The no-gravity motion test verifies decreasing pooled displacement from level 1 to 7. Separate mixed installations run at 30, 60 and 120 Hz. The tests cover rotation caps, mirrored yaw, gravity ordering, preset precedence, all 48 bundled style and weight paths, and matching group bindings across 3BA, UBE, BHUNP and Generic. The main motion trace uses 3BA. Other rigs are checked for shared settings on present groups and unchanged unrelated groups. The contact and 180-degree turn suite runs on the base files and three selected configurations, including both extremes. These are host regressions. They do not test headset or game compatibility.

## Earlier results

## Kinetic Rig 0.9.2 alpha verification

Windows x64, MSVC 19.52, Intel Core i9-14900K. This build was tested outside Skyrim. No live game or installed MO2 profile was changed.

## Live settings

Host tests drove the 18 new Rig options settings with simulated UI input, saved them in a temporary INI and read them back with the normal loader. Tests checked individual body refreshes, armor slots, the final-slot guard, range limits, mesh refresh and idle rendering. A two-contact test changed the maximum from one to two with persistence disabled. The next solver update responded to the second contact without reloading profiles. The installed SKSE Menu Framework 3.24.0.0 DLL exported all functions used by the three pages.

The host tests do not render the actual menu. In a test profile, verify that KineticRig.log records all three pages. Change contact strength, a player body selection, a mesh setting and a safeguard. Resume play after each edit. Check that changes appear without a manual reload and persist across a restart. The framework is optional and distributed separately.

## Asynchronous delivery

The new delivery test reorders 513 jobs, drops slots, changes generation tokens and injects invalid transforms and jumps across block boundaries. It checks delivered poses against linear lookup, including release of all three chain members if one is stale. Capture tests cover live tuning, changing bindings, clearing old chain membership and avoiding compounded scaling. Game objects remain on the game thread. The [0.9.1 benchmark report](https://github.com/epicrob99/KineticRig/blob/main/benchmarks/BENCHMARK-0.9.1.md) compares original CBPC, 0.8.0 alpha 3 and 0.9.0 on the same host.

The previous 0.9.1 release’s 77,400-update replay used the same six safeguards as 0.9.0. Asynchronous median completion time for 100 moving actors was 0.326 ms, compared with 0.403 ms in 0.8.0 alpha 3. At 256 it was 0.643 ms, down from 0.836 ms. During continuous turns the corresponding results were 0.344 and 0.657 ms. Those pooled tests include BHUNP and use a different workload from the 40-case crowd replay below. The 100-actor 16-bone comparison had a slightly higher asynchronous p95 and caller median than alpha 3.

## Turn and distortion checks

The packaging script extracts the main installer and the optional Steady add-on, verifies the player and armor selections and runs tests/turns.cpp. The test holds a contact on one side of a three-node chest chain and rotates its parent frame by 180 degrees over 1, 2, 4, 8 or 16 updates. It runs 3BA, UBE and BHUNP at 30, 60 and 120 Hz using both the base tuning and Personal/Steady.ini. The delayed test feeds the preceding solve through the full indexed delivery and chain checks used by the plugin.

| Cases with at least one wrong-direction response out of 90 | Fresh | One update late |
|---|---:|---:|
| 0.8.0 alpha 3 archived replay | 33 | 51 |
| 0.9.0 alpha | 0 | 0 |
| 0.9.1 alpha | 0 | 0 |
| 0.9.2 alpha | 0 | 0 |

The new delayed test rejected 126 stale samples. Every case required renewed contact, release and teleport reset. The largest lateral response after the separate 12-unit translation was 0.9889 units on all four builds. Detailed output is in build/turns-092.csv. The archived run simulated delayed delivery using position alone. This synthetic contact test cannot establish the incidence of visual distortion during play.

The host suite also exercises sibling and parent-child segment limits without XPBD, isolated recovery and re-engagement, invalid input, angular caps, safeguards loaded from INI, nested paths, ambiguous names and file renames. Live testing should include rapid turns, animation transitions, OBody swaps, outfit changes, menu persistence and save reloads.

## Mesh-aware contacts

The optional fixture reader checks all 19 mapped node names in each reference and extracts actual vertex positions, skin-to-bone matrices, indices and weights. It runs the C++ fitter on the resulting bone-local samples. The last case applies the installed 3BA Breasts TRI delta at full strength before fitting. Counts and radii below use weight 50 and 72 percent fit strength.

| Reference | Vertices | Fitted spheres | Left middle chest radius |
|---|---:|---:|---:|
| BHUNP Advanced v3 | 19,039 | 15 | 2.8434 |
| BHUNP Advanced v4 | 19,035 | 15 | 2.8611 |
| UBE 2.0 | 29,298 | 15 | 2.9161 |
| CBBE 3BA | 18,436 | 15 | 3.3729 |
| Same 3BA mesh with TRI change | 18,436 | 15 | 3.8188 |

The fixture demonstrates shape sensitivity at constant weight. It cannot confirm that an installed RaceMenu version exposes its changed vertices to SKSE, or that live OBody selection, SKSE event delivery, equipment, SMP ownership and rendering work on every runtime. Body detection is heuristic. Unavailable skin buffers leave authored geometry in place.

To repeat the optional check, extract only BHUNP 3BBB Advanced Ver 3.nif and BHUNP 3BBB Advanced Ver 4.nif from the supplied archive into build/bhunp. Run the following after building with local 3BA and UBE installed.

```powershell
python tests/fit.py D:/MO2/mods build/bhunp
```

## CPU and integration checks

The host selected AVX2. The same solver tests also ran with the scalar reference. AVX-512 compiled but has not been run on capable hardware. The 131-bone, 72-frame comparison checked offsets and rotation rows under slot reordering, changed orientations and chain projection. The maximum measured difference was zero. The queue tests checked order, capacity, ownership of submitted data and switching back to Direct.

Both paths passed 23,040 randomized analytic contacts each, large shapes, tapered and crossed capsules, exclusions, opposing and simultaneous pushes, inertia, teleports, reset and settling. The peak component error in the randomized sphere test was 0.00000036. The 200 alternating 23-name handoffs matched full binding decisions. Host rule processing measured 412.20 µs for a full bind and 6.00 µs for a cached mask. This excludes game and Papyrus overhead.

The 3BA and UBE reference meshes contained all 19 mapped simulated bone names. Scalar and AVX2 runs passed hand contact and release and 30, 60 and 120 FPS synthetic walking for 3BA, UBE and BHUNP. This release reuses the unchanged KineticRigNative.pex. The DLL supplies the release string. Game VM bindings, mod-manager installation, script integration and live Skyrim performance are unverified.

The local build logs are cpu-092.log, meshes-092.log, fit-092.log and walk-092.log under build. Packaging validates the v5 FOMOD schema, mandatory core, script, profiles and main INI.

## Armor checks

The host suite exercised the default table with 3BA, UBE, BHUNP and Generic. It checked actual chest spring rates, suppression of all moving and receiving nodes including a custom volume, retention of source shapes, reversion to the individual preset, classification by keyword and FormID, light-plugin IDs, multi-slot tie handling, conflicting keyword and item rules, malformed input and reload. All passed. Twelve revealing keyword EditorIDs were checked against the local SexLabAroused.esm and Advanced Nudity Detection.esp records. The supplied medium tags are configurable conventions.

The in-game equipment event, shader handoffs and player display still need live testing. Try an actor assigned Gentle. Swap from clothes to leather, then iron, then back to clothes. With unmodified records the expected results are Gentle, Firm, Off and Gentle. Mark the iron and leather records Revealing, reload and expect Firm and Medium respectively. Check that motion resumes without a stale pose. The crowd benchmark below uses unarmored actors and excludes inventory queries.

## Actor preset checks

The default caps and missing-key fallbacks are both 256. With the provided profiles, the armor table is active and individual assignments are opt-in. The host suite uses a synthetic record resolver and exercises local, full and light IDs, editor names, plugin names containing spaces, groups across files, invalid targets, reload and the reference, base, class and faction precedence order. It compares actual spring and inertia values for Gentle and Firm on 3BA, UBE and BHUNP and checks that heavy armor still suppresses chest motion.

The reference, base, class and faction numbers in the guide were checked against the local Skyrim.esm and Immersive Wenches.esp records. Actual SKSE resolution, membership changes and in-game presentation still require a game test. With the optional Tavern Staff add-on and LogProfiles=1, inspect Saadia and Narri for Gentle and an unrelated actor for default. Add an explicit Saadia override and use Reload presets to verify that only her tuning changes.

## 0.9.2 checks

Host tests covered fixed and adaptive scheduling, timing thresholds, queue pressure, progressive detail reduction, recovery, actor limits and 4,864 motion jobs with 6,912 shapes on the worker. The SBP tests feed synthetic log records to the production parser, including the observed missing-renderer message, registration without a frame, split lines, sampling, zero-offset shutdown, reconnection, old timestamps, hot reload and truncation. They also test body and range selection, inactive fallback and explicit NPC IDs. They do not load Skyrim, Bottled Shaders or SBP.

## Crowd replay

Run the optional target after the normal build from a VS developer shell with CMake and Python 3.

    cmake --build build --config Release --target crowd
    python tests/crowd.py

All timings below are in microseconds per update. The cells contain median / 95th percentile. Each actor uses one supplied profile, 19 motion jobs, 8 source shapes, 19 receiver shapes, two chains and full detail. Synthetic poses use a 40-unit grid, moving hands and a 60 Hz simulation step. The table reports the contact scene. The CSV also includes separated hands. Output files are build/crowd091/samples.csv and summary.csv.

| Actors | Body | Direct | Async through collection | Async caller excluding wait |
|---:|---|---:|---:|---:|
| 32 | 3ba | 103.1 / 139.0 | 154.1 / 176.4 | 67.5 / 73.7 |
| 32 | ube | 103.0 / 118.3 | 142.4 / 174.3 | 67.0 / 75.9 |
| 64 | 3ba | 171.9 / 295.7 | 244.7 / 330.7 | 128.4 / 153.4 |
| 64 | ube | 167.1 / 188.9 | 232.6 / 281.8 | 125.8 / 149.1 |
| 101 | 3ba | 261.8 / 308.7 | 400.0 / 499.0 | 200.7 / 230.1 |
| 101 | ube | 254.8 / 276.7 | 409.4 / 512.0 | 201.5 / 237.5 |
| 128 | 3ba | 317.6 / 355.0 | 492.0 / 562.3 | 250.9 / 274.2 |
| 128 | ube | 318.1 / 347.1 | 481.3 / 563.6 | 248.2 / 283.7 |
| 256 | 3ba | 611.5 / 688.9 | 713.4 / 835.8 | 400.2 / 446.1 |
| 256 | ube | 604.3 / 680.5 | 706.4 / 884.8 | 399.6 / 453.9 |

Each of 40 cases ran three shuffled blocks of 30 warmup and 80 measured steps. The 4,800 Direct and Asynchronous pairs matched in contact count and aggregate pose checksum. This comparison does not prove component-wise identity. The host forces one result per submission and measures packet staging, solve, collection, same-frame pose lookup, orientation validation and final chain checks for async and a checksum. In gameplay the plugin polls later. The test excludes live actor selection, scene transforms, mesh fitting, applying output, adaptive policies, other plugins and rendering. It cannot predict game FPS or guarantee the engine will offer 256 high-process actors.

## Live checks still needed

1. Use a test profile with cbp.dll absent. Start with SBP off, confirm the Asynchronous default and verify player motion.
2. Enable SBP with a compatible renderer. Match the nearby NPC settings or start with zero in both menus. Check that the Soft body renderer connects, then check the Kinetic Rig sampled status and handoff count. Verify a visible handoff and recovery when SBP stops. Check KineticRig.log and softbody.log if the states differ.
3. Verify the nearest-NPC estimate against SBP's overlay. Disable that estimate if the actors differ. Test menu persistence, save load and paused menus. Compare frame times on the same route and save in fixed and adaptive modes. Check combat and a dense interior.
