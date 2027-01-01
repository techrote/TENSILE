# TENSILE authored native recipes (v1)

The fourth chamber is **Twin-Net Catchworks**, a bigger two-grip transfer with a real pinned secondary deformable receiver. Start `tensile-play.exe` then click **4 Authored**, or load the same machine from source:

```
tensile-play.exe --recipe examples/tensile/dual-net.tensile
```

The portable evaluator can use `tensile-play.exe --recipe dual-net.tensile`. This is an editable *initial native scene*, not a runtime save, arbitrary parts graph or physics editor. Existing 1/2/3 remain independent legacy fixtures.

## Recipe grammar
UTF-8 text with ASCII field names; metres and native scalar values. Whitespace separates arguments. Comments begin with #. First two nonblank lines are `tensile 1` and `template sling|bridge|transfer|workshop|liftworks`. The following general geometry fields apply only to the first four templates; Liftworks has its own stricter fields below. A template supplies defaults; override only what you need. Fields cannot repeat. All unsupported keys, malformed arguments, scene bounds and native capacity violations are rejected instead of ignored. Names use letters/digits/spaces and -_. 

| Field | Values |
|---|---|
| name | descriptive display name |
| bounds | min xyz, max xyz |
| substeps | native substep count |
| cloth | x count, z count, sag, crown |
| draw_start, draw_travel | xyz each; travel vector for bridge/transfer |
| lift_start, lift_travel | xyz each; transfer grip |
| sling_stroke | base stroke, overdraw threshold, additional stroke |
| seam_column | interior fracture seam (bridge) |
| frame_rows | anchor frame rows |
| cargo_origin | xyz |
| cargo_shape | positive x/y/z particle counts |
| material | weave stiffness, weave break strain, seam break strain, cargo density, allowed collateral breaks |
| receiver | x y z, column count, half-row count, wall-row count, left-wall flag (0/1) |
| goal | minimum xyz then maximum xyz |
| rib | origin xyz, grip start xyz, travel (sling) |
| catch_net | 0 (disabled), or 1 then origin xyz, x/z counts, sag, stiffness, break strain |

These fields generate actual particles and links. Grip starts should align with the appropriate cloth edge; authored dimensions and travel are physical design choices, not auto-fitted. Use Reset to regenerate the initial recipe, not to preserve damage. Runtime actions are presently the original template-compatible direct grips, hold/lock/reopen/reset; no generic crane, winch, arbitrary user-placed constraint graph or in-play save yet. 

## Qualification
`tensile-play.exe --recipe-witness examples/tensile/dual-net.tensile output-folder` checks the supplied dual-net sample (not arbitrary recipes) with actual native solver and offscreen renderer. It is also registered as a fourth native CTest. Deliberately change `draw_travel -0.12 -0.66 0` to `draw_travel 0 -0.04 0` in a separate copy; the positive objective is then expected to fail (not a crash). Do not count failed positive expectation as a passing general-purpose recipe test. Invalid syntax exits with a clear diagnostic.

## Liftworks sensor relay (authored v1)

These two editable templates share the same 23,199 native particles / 217,493 linked constraints and both use dense ballast. The lever, shelf, platen and original catcher are retained from E2. Optional real pinned upper retention and below-floor backing improve the slow withdrawal and drop; the built-in E2 remains exactly unchanged at 22,026 particles. Only the high-threshold comparison changes the required payload centroid. In a fresh file copy, edit the actual observation criterion and retracting support parameters; launch it through the normal Authored tab. The other seven tabs retain their built-in recipes.

```
tensile-play.exe --recipe examples/tensile/liftworks-delayed.tensile
tensile-play.exe --recipe examples/tensile/liftworks-held.tensile
```

Lower the lever support with drag or S, let the native load settle, then Space to assess. The sensor only latches after the specified **consecutive assessed ticks**; interrupted physical qualification clears the counter. Shelf actuation happens on subsequent ticks. M in this authored tab flips dense/light ballast using the same editable sensor and shelf recipe, restarting native stock without mutating the saved file. R resets the exact current rig and all sensor/dwell/travel state.

