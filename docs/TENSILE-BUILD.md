# Build and test TENSILE's engine baseline

The seed contains unchanged upstream source. Pin the imported engine revision `cbdf62260417525539e553c23d2a40378c68aca9` when evaluating regressions. See [upstream Windows source notes](SOURCE.txt). Use a Windows x64 clone with all four pinned Git submodules:

```powershell
git clone --recurse-submodules https://github.com/techrote/TENSILE.git
cd TENSILE
git submodule update --init --recursive
```

NVIDIA baseline prerequisites: VS 2022 Desktop C++ with Windows SDK, CMake 3.29+, Ninja, CUDA Toolkit 13.2 and Vulkan SDK with `glslc`. Upstream `build.bat` defaults to SM 89; it is not the right out-of-box build for a GTX 1650 Super or TITAN RTX (SM 75). From a VS x64 Developer PowerShell with those tools in PATH and the SDKs available, configure a separate Turing build:

```powershell
cmake -S . -B build/turing -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build/turing
ctest --test-dir build/turing --output-on-failure
```

The existing target is `sand-sim`; normal stock output is `build/turing/bin/sand-sim.exe`. Upstream's release helper selects multiple CUDA targets including SM 75. The inherited scripts also document the HIP/ROCm Windows route (AMD HIP SDK, `scripts/build-amd.bat`, separate build directory); NVIDIA passes don't qualify AMD. Blender is optional and not needed to play a future TENSILE build.

For changes near the solver, use focused inherited checks such as `fracture`, `cohesion`, `colliders` and `stability`, then confirm the authored stretch/release behavior with actual game frames. Record a matched reference run, exact command, GPU and particle counts for important performance changes. No build, performance or gameplay verification was attempted for the documentation-only seed.
## Standalone Windows game prototype

`tensile-play.exe` is a separate game executable; `sand-sim.exe` still opens the original editor. Launch the game, drag the ring on the teal draw bar down (or hold W/S or Up/Down; Shift slows the adjustment) to around 100% and let the cargo roll up to the rib, then press Space to lift the physical red rib. Watch the ochre cargo roll out of the sling and settle in the green catcher. Press R for a fresh retry. It is possible to open the gate too early without enough draw or to tear the weave by overpulling. The game holds the kinematic draw bar when you let go of the mouse; Space releases the cargo, not the bar.

To build the prototype and its headless witness without Vulkan, use the x64 Visual Studio Developer PowerShell and a CUDA Toolkit in PATH:

```powershell
cmake -S tests/tensile-native -B build/press -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build/press
ctest --test-dir build/press --output-on-failure
.\build\press\tensile-play.exe
```

If CUDA is in a custom location, also give CMake `-DCUDAToolkit_ROOT=<toolkit>`. This minimal build was compiled with MSVC 19.44 and CUDA 12.8.93. The Win32 preview draws the actual tracked CUDA particle snapshot with reverse/oblique/side views; it is not the Granularity Vulkan editor, does not modify it, and is not an AMD or renderer qualification. With the full upstream prerequisites the standard build also produces the separate `tensile-play` target.

### Control and visual witness

The cursor selects the projected centre of the actual draw-bar grains; the ghost indicates the demanded grip, while the white meter mark records the solved stroke. Green is the tested 95-107% stroke band; red is the overdraw zone, not a guarantee that every link remains intact. Warm strands represent high geometric stretch relative to their material's tear limit. The overlay omits links whose actual GPU break bit is set; the HUD gives the solver broken count. Press C to cycle reverse, oblique and side views, T to toggle the stress colouring, P to pause/resume, and R to retry. Losing focus pauses and cancels held/drag input; deliberate resumption is required.

Use the real game's headless action-and-render mode (no foreground desktop required):

```powershell
ctest --test-dir build/press -R native-sling-view --output-on-failure
# Or choose the frame output directory explicitly:
Start-Process .\build\press\tensile-play.exe -ArgumentList '--witness','proof-frames' -Wait -PassThru
```

The witness creates twenty-one BMP images with the very same renderer as the interactive window. It exercises projected handle hit/miss, absolute mouse travel, held/fine keyboard rates, camera changes, physical seating and tear, retry, pause/focus-loss and actual broken-link mask consistency. It calls the same input action handler as the window but doesn't inject OS pointer events, create a visible window or simulate a human's playthrough.
### Fracture Bridge

