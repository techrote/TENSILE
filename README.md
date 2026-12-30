# TENSILE

**Stretch the machine until it works.** TENSILE is a planned native 3D puzzle game about grabbing and deforming real cloth, elastic stock and brittle joins to get awkward cargo through compact industrial machinery. A cloth sling can carry a load, throw it, or tear and drop it depending on what the player actually does.

**Status:** first native Sling Press prototype. The separate `tensile-play` executable uses the imported CUDA solver; the original Granularity editor is unchanged. The game loop, native input action handler and actual offscreen preview are verified on a Turing GPU; foreground manual play and Vulkan remain pending.

- [Game design and implementation roadmap](docs/TENSILE-PLAN.md)
- [Windows build and verification](docs/TENSILE-BUILD.md)
- [Development journal](docs/TENSILE-JOURNAL.md)
- [Original Granularity README at the imported source revision](https://github.com/techrote/Granularity-Hyper/blob/cbdf62260417525539e553c23d2a40378c68aca9/README.md) and [artist guide](docs/START.md)

The first playable target is **The Sling Press**: pick up a sealed payload in a woven sling, draw the sling past a narrow obstruction, and release the payload into a catcher. Win only when the physical payload seats; a torn sling or overshot throw is a real failure with a fast retry. Stretch, release and force transmission should be understandable just by looking at the rig.

Based on [Granularity by msa206](https://github.com/msa206/Granularity), via [Granularity-Hyper](https://github.com/techrote/Granularity-Hyper), preserving the original Git history and [GPL-3.0-only license](LICENSE), [limited linking permission](LICENSING.md) and [third-party notices](THIRD_PARTY.txt). Inherited example assets have their own [CC0 notice](examples/CC0-1.0.txt).