| Liftworks field | Values |
|---|---|
| name | display name, ASCII letters/digits/space/-_. |
| ballast | dense or light (existing real native mass presets) |
| sensor | all payload Y must exceed (m), payload centroid Y must exceed (m), ballast centroid Y must be below (m), maximum stock speed (m/s), 1–120 consecutive qualifying ticks |
| shelf | positive horizontal travel up to 1.45 m (native box clearance), 30–240 nominal ticks |
| platen | x/y/z linked stock counts (5–17 / 2–12 / 5–21), centred on original native shelf |
| catcher | pinned floor height .20–1.15 m, 1–18 guard rows, left/right guard bitmask (0 none, 1 left, 2 right, 3 both) |
| retainer | 0/1 optional upper pinned guide, clear of the moving shelf; default 0 |
| floor_layers | 1-4 total pinned lattice layers, adding support below the unchanged top floor; default 1 |

Missing fields inherit the qualified E2 defaults (2.0, 2.40, 1.15, .18, 1; shelf 1.12, 45). Names, unknown/duplicate fields, inconsistent heights, non-finite values, motion outside the physical fixture, and out-of-range timing are rejected, not silently ignored. Only these fields are accepted for Liftworks. The default stock and physical catcher geometry remain unchanged. Optional construction fields generate actual modified particles/links. The 20-tick final rest criterion remains, but stock census and altitude envelope now follow authored geometry; grains below the pinned floor do not qualify. Sensor trip is not success. A short shelf stroke or unreachable sensor criterion may deliberately make a creation fail. Save an edited text copy and reopen with --recipe; this is the first reusable authored sensor/actuator link, not an in-game arbitrary construction UI, arbitrary electrical circuit graph, runtime-state save, force-calibrated switch or motor.

Source provides a canonical lossless Liftworks text encoder (`encodeLiftworksRecipe`) used by the CPU save/reopen contract. The qualified native physical witness is:

```
tensile-witness.exe interlock-recipe examples/tensile/liftworks-delayed.tensile examples/tensile/liftworks-held.tensile
```

Native DevRig validation passed the delayed and high-threshold pair, the same delayed recipe with only the upper guide removed (expected native miss while the shelf physically retracts), and reset. The unretained stock can ride a slowly withdrawing shelf instead of falling; with the guide but no backing, some grains can penetrate the one-layer floor under this toy solver. The supplied positive/negative fixtures include `retainer 1` and `floor_layers 3`; these are real pinned stock, not scripted release, changed success bounds or forced movement. CPU geometry/contracts and canonical save/reopen passed.

`tensile-witness.exe interlock-unretained examples/tensile/liftworks-delayed.tensile` checks the specific no-guide contrast; it returns 0 when actual missed settlement follows real shelf travel. It does not change the source file.

## F1 — editable construction: raised catch

Load `--recipe examples/tensile/liftworks-raised.tensile` using the existing Authored tab. Its 17×6×17 linked stock contains 1,734 real grains, and the .78 m pinned floor has two 14-row guides plus the optional upper retainer and three-layer floor backing (22,653 total particles). Edit `platen` or `catcher` in a copied file, save, and reopen. For example, `catcher .78 14 1` omits 322 actual right-side pinned guide grains; mask 0 omits both sets. The shelf and lever keep their physical identities. M changes only ballast, R restores currently loaded initial construction, and the denominator tracks the authored stock count. No in-game graphical construction editor or arbitrary part graph yet.

`tensile-witness.exe interlock-recipe examples/tensile/liftworks-raised.tensile examples/tensile/liftworks-raised-held.tensile` is the staged native positive/held contrast. The final native positive seated all 1,734 original grains and the same-geometry held variant missed without tripping or dropping; reset checks passed. CPU production scene generation, strict parser, save/reopen and floor-relative goal controls passed. Ordinary foreground play or arbitrary editor construction remain unqualified.