Press 2 (or F2) to select the second chamber, 1/F1 to return to Sling Press. The bridge holds an identity-tracked load above a lower receiver. Pull the ring to the **right** (or use the same held W/S, up/down and fine Shift controls) and watch the orange seam. When the seam tears and the cargo settles, press Space to lock the attempt. Unlike Sling Press, this deliberately needs fracture rather than gate motion. All 63 seam links must be broken; unintended collateral breaks fail the attempt; all 27 original cargo particles must be within the actual lower catcher and below the rest-speed limit for 20 ticks. An insufficient locked draw leaves the upper bridge intact and misses after the real observation window. R restores the live initial geometry and link bits. The near catcher wall has a view-only cutaway; collision particles remain in the solver.

The same two native CTest targets now exercise both chambers. On DevRig SM75 the bridge contains 2,104 particles, 2,285 explicit links (63 weak seam links), 16 substeps. After 70 settling ticks and 220 draw ticks, 0/15% left the cargo above y=1 m and all seam links intact; 65/100/130% physically opened the full seam, left all other links intact, and deposited 27/27 cargo at y=0.190 m, zero max speed at the sampled pre-lock tick. Lock qualified 20 consecutive settled ticks; the no/underdraw failed at the 481-tick observation deadline. The native input witness also used the actual projected horizontal drag, reset, switched to and from the preserved Sling Press and captured the actual seam/dropped cargo. Offscreen renderer verification, not foreground/manual play or Vulkan/AMD qualification.

### Twin-Grip Transfer

Press 3/F3. Drag the amber left grip upward until lifted, then the teal right grip downward. Tab selects the grip for W/S or Up/Down (Shift fine); W lifts the left end and S lowers the right. The unselected grip retains its demanded position. Space locks the chosen configuration for settlement, not a scripted launch; R resets both. The third native witness checks both single-grip misses and the two-grip success. All 27 original cargo particles must settle at the lower catch for 20 consecutive ticks and **zero** links may break.

On SM75/CUDA12.8.93/MSVC19.44, the lift-only load remained at y=1.114 m; lower-only at y=0.651 m; neither deposited cargo. Lift then lower conveyed all 27 to (0.888, 0.190, 0.110) m with no broken links, no bad particles and max speed 0.000 m/s at reported settlement. The actual offscreen input action witness picked the rendered two independent handles, verified the staged upper load, locked a failed lift-only attempt, reset both grips and qualified the two-grip seated outcome. All three CTests passed in 15.18 s (test duration, not gameplay FPS). No foreground/manual input or Vulkan/AMD claim.

### Independent grips, inspection and live recovery

In Transfer, A lifts the amber grip and D lowers it; E lowers teal and Q raises it. Both channels can move simultaneously, including Shift fine adjustment. Tab retains the selected W/S controls and either handle still supports direct drag. A failed pointer pick leaves the selection unchanged. Use X to switch an inspection-only catcher cutaway on or off in any chamber; actual collision geometry and payload identities remain unchanged. The separate amber/teal readouts show real grip stroke and demand.

After an intact Twin-Grip Transfer misses, U reopens the grips while preserving all particles and positions. A lift-only locked miss can therefore be recovered by lowering the teal end, then locking again. It cannot reopen a completed or torn state, and is not a reset or repair. R still resets every particle and link. Other chambers retain their original failure/retry rules.

The final Windows native action witness checks simultaneous grip movement, fine reverse, focus-loss clearing, exact unchanged particle positions on reopen, real recovery of all 27 cargo grains without any broken links, completed transfer rejection, and view-only cutaway. Three CTests passed on DevRig SM75/CUDA 12.8.93/MSVC 19.44 (16.97 s wall time). Offscreen renderer frames show the actual deposited payload with the cutaway enabled; the full-wall control obscures most of it. No foreground human, Vulkan or AMD qualification.

### Stage A native control update

Click the chamber tabs to select Sling Press, Fracture Bridge or Twin-Grip Transfer; clicking the active tab does not reset. The visible primary action adapts to the actual state: open rib, lock attempt, resume after pause, reopen an intact missed Transfer, or disabled while settling/complete/failed. Buttons also provide Pause, View, Cutaway, Strain, and Retry. The prior keyboard controls remain; Esc now pauses/resumes rather than exiting. Close the window to exit. The 1/2/3 keyboard chamber shortcuts still select fresh starts. Mouse wheel zooms the scene, C cycles views; grip selection is based on the actual rendered ring and Tab can disambiguate overlapping transfer grips. Visible arrows indicate the permitted drag direction.

