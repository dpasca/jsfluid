# JSFluid

<img src="Docs/jsfluid_density_macos.png" width="400" alt="Modern JSFluid smooth-density view on macOS">
<img src="Docs/jsfluid_velocity_macos.png" width="400" alt="Modern JSFluid velocity view on macOS">

Current macOS viewer: smooth density and velocity modes on the same 64 × 64 simulation.

JSFluid is a small interactive implementation of Jos Stam's “Real-Time Fluid Dynamics for Games”
method. It now has a graphics-independent, runtime-sized CPU solver; deterministic command-line
tools; numerical tests; and a portable GLFW/OpenGL core-profile viewer.

This is a visual “game fluids” demonstration, not an engineering CFD package. It does not model
three-dimensional, compressible, turbulent, or aircraft-scale flow accurately.

## Architecture

| Target | Purpose | Graphics required |
|---|---|---|
| `jsfluid_cpu` | Runtime-sized fields and Gauss-Seidel/Jacobi CPU solvers | No |
| `jsfluid_headless` | Deterministic scripted run, PGM image, and JSON metrics | No |
| `jsfluid_benchmark` | Warmed, repeated CPU simulation timings | No |
| `jsfluid_tests` | Dependency-light numerical and validation tests | No |
| `jsfluid_viewer` | Interactive GLFW/OpenGL visualization | Yes |

Fields use a row-major `(width + 2) × (height + 2)` allocation with a one-cell halo. The viewer and
headless tools consume the same `jsfluid_cpu` library; there is no second solver in the rendering
code. See [Docs/NUMERICS.md](Docs/NUMERICS.md) for the numerical contract.

## Requirements

- CMake 3.24 or newer
- Ninja
- A C++20 compiler
- Git with submodule support
- macOS: current Xcode command-line tools

GLFW 3.4 is pinned as a submodule. Clone recursively, or initialize it after an ordinary clone:

```bash
git clone --recursive <repository-url>
cd jsfluid

# Only needed if the clone was not recursive:
git submodule update --init --recursive
```

No Homebrew GLUT, GLEW, or GLU package is needed. macOS uses Apple's deprecated-but-still-present
OpenGL 4.1 implementation; the renderer deliberately stays within OpenGL 3.3 / GLSL 330 features.

## Build and test on macOS

```bash
./build.sh
./build/macos-release/bin/jsfluid_viewer
```

The wrapper configures, builds, and tests the optimized `macos-release` preset by default. The
equivalent commands are:

```bash
cmake --preset macos-release
cmake --build --preset macos-release
ctest --preset macos-release
```

Debug and sanitizer configurations are explicit opt-ins:

```bash
./build.sh macos-debug

cmake --preset macos-sanitize
cmake --build --preset macos-sanitize
ctest --preset macos-sanitize
```

All products stay below `build/<preset>/`. A plain single-config CMake configure also defaults to
`Release` when `CMAKE_BUILD_TYPE` is not supplied.

For Linux or Windows, use the same CMake options with a local build directory and a supported
generator. The modern viewer is portable through GLFW; platform window-system development packages
may still be required by GLFW on Linux.

## Run

```bash
# Interactive viewer
./build/macos-release/bin/jsfluid_viewer

# Runtime-sized rectangular grid and Jacobi relaxation
./build/macos-release/bin/jsfluid_viewer \
  --width 96 --height 64 --relaxation jacobi

# Deterministic PGM plus JSON metrics
./build/macos-release/bin/jsfluid_headless \
  --width 256 --height 256 --steps 120 --output build/macos-release/out/reference.pgm

# CPU simulation timing only; rendering and file output are excluded
./build/macos-release/bin/jsfluid_benchmark \
  --width 256 --height 256 --steps 40 --warmup 5 --repeats 5
```

Every executable supports `--help`. Solver options are named and validated; invalid dimensions,
coordinates, coefficients, iteration counts, and non-finite values fail with a diagnostic.

### Viewer controls

- Left-drag injects velocity.
- Right-drag or Control-left-drag injects density.
- `V` cycles flat density, smooth density, and velocity views.
- `C` clears the simulation.
- `Escape` or `Q` closes the viewer.

Window and framebuffer sizes are tracked separately for Retina displays. Simulation uses a fixed
60 updates per second by default, driven by `std::chrono::steady_clock`, with bounded catch-up after
a suspended window. This wall-clock update rate is separate from the solver's numerical `--dt`;
pass `--updates-per-second N` to tune it. Vertical synchronization is enabled by default; pass
`--no-vsync` to disable it.

## CMake options

| Option | Default |
|---|---|
| `JSFLUID_BUILD_VIEWER` | `ON` |
| `JSFLUID_BUILD_TESTS` | `ON` |
| `JSFLUID_BUILD_LEGACY` | `OFF` |
| `JSFLUID_WARNINGS_AS_ERRORS` | `OFF` |
| `JSFLUID_ENABLE_SANITIZERS` | `OFF` |

`JSFLUID_BUILD_LEGACY` preserves the original GLUT sample as a Windows-only reference and never
participates in the default build.

## CUDA status

The default project is CPU-only on every platform. CUDA discovery, allocation, kernels, and OpenGL
interop are intentionally absent. A future CUDA backend can mirror the tested row-major Jacobi
reference on a separate NVIDIA/Linux machine without making CUDA a macOS configuration requirement.

## Provenance and licensing

The repository does not currently contain a project-wide license, and the historical files refer to
a missing `license.txt`. Do not assume a blanket license for the repository. The known source
history, preserved baseline commit, and third-party notices are recorded in
[Docs/PROVENANCE.md](Docs/PROVENANCE.md).
