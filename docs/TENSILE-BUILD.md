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

`tensile-play.exe` is a separate game executable; `sand-sim.exe` still opens the original editor. Launch the game, drag the near teal draw-bar handle down (or use Up/Down) to around 100% and let the cargo roll up to the rib, then press Space to lift the physical red rib. Watch the ochre cargo roll out of the sling and settle in the green catcher. Press R for a fresh retry. It is possible to open the gate too early without enough draw or to tear the weave by overpulling. The game holds the kinematic draw bar when you let go of the mouse; Space releases the cargo, not the bar.

To build the prototype and its headless witness without Vulkan, use the x64 Visual Studio Developer PowerShell and a CUDA Toolkit in PATH:

```powershell
cmake -S tests/tensile-native -B build/press -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build/press
ctest --test-dir build/press --output-on-failure
.\build\press\tensile-play.exe
```

If CUDA is in a custom location, also give CMake `-DCUDAToolkit_ROOT=<toolkit>`. This minimal build was compiled with MSVC 19.44 and CUDA 12.8.93. The Win32 preview draws the actual tracked CUDA particle snapshot with a fixed 3/4 view; it is not the Granularity Vulkan editor, does not modify it, and is not an AMD or renderer qualification. With the full upstream prerequisites the standard build also produces the separate `tensile-play` target.
