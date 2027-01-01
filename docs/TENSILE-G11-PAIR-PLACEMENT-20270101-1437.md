# G11 - coordinated placement of the Rebound pair

Exact draft #13 head 106ed4adcbc29fa482ab1ea53ae3d770715ad9d2, unchanged
stacked predecessor #12. Left/Right arrows in the Rebound Workshop shift
both staged banks 0.10 m along Z in one transaction. Existing independently
editable centre controls remain, and the inspector retains its own arrow
controls. A blocked step refuses the entire move, rather than clipping
one bank or squeezing the paired geometry. Strict native 2.30 m minimum
gap and +/-3.5 m centre bounds remain; numeric rounding at minimum gap
is corrected by a representable outward step. No new authored field or
solver/scoring rule. One undo/redo restores the exact authored pair.
No live actuation or changed finite stock.

Focused actual native CPU builder witness, Cloud GCC 14.2.0 C++20 /O2
TENSILE_RECIPE_ONLY, exit 0. Used asymmetric spring masks 21/42, 85 crossed
rows and 500000 material stiffness at minimum-gap default placement.
7,920 finite grains / 49,326 actual native links. After one right step,
all positions retained X/Y/radius; Z, both native grip centres and both
world Z bounds shifted 0.10 m (2e-6 tolerance). All source identities,
phases, group boundaries, link endpoints/material/weaker retained;
all local/cross rest lengths equal within that same numeric tolerance.
Both directions and zero crossing, invalid direction rejection, exact
single undo/redo, left/right authored bounds, refused-step redo retention,
other-workshop exclusion and actual encoded recipe file reopen passed.
No previous host matrix replay.

Executable SHA256 c82895cd924479318075e66410788f7af0dd81e124b8d2edae3ba2e8beb5657c.
Log SHA256 a2e90cca0c724e04d9b0429ae28f2e564de8494ba5b792a74fe2b858b67bd27b.

Focused host CMake target registered; direct executable tested, CTest
registration not independently run. No DevRig access, foreground,
Win32 compile/GDI, native CUDA motion or gameplay qualification this wake.
The existing G9 integrated Apply/Cancel/actuation witness remains pending
an idle device. No pictures, generated binaries or raw logs in proposed git.