IN CATCHER counts original particles inside the goal volume, not a completed attempt. In Bridge/Transfer, lock once ready to start native qualification. REST DWELL is the actual consecutive qualifying native tick count (20 required) and is zero before lock, even if all cargo is present and motionless. Underlying geometry and acceptance criteria are unchanged. The native action witness exercises compact layout, clickable control paths, Esc/focus loss, actual pre-lock full occupancy versus one qualifying tick and successful 20-tick dwell, underdraw miss, and unchanged-state Transfer reopening. Offscreen witness is not an OS/input-hardware playtest.

### Stage B authored fixtures

Select chamber 4 / Authored for Twin-Net Catchworks. Use `--recipe examples/tensile/dual-net.tensile` to load editable source parameters or inspect [recipe reference](TENSILE-RECIPES.md). The fourth native CTest runs the supplied real dual-net fixture witness. It checks physical occupancy, reset, two-grip delivery, dwell and catcher deformation; it is not a validator for every arbitrary custom machine.

### Stage C1 — Rebound Breach Hall

Select **5 Rebound** (or F5). Drag the latch ring left or hold S / Down to load two native elastic tension banks; W / Up eases the pull. Shift provides fine control. Click RELEASE or Space once the desired stroke is reached. The actuator freezes and changes only the fuse-link class's strain-to-failure so native stored tension snaps the fuses; the linked ram is then free to rebound. No scripted velocity is applied.

The ram strikes a bottom-centre breakaway curtain panel. Its weak native seam is distinct from the intact curtain structure, and the detached panel physically reaches the separate original downstream stock. A real pinned retaining wall stops the stock; it can bounce back. The objective requires all original stock physically at rest in the recovery zone, all fuse and seam links parted, and 20 qualifying consecutive ticks. Occupancy alone is not completion. Short draws can release the fuse without opening the entire seam or moving stock. X is purely a view cutaway of the receiving-wall edge. R recreates the original native geometry. 

`tensile-play.exe --rebound-witness output-folder` exercises the same fixture via real native solver and offscreen controls/rendering, including a loaded no-release negative, short-draw negative, full visible grip drag and release, exact reset and native settling. This fixture is a built-in Stage C native machine, not yet an external v1 recipe type, reusable arbitrary latch API or force-integrated crane.

### Stage C2 — Cascade Loadworks

Select **6 Cascade** / F6. Two separately controlled actual hinged native particle gates support light stock (320 original linked particles) and dense stock (1,536). Drag each ring **down** to open, or use A/D for light and E/Q for dense (A and E open, D and Q close). Tab selects the gate controlled by W/S or arrow keys; S/Down opens, W/Up closes. Shift fine; actual hinge angle follows commanded stroke. Drop light alone first to inspect intact primary support, then dense to observe overload. The physics continues before assessment. Space/ASSESS locks further inputs and starts qualifying the actual final physical state; 20 consecutive resting ticks are required, not mere zone occupancy.

M or **RIG** creates a fresh comparative fixture (explicit reset): weak upper seam with safety net → exact identical native topology with seam nonbreaking → weak seam but safety net physically absent → weak seam with safety net. R retries the currently selected variant. In the default case both loads must rest in the lower recovery zone without collateral or entering the 8cm floor band, with full sacrificial seam fracture. Reinforced requires both loads in upper zone, no seam break or floor-band entries; absence of safety net is an intentional failure contrast. The floor-band counter remembers distinct original IDs below y=.08m; actual floor-radius contact is at y=.022m, so this is a conservative clearance measure, not a contact event count. X is still a view-only sidewall cutaway; wheel zoom, C view, P/Esc pause, T strain.

`tensile-play.exe --cascade-witness output-folder` is the sixth native CTest equivalent: exact control actions, actual native positive and two matched controls, original identity and reset, native break mask, real safety net deformation, floor-band history, native-release timing and offscreen captures. This is a fixed built-in Stage C rig family, not yet an arbitrary in-world construction editor or force-integrated motor.

### Stage C3 — Balanceworks

