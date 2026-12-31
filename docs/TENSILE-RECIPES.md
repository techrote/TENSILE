# TENSILE authored native recipes (v1)

The fourth chamber is **Twin-Net Catchworks**, a bigger two-grip transfer with a real pinned secondary deformable receiver. Start `tensile-play.exe` then click **4 Authored**, or load the same machine from source:

```
tensile-play.exe --recipe examples/tensile/dual-net.tensile
```

The portable evaluator can use `tensile-play.exe --recipe dual-net.tensile`. This is an editable *initial native scene*, not a runtime save, arbitrary parts graph or physics editor. Existing 1/2/3 remain independent legacy fixtures.

## Recipe grammar
UTF-8 text with ASCII field names; metres and native scalar values. Whitespace separates arguments. Comments begin with #. First two nonblank lines are `tensile 1` and `template sling|bridge|transfer|workshop`. A template supplies defaults; override only what you need. Fields cannot repeat. All unsupported keys, malformed arguments, scene bounds and native capacity violations are rejected instead of ignored. Names use letters/digits/spaces and -_. 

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
