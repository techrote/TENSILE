# TENSILE WIP journal

## Kickoff

- Imported the exact Granularity-Hyper committed baseline `cbdf62260417525539e553c23d2a40378c68aca9` with existing source, history and notices. Game documents only; no runtime changes.
- Engine observation: the stock solver has named grip poses and pinned particles, material link strain break thresholds and cloth; pinning is kinematic. Learn how to observe actual release and receiver state before designing powered winches or rigid cargo.
- Build observation: upstream defaults to SM 89 for local builds. Use an explicit SM 75 build for DevRig GTX 1650 Super, and confirm the SDK and hardware before reporting native support.
- Next: author The Sling Press as one native playable chamber with visible seating, miss/tear and exact clean-retry controls.

## Add a checkpoint

Date · exact commit/build · milestone and changed files · real player action and outcome · command/platform/measurements · failure or uncertainty · one next dependency. Keep useful failed experiments and control results, not repeated route logs or private machine paths.
## Sling Press · first native vertical slice

- A two-axis knit with diagonal and bend links carries one permanently linked payload. The left steel frame supports the pinned rear edge; the kinematic draw bar tilts and stretches the far edge. There is no scripted launch, particle teleportation, or timed win. The rib retracts as a real fixture; the payload moves only via the CUDA contact solver and gravity. Catch qualification requires all 27 original cargo particles in the catcher at rest for 20 consecutive ticks after release.
- Failed experiment: combining downward and large horizontal motion in the normal draw tore 35 links before release. Extending beyond the normal range now adds its own excessive horizontal stretch, instead of making the normal action an overdraw. The cloth is slightly concave across its width and the rib was moved clear of the sling surface to stop launching cargo sideways when opened.
- Qualification scope: isolated Windows x64 CUDA witness on DevRig GTX 1650 SUPER (SM 75), CUDA 12.8.93 / MSVC 19.44, at 1,279 particles, 2,285 links, 16 substeps. Both game and witness build from the native test project. No foreground launch, Vulkan frame, interactive control or AMD run is claimed. See build guide for commands.
- Next: qualify the Windows game with actual mouse input and carry this same scene/controller into an opt-in Vulkan viewer presentation, restoring useful orbit/zoom and using a narrow readback for the goal. This tiny chamber currently uses an identity snapshot of just 1,279 particles for the preview and objective.
- Native witness: normal strokes 95%, 100% and 107% all seated 27/27 after 131, 127 and 118 release frames respectively. Before release, a 240-frame 100% draw held cargo at x=0.424 behind the x=0.52 rib, with 0/27 in the receiver. Opening with no draw and opening immediately at 95% independently missed; overdraw tore 20 physical links. Reset restored empty receiver and reproducible fresh state between trials. No non-finite particles. Native solver time around 1.2–1.6 ms per 1/60-s update at sampled decisive frames; this is not rendered frame timing.
