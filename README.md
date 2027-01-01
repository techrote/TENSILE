# TENSILE

**Stretch the machine until it works — or let it tear spectacularly.** TENSILE is a mechanics-first native 3D game about grabbing and deforming real cloth, elastic stock and brittle joins. Its next epic combines elaborate authored elastic-machine puzzles, high-energy chaotic contraptions, direct manipulation and in-world crane/robot control, plus player construction and simulation at substantially larger active physical stock counts. The existing three chambers remain independently playable.

**Status:** eight native playable chambers including Sling Press, Fracture Bridge, Twin-Grip Transfer, Twin-Net Catchworks, Rebound Breach Hall, Cascade Loadworks and Balanceworks. The separate `tensile-play` executable uses the imported CUDA solver; the original Granularity editor is unchanged. The game loop, native input action handler and actual offscreen preview are verified on a Turing GPU; foreground manual play and Vulkan remain pending.

- [Current multistage epic and recurring implementation guide](docs/TENSILE-EPIC.md)
- [Original prototype design and implementation plan](docs/TENSILE-PLAN.md)
- [Windows build and verification](docs/TENSILE-BUILD.md)
- [Development journal](docs/TENSILE-JOURNAL.md)
- [Original Granularity README at the imported source revision](https://github.com/techrote/Granularity-Hyper/blob/cbdf62260417525539e553c23d2a40378c68aca9/README.md) and [artist guide](docs/START.md)

**First Repair (normal launch):** one of two stock catchers has no restoring springs. Press B for the actual construction Workshop; switch all six B spring columns on (or A>B in Copy spring layout), then Apply. Hold E to approximately 65% A preload and D to 85% B preload; wait for the rings to settle, then Space releases the mechanism. The job is complete only when the repaired machine recovers all 275 original pieces in each catcher and passes the native rest dwell. R retries the current construction, B changes it, H restarts the original broken rig. Tabs 1-8 remain available for independent play; launching an explicit recipe still opens that recipe.

**Relay Repair (N or Next Repair after the first job):** restore a disconnected factory relay. In B Workshop, choose Relay wiring and change Isolated to Linked with minus; Apply. Keep the two original stock sizes. Hold S to lower the support to 100%, wait for the raised payload and ballast to settle, then Space assesses. The existing native rest gate releases A; only its actual seated stock and dwell release B. Win when the original 2,280 A and 3,570 B particles are all seated and the native final rest dwell passes. The HUD names each part of the sequence. R retries the current construction, N restores its broken start, H returns to the spring repair. No new solver or acceptance thresholds.

The first playable target is **The Sling Press**: pick up a sealed payload in a woven sling, draw the sling past a narrow obstruction, and release the payload into a catcher. Win only when the physical payload seats; a torn sling or overshot throw is a real failure with a fast retry. Stretch, release and force transmission should be understandable just by looking at the rig.

The second chamber, **Fracture Bridge**, reverses the rule: pull the bridge sideways until its weak orange joint physically tears, dropping the original cargo into the low catch basin. The stronger mesh must remain intact. Press 1/2/3 to switch chambers; each resets to its authored start.

**Twin-Grip Transfer** is a non-destructive tension puzzle. Lift the amber end first, then lower the teal end to build a continuous downhill cloth ramp and convey cargo into the lower catcher. Each grip is independently driven by drag or Tab-selected keyboard input. Either grip alone fails; both together can seat the entire sealed payload without breaking a single link. A/D and E/Q independently drive both grips together; U reopens an intact missed transfer without resetting the physical state. X toggles a view-only receiver cutaway in all three chambers.

Based on [Granularity by msa206](https://github.com/msa206/Granularity), via [Granularity-Hyper](https://github.com/techrote/Granularity-Hyper), preserving the original Git history and [GPL-3.0-only license](LICENSE), [limited linking permission](LICENSING.md) and [third-party notices](THIRD_PARTY.txt). Inherited example assets have their own [CC0 notice](examples/CC0-1.0.txt).

Select **7 Balance** for the gravity-powered truss: lower a real support so dense ballast turns a pinned native lever and raises fastened cargo. Cycle dense/light and Liftworks variants using M; only actual stock height and rest dwell qualify. Other chambers remain independently playable. See the build guide for the complete controls and native witnesses.

Select **8 Gantry** for the crane transfer: direct drag or A/D trolley and W/S hoist, real flexible cables carrying a linked load, a clearance barrier and actual physical latch release. Recover an obstructed approach by lifting the suspended cargo before crossing. Space unlatches; only original stock settling on the right deck counts. See the build guide for limits and controls.

**Liftworks Interlock** (Balance / M twice): raise the native linked payload with its heavy ballast, then assess. A verified lift state enables a second retractable physical support and the linked platen descends under gravity onto a lower stop. Compare the otherwise identical light ballast using M once more. No timed release or animated payload.

**Connected construction:** press **B / Workshop**, set **A→B relay** to Linked, inspect the real parts/stock preview and Apply; the physical settled A platen commands a second native shelf. B dimensions and dwell are editable. Switch to Isolated for the same geometry with the link open, Arrival for a 25% stock-arrival trigger, or Freeform for an unscored playground with J/K manual drops, Space to arm the arrival link, and continued W/S support control. See [recipe guide](docs/TENSILE-RECIPES.md#f3--connected-liftworks-relay-modules).