## F2 — graphical Liftworks workshop

From any chamber click **WORKSHOP (B)**. This opens a separate initial-construction draft, not live damage editing. When a Liftworks is already loaded it starts from that exact recipe; otherwise the first workshop starts with the backed, retained delayed Liftworks starter. Change each stock dimension, floor level/layers, guard layout, upper retainer, ballast and the seven sensor/shelf settings with the +/- controls. The preview draws the native generated centre slice; its counts measure the actual full native Scene (total particles, unpinned particles, links and original platen stock). No solver ticks or live controls run while the editor is open. Preview may show a plausible but physically unsuccessful machine: construction validity does not guarantee settlement.

**OPEN** loads a validated Liftworks recipe into the staged draft. **SAVE COPY** asks for a new recipe path and refuses existing files (including a race after the dialog). **RESTORE** returns to the recipe used when the editor opened. **CANCEL (Esc)** retains the existing attempt; **APPLY & RUN** (Enter) explicitly starts a fresh authored native machine and selects 4 Authored. R then resets this exact construction. Saved copies are ordinary v1 text and can be opened via the same UI or `--recipe`. Other chamber saves/geometry are not edited, and the workshop is not an arbitrary modular graph or a live simulation-state save.

The native qualification command is `tensile-play.exe --workshop-witness <fresh-output-folder>`. It checks actual hit rectangles, save/open/refusal, isolated draft/cancel, exact apply/reset and the actual native observed shelf/drop versus same-topology held contrast. See the journal for observed qualification and remaining scope.

## F3 — connected Liftworks relay modules

In **WORKSHOP (B)** the A→B relay setting cycles **Absent**, **Linked**, **Isolated**. Linked adds a separate amber B stock, its own gravity-operated drop shelf and reinforced catcher. Select B width, height and consecutive dwell independently; the native preview and original-stock counters reflect those choices. Isolated retains exactly the same parts/particles/links and opens only the sensor command path. You can inspect the matched held B while A physically reaches its stop.

The optional version-one line is `relay mode width height dwell`. Mode 0 omits the module; 1 links A rest to B shelf; 2 opens that link but keeps the module. Width 5–17, height 2–12, legacy default depth 21 (independently editable below); dwell 1–120 actual consecutive assessed ticks. Missing relay field preserves old construction. Use the default retained and backed A start or make an intentionally unsuccessful custom A. B's distinct source identity, native receiver bounds and velocity must independently settle before completion. The input is actual A stock rest, not a timer or direct stock animation; opening the link does not change simulated geometry. The sensor and shelf commands are host-level observations/kinematic controls, not force or electrical components.

`--recipe examples/tensile/liftworks-linked-relay.tensile` opens the 29,460-particle example; `liftworks-isolated-relay.tensile` preserves its geometry and disconnects the command. `tensile-witness.exe liftworks-relay` checks the matched pair. `tensile-play.exe --linked-relay-workshop-witness <fresh-output-folder>` additionally exercises the offscreen normal edit/apply and result views. A linked scene gets up to 1,200 assessed ticks to settle the sequential drops. A disconnected comparator is not a failed build; its held outcome should report B link open.


### F4 — arrival relay and freeform playground
The optional relay mode now accepts 3 (arrival-linked) and 4 (freeform), in addition to 0/1/2. Arrival requires the full original A census and at least one-quarter of that stock inside its actual receiver for the B dwell; mode 1 still waits for complete A rest, and mode 2 stays disconnected. Example files: `examples/tensile/liftworks-arrival.tensile`, `examples/tensile/liftworks-freeform.tensile`. In mode 4, J commands A and K commands B independently; Space arms the automatic arrival link; W/S or drag moves the lever support even after arming. Pause blocks manual commands; R restores the starting rig. There is no success/failure timeout or scored completion in freeform. Native GPU witness: `tensile-play.exe --freeform-workshop-witness <output-directory>` (actual SM75 CUDA/GDI native witness passed 31/31, including unarmed held B and a five-tick authored dwell triggering B at partial A receiver occupancy). This is fictional playground physics, not a real-world structural analysis.

