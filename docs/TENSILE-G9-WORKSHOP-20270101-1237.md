# G9 — Rebound graphical construction authoring (01 Jan 2027, 12:37 lane)

Exact input draft #13 d6957296174f2d28e196813101a9ff68c23dbc62.
This is a player-facing extension of the existing staged Workshop, not another
G7/G8 coupled launch experiment. Existing Liftworks staging remains separate;
no simulator/scoring/stock or built-in scene rule changed.

- Normal Rebound chamber Workshop opens current authored split geometry or a
  separate full-bank starter. 23 controls: independent A/B centre Z, material
  stiffness, 12 local spring column switches and eight crossed-row switches.
  Validated native scene construction is the sole preview source, and failed,
  no-op, or cross-template updates leave history/draft intact. Optional fields
  are the existing v1 recipe fields. Native plan preview now shows actual
  included spring/cross links in green/gold, alongside native grain sections.
- Fresh DevRig MSVC 17.14.40 x64 /O2 /std:c++20 TENSILE_RECIPE_ONLY host
  production contract: exit 0, exact 7,920 grains and 49,366 -> 49,352 links;
  two independent eight-link removals, one crossed two-link insertion, 500,000
  actual material stiffness, all original source and phase identities,
  independent translated grip positions, exact recipe roundtrip including
  every 7,920 position and 49,352 link endpoint/rest/material, history and
  refusal controls. All existing host contract checks also passed.
- Fresh MSVC native view compile and link using unchanged verified simulator,
  scene and fatal objects from the preceding G8 checkout. The focused
  tensile-play --rebound-staged-witness staged-witness exited 0, 12/12
  actual Win32 memory-DC GDI authoring checks, no native Sim created. Actual
  production click handling, overlap refusal, graph/material changes,
  undo/redo, inspector return, save-copy overwrite refusal, restore and reopen.
- Exact saved edit: centre Z -1.25/1.25 m, masks 61/47, coupler_rows 16
  (row 5), spring_stiffness 500000. Actual 704x491 32-bit DIB captures:
  initial b92d4ad8f0901ad80cedbbd9160346623ca1ebb4993c091967634e11ffe84996,
  edited c11360b58cbc187ad986d54d41760411026092db211ab5fe9dc18fa548aac216,
  inspector 5ae4fa7f16f150f386a1627ae8fac88ece82fcfbd1ae15e871da9d42ef7589c8.
  Counted exact rendered spring-green/cross-gold pixels in preview at
  x18..685, y70..136: baseline 80/0, edited 72/36. Not conceptual art.
- Integrated GPU --rebound-workshop-witness compiled and registered but not
  run: DevRig sustained ~35% GPU utilization, 2.0–2.3 GB VRAM used, indicating
  other active GPU/desktop work. No foreground or GPU simulation takeover.
  Next independent hidden integrated witness verifies actual Apply, Cancel,
  split native grip actuation and reset. No GPU gameplay or CTest discovery
  qualification claimed for this increment.

No images, binaries or logs proposed for git, only source, focused test,
recipe docs and this record.