Select **7 Balance** / F7. A dense integral ballast rests on the left end of a native linked truss with genuine pinned centre-axis particles. A separate original linked payload is fastened on the right. Drag the teal support down or hold S/Down; W/Up raises the support again while drawing; Shift fine. Gravity and native links do the lifting; the support cannot directly drive the right stock. M/**RIG** cycles fresh dense/light ballast, then Liftworks Interlock dense/light, then back to Balanceworks. R retries current rig. Space/**ASSESS** locks the support command, then actual original payload height, stock recovery, motion and dwell determine the outcome. The labelled 2 m line is a height reference; it is not a collision plane.

`tensile-play.exe --counterweight-witness output-folder` is the seventh minimal native test equivalent; verifies held negative, actual support grip, rising original stock, gravity transfer, exact reset, matched density negative, native rest and offscreen GDI rendering. This is an authored deformable lever with kinematic support and a native centre-axis pin, not a force-driven mechanical motor or a general rigid-body articulation API. See journal for particle/link counts, timing, and remaining Stage D.

### Stage D1 — Gantry Transfer

Select **8 Gantry** / F8. A/D traverses the trolley, W/S raises/lowers the hoist. Shift is fine mode. You can also directly drag the teal hook in both axes, using the exact same bounded movement and native contact path; release the pointer before using keys. Raise the flexible suspended cargo above the central barrier, move across, lower over the right deck, then Space/**UNLATCH**. The interlock uses live cargo clearance, not just where the hook is rendered; raising after a blocked traverse can recover the intact attempt. The receiver counter is occupancy only; actual latch separation plus 20 consecutive rest-qualified ticks completes the challenge. Wrong-side release is a physical miss; R resets the current chamber. The wall is real and the cutaway action is disabled here. C view, P/Esc pause, T strain, wheel zoom remain available.

`tensile-play.exe --crane-witness output-folder` is the eighth minimal native CTest equivalent; checks native direct drag, keyboard traverse, insufficient clearance, physically missed latch release, exact original stock recovery and an embodied-only intact recovery without reset. The rails are UI guides and the hook is kinematic; its cable, payload, latch links and wall/decks are actual simulated native stock. This is the first embodied tool slice, not a solved powered motor, variable-length cable spool, arbitrary robot, general-purpose gripper or editable construction editor.

### CPU-only PR contract

The `tests/tensile-host` CMake project builds the production scene and recipe builders, excluding only solver-owning `SlingPress` methods with the `TENSILE_RECIPE_ONLY` test definition. It needs no CUDA, GPU, Vulkan, or upstream submodules.

```sh
cmake -S tests/tensile-host -B build/tensile-host
cmake --build build/tensile-host --config Release
ctest --test-dir build/tensile-host -C Release --output-on-failure
```

Checks cover all eight selectable chambers, matched safety-net and counterweight variants, finite initial scene state, stock identity, link indices and independent colour groups, exact rest lengths, grip references, and malformed recipe rejection. The Linux/Windows PR workflow runs this CPU contract. It does not execute the solver or gameplay. The separate native SM75 tests above remain necessary for those claims.

### Stage D2 — Recover an unfastened load

Gantry now supports actual recovery after **RECEIVER MISSED** from a wrong-side release. Press U or **RECOVER** to reopen the existing failed world: all four original latches remain broken and no grain is moved by reopening. Move the empty trolley with A/D, adjust the hoist with W/S, or drag the same hook. Align the jaw ring (0.67 m below the hook) just above the original cargo and press G / **CATCH**. The downward selection is limited to 0.23 m, with a 0.135 m native grab radius, and rejects nearby non-cargo body, floor, wall or tether grains. A successful amber jaw-to-cargo line follows the actual selected grain centroid, not a simulated rigid attachment. Raise the captured load clear of the wall, traverse and lower; Space / **RELEASE** clears the native spring tags. Final scoring retains the original exact 585-stock and four-broken-latch requirement plus 20 rest ticks. Empty release, repeat catch and remote catch are guarded; completed deliveries cannot reopen. R restores the original rig.

The bounded downward spring tool uses the donor solver `pick/grabBegin/grabEnd` and active spring constraints, not repaired links or teleportation. Hook/rail carriage remains kinematic, selection restricted to original cargo, no general collision-aware path planning or force-integrated motor. The updated `--crane-witness` exercises the failed-world recovery, direct drag and keyboard travel in addition to both old delivery paths. Native GDI captures are offscreen rather than manual foreground gameplay.

### Stage E: Relay Loadworks

In chamber 6 (Cascade), press M three times to select Relay Loadworks, or four for its reinforced-primary matched control. Open light and dense gates independently via drag or normal bindings; Space assesses the native outcome. The dense gate release loads an upper sacrificial woven seam, releasing the load onto a separate intermediate sacrificial net. The bottom catch is independent and retains stock. The two break counters and floor-band history report physical links and native particles, not animation. The mode is an authored comparison, not an arbitrary multi-stage construction editor. `tensile-witness relay` runs both variants; `tensile-play --relay-witness output-folder` captures the visible sequence offscreen.

### E2 - Liftworks Interlock

Select 7 Balance and M twice from dense Balanceworks. Lower the support with drag or S, then press Space to assess; the actual payload and ballast must reach their native height and rest qualification thresholds before the shelf begins to retract; the first qualified snapshot trips the interlock, with no separate trigger dwell. The independent linked platen (2,280 original grains) is supported by real native pinned shelf particles, then falls under gravity when the kinematic shelf moves right. The lower stop and side guides are native pinned particles. The HUD counts original platen grains within a low band, separate from full rest and prior lever qualification. M once more selects the matched light control; it must never activate the shelf. R restores the complete current rig and sensor state. The triggering sensor is game logic reading native stock positions, not a physical electrical switch or actual collision force sensor. The shelf is a commanded kinematic support, not a simulated powered motor. The witness is `tensile-witness interlock` (positive, light ballast, physically held).

### E3 — Authored Liftworks linkage

Use the same native executable with `--recipe examples/tensile/liftworks-delayed.tensile` or the high-threshold held comparator `examples/tensile/liftworks-held.tensile`. The Authored tab now accepts these bounded templates; M compares ballast in a fresh version of the same authored rig. The visible countdown reads actual consecutive assessed sensor ticks; shelf travel and platen occupancy remain separate. See [the Liftworks grammar](TENSILE-RECIPES.md#liftworks-sensor-relay-authored-v1). The new native witness command `tensile-witness interlock-recipe <delayed-file> <held-file>` is ready for DevRig qualification; it has only been syntax checked here. The CPU contract tests round-trip save/reopen and uses production sensor logic with measured-state examples; it does not claim solver/GUI runtime.

### F1 — Raised catch construction

Load `--recipe examples/tensile/liftworks-raised.tensile` for physically different stock and support. Edit a copied recipe's `platen 17 6 17` and `catcher .78 14 3`, reopen it, then operate/reset the same native mechanism. Guard mask 1 or 2 keeps that physical guard; 0 removes both. See TENSILE-RECIPES.md for validation. Both E3 and F1 authored native CTests are registered but neither supplied authored pair has native or interactive Windows qualification yet.

### F3 — linked construction and large active stock

B/Workshop now has twenty real editable fields. Set A→B relay to Linked for an independently constructed B module, play the ordinary native lever and assess, watch A fall and rest, then B's distinct shelf retract and load fall. Set Isolated to open the relay without a geometry/stock change and compare. The mode, B width/height and A-to-B rest dwell are authored through the same save/reopen path. See TENSILE-RECIPES for the syntax and positive/negative local witness commands. This is an initial bounded connected module, not the full arbitrary part graph or live-state editing.

### G2 - Construction inspector

Use B to open Workshop, change a construction field, then I/INSPECT to look through the native initial geometry in the larger front and plan sections. Sweep their planes with arrow taps or +/- controls, return with I/Esc, then Apply to launch the inspected recipe. Native Windows witness from repository root: `tensile-play --inspector-workshop-witness <fresh-output-folder>`. It captures compact/full native GDI renders, verifies staged or live state cannot be modified from the inspector, and applies the exact inspected native grain/link inventory. In CTest the witness is native-liftworks-inspector-workshop (GPU).


### G3 - independently place and elevate the B module

From Workshop B, edit B offset X and B shelf Y, inspect the true initial view, Apply and use K to drop B with the link disarmed. The B receiver is relocated with its module; the shelf changes actual falling height relative to that receiver. Test with `tensile-play --placement-workshop-witness <fresh-output-folder>` from repository root; CTest native-liftworks-placement-workshop. Actual CPU production contract and native hidden CUDA/GDI witness qualified (see journal). There is no foreground/manual play or full renderer FPS claim.