### F5 — reverse freeform wiring
Select Reverse (B->A) in Workshop or open `examples/tensile/liftworks-reverse.tensile` (mode 5). K starts B; Space arms the link. When the complete original B census includes at least 25% in the B receiver for the authored relay dwell, A retracts its own shelf even while the lever support remains held. The lever sensor no longer commands A in this wiring; J is still a direct override. Manual B without arming never trips A. Both play modules retain their physical geometry and stock and stay unscored. The new CTest `native-liftworks-reverse-workshop` / command `tensile-play --reverse-workshop-witness <output-folder>` checks the held negative, observed threshold and sequence, both native deliveries, and reset; actual SM75 CUDA/GDI witness passed 14/14 on the same final binary.

### F6 — independently authored B geometry
In Workshop, the B module now has its own stock depth, catch floor, side-guard mask and floor backing controls. The optional v1 line `relay_geometry depth floor guardMask floorLayers` defaults to `21 .50 3 3`; missing fields preserve the old two-module layout. Depth 5–21 in native grains; floor .20–1.15; guard mask 0/1/2/3; floor layers 1–4. B retains the separate shelf and upper retainer. B receiver occupancy and settlement height follow its authored floor; removing a guard or backing changes real pinned topology, not the objective through a display override. The raised, slim B stock in `liftworks-raised-b.tensile` is an editable freeform experiment, not a guaranteed native success.

F6 native witness: from the repository root, run tensile-play --geometry-workshop-witness <fresh-output-folder>. Matched forward and reverse paths passed on actual CUDA/GDI with the raised B example after 70 settling ticks. Immediate reverse release in the first trial let the stock escape the open-sided raised catcher; this remains genuine freeform behavior, so permit the start to settle before the demonstrated sequence. There is no guaranteed catch or hidden pre-release delay.

### F7 - contained B freeform chute
Open `examples/tensile/liftworks-contained-b.tensile` in Workshop (reverse B->A wiring). Set **B tall chute** On or Off; the optional v1 line `relay_chute 1` is saved only when enabled. It extends whichever B side guards are selected to just below the shelf and adds pinned front/back guide walls; an omitted left/right wall is still omitted. It is actual physical geometry, not stock teleportation, a changed receiver condition, or an automatic delay. Both side guards are recommended for this contained example; the older raised B starter remains open and editable. Press Apply & Run, immediately Space to arm and K to drop B. The A and B stock counters show actual original grains. The matched example retains B 1092/1092 with the tall chute, whereas both short guards or left-only short guard allow it to leave the raised catcher. This is an observed result for this authored setup, not a guarantee for every shape or timing. Native witness: `tensile-play --chute-workshop-witness <fresh-output-folder>` from repository root.

### B stock material impact playground

Open liftworks-material-b.tensile in Workshop. relay_stock 0 (default) is legacy rigid; 1 doubles density and adds compliance; 2 is compliant and brittle. Change the B stock material control, Apply, then unarmed manual K drops only B. The preset changes native material 7 without adding or removing stock or links. Brittle fracture is not a success shortcut: normal armed relay qualification still rejects broken links; use unscored Freeform for comparison. Reset restores the original linked finite inventory. The default field is omitted on save.

#### Construction history

In Liftworks Workshop, use Undo (Z) and Redo (Y) to move between the last 32 committed draft edits. Valid Open and Restore are reversible; saving copies is not a draft change. Failed Open and unchanged field edits do not discard a possible Redo. Apply launches a fresh production scene from the exact currently displayed recipe; Cancel leaves the previous live scene alone. Reopening the Workshop begins an independent history. History is not serialized into recipe files.

#### Construction inspector

