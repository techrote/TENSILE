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