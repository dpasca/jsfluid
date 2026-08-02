# Pre-CUDA CPU baseline — 2026-08-02

These measurements establish a local reference for later CPU/CUDA comparisons. They are not a
cross-machine performance claim.

## Environment

- Apple M2 Pro, 12 CPU cores (8 performance + 4 efficiency), 32 GB memory
- macOS 26.4.1 (25E253), arm64
- AppleClang 21.0.0
- CMake 4.1.3 and Ninja 1.13.2
- `macos-release` preset, warnings treated as errors
- Grid: 256 × 256 interior cells plus one-cell halo
- Time step `0.1`, diffusion `0`, viscosity `0`, 20 relaxation iterations
- 5 warm-up steps, 40 timed steps per repeat, 5 repeats
- Timing includes CPU solver steps and excludes rendering, startup, and serialization

## Benchmark

| Relaxation | Minimum | Median | Mean | Median per step |
|---|---:|---:|---:|---:|
| Gauss-Seidel | 844.754 ms | 869.601 ms | 874.234 ms | 21.740 ms |
| Jacobi | 670.139 ms | 677.417 ms | 679.335 ms | 16.935 ms |

Command form:

```bash
./build/macos-release/bin/jsfluid_benchmark \
  --width 256 --height 256 --steps 40 --warmup 5 --repeats 5 \
  --relaxation <gauss-seidel-or-jacobi>
```

## Deterministic scripted reference

Two separate 64 × 64, 120-step Jacobi runs produced byte-identical PGM and JSON files.

- Total density: `182.3029279`
- Maximum density: `13.25219536`
- Maximum speed: `0.02338774316`
- L2 divergence: `0.004680640336`
- PGM SHA-256: `15014c0fa02af387eb5d0681ba616cfd2bd702af8d35bf3dac103b8cddade42b`
- Metrics SHA-256: `94726a7341017fdd413dbb0f4d1d2f88a75211fa6c0f66c25c01c4a5259215e3`

## Validation gates

- Debug configure/build/test: passed
- Release configure/build/test: passed
- AddressSanitizer + UndefinedBehaviorSanitizer tests: passed
- Completely external release build and CTest run: passed
- Missing GLFW submodule configure failure: passed with the documented recovery command
- Interactive smoke: Apple OpenGL 4.1 core context, Apple M2 Pro renderer, GLSL 4.10; initial
  density render completed without debug OpenGL errors
- Release viewer soak: 10:39 with repeated density/velocity injection, clears, visualization
  cycling, and alternating 512/640-pixel window sizes; RSS peaked at 96,784 KB during initial
  driver/framebuffer allocation, stabilized around 86–89 MB, ended at 86,976 KB, and exited cleanly
  through `Q`

Timings should be remeasured with the same executable settings when a CUDA backend is introduced.
The CPU Jacobi implementation is the numerical comparison target; it is not expected to match the
in-place Gauss-Seidel field bit for bit.