Open Workshop, select INSPECT (I). Two large orthographic panes examine the actual staged CPU-generated sphere intersections: front X/Y by depth Z, plan X/Z by height Y. Click each pane's +/- buttons or tap left/right and down/up respectively; each moves 1 cm within the staged scene bounds. C returns depth to centre and plan to the authored catch floor. Counts reflect intersecting grains and pinned grains, not full scene inventory. Colours are native material colours; tiny intersections render at least one pixel for readability. I, Esc or Back returns to the same Workshop, retaining staged edits and histories; Apply or Cancel only works back in Workshop. This is initial geometry inspection, not simulated stresses, a live-world edit or a save-file field.


#### G3 - independent placement and release height

B offset X moves the whole second module (stock, actual shelf grip and travel, catcher, guides, observation bounds), not just its rendered marker. Offset is measured relative to the A module datum, so the historical value is 3.10 m. The bound 2.50-6.00 m keeps B outside the full authorised A shelf sweep and extends the real scene bounds. B shelf Y moves just the shelf and stock above its fixed catcher, adjusts the upper retainer, and lengthens tall chute walls as needed. This changes actual falling distance and impact energy. Range 1.90-2.65 m, with shelf at least .95 m above the selected B catch floor to avoid initially classifying held stock as received. The editor blocks invalid coupled edits; whole recipe loads validate them too. The optional version-one line is `relay_placement offsetX shelfY`; omitted fields retain 3.10 / 2.10 exactly. Undo, save copy and Apply follow ordinary staged construction. Open `examples/tensile/liftworks-placement-b.tensile` and use manual K unarmed to observe the 4.30 m offset / 2.60 m shelf example. This remains bounded module placement, not arbitrary physics-object construction.


## G6 — authored split Rebound layout

Copy `examples/tensile/rebound-layout.tensile`, edit it in a text editor and open it with
`tensile-play.exe --recipe examples/tensile/rebound-layout.tensile`. It opens in **4 Authored**,
with the same two individually driven native grips as split Rebound; drag either ring,
Q/E changes A, A/D changes B, Tab selects the W/S grip, Space releases both, R resets,
and 5 returns to the independent built-in Rebound comparison. The authored layout is
retained when you return to tab 4. The graphical Workshop now also edits split Rebound (see G9 below).

```text
tensile 1
template rebound
name Rebound Workshop - Spaced Banks
bay_centers -1.50 1.65
spring_masks 63 63
```

The centers are independently placeable in world Z (metres), ordered A then B.
Each must be within -3.5…3.5 m with at least 2.30 m center separation. World bounds,
native grip centers, every grain of each bank and its own receiver membership follow
the authored placement. The default -1.15/1.15 reproduces the retained split fixture.

Each decimal mask is 0–63, with bits 0…5 corresponding to local spring-column Z indices
0, 1, 2, 18, 19, 20. Each included column contributes eight actual native ram-to-pinned-anchor
restoring links. 63/63 is fully connected, 21/42 alternates opposite columns,
and 63/0 keeps B's identical stock, pins, latch and curtain while disconnecting its
restoring springs. A zero mask intentionally permits a nonwinning experiment.
No new material or force bus, no motion injection, no new acceptance tolerance.
Both banks must still physically recover all 275 original stock grains each with
the existing actual seam/fuse and dwell rules. Undocumented fields, duplicate
fields, overlaps, reversed centers, invalid or overflowing masks are refused.

CPU construction checks prove 7,920 original grains and 49,366/49,318/49,270 actual links
for full/alternating/both-disconnected layouts; the independently translated receiver
rejects wrong-bank and out-of-range stock. Interactive native outcome of the new
authored placement still needs qualification. The optional diagnostic
`tensile-witness rebound-layout examples/tensile/rebound-layout.tensile`
loads the ordinary recipe and runs a matched B-disconnected control, reporting actual
native results, native stock conservation and reset; it is not yet registered as a passing GPU CTest.


## G7 — authored cross-bank shear coupler

