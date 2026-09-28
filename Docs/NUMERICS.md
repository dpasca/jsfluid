# CPU numerical contract

## Grid and ownership

`FluidGrid(width, height)` describes interior dimensions chosen at runtime. Every scalar field is a
contiguous row-major array with:

- one halo cell on every edge;
- `stride = width + 2`;
- `index(x, y) = x + stride * y`; and
- `(width + 2) * (height + 2)` total values.

`CpuSolver` owns density, horizontal/vertical velocity, pressure, divergence, and typed scratch
fields. The public mutation boundary accepts only interior coordinates. Rendering receives read-only
spans.

## Step sequence

A complete step first advances velocity, then density:

1. diffuse horizontal and vertical velocity;
2. project the diffused velocity;
3. semi-Lagrangian advect both velocity components;
4. project again;
5. diffuse density; and
6. semi-Lagrangian advect density through the projected velocity.

Rectangular grids use independent horizontal and vertical cell scales in diffusion, backtracing,
divergence, pressure relaxation, and pressure-gradient subtraction. Boundary modes copy scalar and
tangential values while reversing the normal component of velocity. Corners average their two
adjacent halo values.

## Relaxation references

Two explicitly named fixed-iteration implementations are available:

- `gauss-seidel` updates a field in place and remains the closest CPU reference to the historical
  solver;
- `jacobi` reads the previous iteration and writes a separate scratch field. After the boundary
  values are set, the scratch result is copied back for the next iteration.

The default is 20 iterations. Equal iteration counts do not imply equal fields or convergence:
Gauss-Seidel incorporates new neighboring values immediately, while Jacobi waits until the next
iteration. Tests therefore compare finite values, invariants, smoothing, and divergence reduction,
not cross-compiler floating-point hashes or an assumed bitwise match between methods.

## Validation and limits

Tests cover tiny-grid indexing and halos, all boundary modes and corners, constant and one-cell
advection cases, diffusion of an impulse, projection divergence reduction, cleared-state invariance,
invalid input rejection, deterministic scripted runs, and square/rectangular runtime sizes including
64 × 64 and 256 × 256. Sanitizer presets run the graphics-independent suite under AddressSanitizer
and UndefinedBehaviorSanitizer.

Semi-Lagrangian advection is deliberately dissipative. Density checks use tolerances and qualitative
invariants rather than claiming strict mass conservation.