Open `examples/tensile/rebound-coupled.tensile` as an ordinary authored Rebound
recipe. Its native B restoring bank is disconnected, but A and B's facing ram
edges are joined through eight actual crossed spring links. This is a physical
connection experiment, not an automatic command relay or assertion of successful
energy delivery. The existing independent grip controls remain unchanged.

```text
tensile 1
template rebound
name Rebound Coupler - Alternate Rows
bay_centers -1.15 1.15
spring_masks 63 0
coupler_rows 85
```

`coupler_rows` is a decimal mask 0–255, with bits 0–7 corresponding to the eight
bottom-to-top native ram rows. Each enabled row creates two crossed structural
material-7 links between the facing movable ram edges, with true initial
geometry rest lengths. No grain, pin, receiver, fuse, stock identity, grip,
local spring column or prior local link is altered. The links use the existing
nonfrangible native constraint material; they are long elastic endpoint
constraints, not thick collision rods, a pulley, or a real engineering device.
Zero or omitted leaves the existing separated-bank recipe unchanged, and the
canonical writer omits the unused field. Invalid, fractional, trailing,
duplicate or unsupported-template values reject.

The gameplay renderer draws teal lines for the actual intact coupler links
and a live count, using actual native endpoint positions and broken bits.
The receiver still requires the exact same two physical 275-grain stocks,
both fuse/curtain sets and unchanged settle dwell. New native telemetry
records actual per-bank ram center X, intact link census and maximum
absolute link strain among the intact coupler links; it does not fabricate
work, efficiency or a successful launch. The optional diagnostic
`tensile-witness rebound-coupler examples/tensile/rebound-coupled.tensile`
compares the same A-only 65% preload and B-disabled local springs with and
without the coupler, logs native excursions/strain/physical results and checks
original-stock census and reset. Neither a positive transfer effect nor a win
is claimed until the actual CUDA experiment has been run.

## G9 - staged Rebound construction workshop

Select the built-in Rebound chamber (tab 5), then click Workshop or press B.
An existing authored split Rebound opens its exact recipe; otherwise the Workshop
starts a separate split layout with both restoring banks connected. The live
attempt remains untouched while editing. Choose each bank centre in world Z
in 0.10 m steps; the +/- controls refuse overlapping bays, rather than moving the
other bay. Spring stiffness changes the native restoring material in increments of
100,000, within the existing authored limits. Use minus (Off) or plus (On) on
each A/B spring column and each bottom-to-top cross-coupler row independently.
Each local column is eight native restoring links and each cross row is one pair
of existing crossed constraints. Disconnection retains all original finite stock.

The initial Y=.20 m plan slice draws actual spring and cross links respectively
in green and gold, behind native grain sections. INSPECT shows orthographic
grain sections, initialized to A's centre and ram height. Undo/redo, Restore,
Save Copy, Open, Cancel and Apply follow the ordinary staged Workshop flow.
Open a split Rebound recipe from the Rebound Workshop; Liftworks recipes
remain in the Liftworks Workshop. Draft-only staging does not simulate;
Apply creates the usual authored playable split fixture on tab 4. The existing
stock, grip and score rules are unchanged.

Native CPU-only authoring and real memory-DC GDI staging controls qualified;
the integrated GPU Apply/Cancel/native-actuation witness is compiled and
registered but pending GPU qualification. See [G9 evidence](TENSILE-G9-WORKSHOP-20270101-1237.md).

The final Copy spring layout row uses B>A or A>B to copy the six native
local restoring-column switches in one undoable edit. Matched banks are a
no-op; positions, crossed rows and material stiffness are retained. See
[G10 evidence](TENSILE-G10-SPRING-COPY-20270101-1337.md).

In the Rebound Workshop, Left/Right arrow keys translate both banks together
by 0.10 m in Z. The entire draft step is refused if either bank would
exceed the authored range; the existing minimum gap remains enforced.
One undo or redo restores the corresponding pair. In the section inspector
the arrows continue moving the inspection planes, not the model.
