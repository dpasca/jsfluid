# Inside JSFluid

## An illustrated guide to the current CPU solver

JSFluid is a small, readable implementation of the grid-based fluid method popularized by Jos
Stam. This guide explains what the program stores, what happens during one simulation step, why the
pressure solve matters, and how the resulting fields become pixels. Every implementation detail
described here is present in the current code.

<p align="center">
  <img src="assets/solver-pipeline.svg" alt="The JSFluid solver pipeline" width="920">
</p>

## 1. Lineage, attribution, and scope

The algorithmic lineage starts with Jos Stam's 1999 SIGGRAPH paper, *Stable Fluids*, and its compact
game-oriented presentation, *Real-Time Fluid Dynamics for Games*, at GDC 2003. The historical source
preserved in this repository identifies itself as the prototype distributed with the 2003
presentation. Davide Pasca subsequently refactored and extended that source; the present project
keeps those historical implementations beside a modern runtime-sized CPU solver.

This is a visual fluid-effects demonstration. It favors stability, interactivity, and inspectable
code. It is not an engineering CFD package, does not claim strict physical accuracy, and should not
be used to validate aircraft, structures, weather, or other safety-critical systems.

The repository does not currently contain a project-wide license. The known history, baseline,
third-party components, and unresolved licensing caveat are recorded in
[the provenance notes](../PROVENANCE.md).

## 2. The state of the fluid

The simulation keeps several fields over a two-dimensional Cartesian grid:

- **Velocity** **u** = `(u, v)` says how the fluid moves at every cell.
- **Density** `d` is a passive visible quantity—the white material in the viewer—carried by the
  velocity field.
- **Pressure** `p` is an intermediate scalar used to remove divergence from velocity.
- Scratch fields hold the previous or next value while an operation reads one field and writes
  another.

The continuous equations motivating the demo can be summarized as

$$
\frac{\partial \mathbf{u}}{\partial t}
= -(\mathbf{u}\cdot\nabla)\mathbf{u}
+ \nu\nabla^2\mathbf{u}
- \nabla p
+ \mathbf{f},
\qquad
\nabla\cdot\mathbf{u}=0,
$$

and, for the visible density,

$$
\frac{\partial d}{\partial t}
= -(\mathbf{u}\cdot\nabla)d
+ \kappa\nabla^2 d
+ s.
$$

Here `ν` is velocity viscosity, `κ` is density diffusion, **f** is an applied force, and `s` is a
density source. JSFluid does not solve this expression monolithically. It splits a time step into
small operations that are easier to implement and test.

## 3. Grid storage and the physical halo

`FluidGrid(width, height)` describes the interior cells selected at runtime. Each field is a
contiguous row-major array with one extra cell on every side:

```text
stride     = width + 2
cell count = (width + 2) × (height + 2)
index      = x + stride × y
```

<p align="center">
  <img src="assets/grid-and-halo.svg" alt="Interior cells, physical halo, and a five-point stencil"
       width="820">
</p>

The outer ring is the **physical halo**. It encodes the boundary of the simulated box. Scalar values
and tangential velocity are copied at a wall, while the normal velocity component changes sign. A
corner averages its two adjacent halo values. These rules live in
[`SetBoundary`](../../src/jsfluid/cpu_solver.cpp#L123).

## 4. One complete simulation step

[`CpuSolver::Step`](../../src/jsfluid/cpu_solver.cpp#L415) advances velocity first and density second:

1. Diffuse horizontal and vertical velocity.
2. Project the diffused velocity to reduce divergence.
3. Advect both velocity components through that velocity field.
4. Project velocity again.
5. Diffuse density.
6. Advect density through the projected velocity.

Sources are added before a step by the viewer or deterministic scenario. The default diffusion and
viscosity coefficients are zero, but the same paths support nonzero values.

### 4.1 Diffusion

Diffusion spreads a quantity into neighboring cells. JSFluid uses an implicit discretization, which
turns diffusion into a linear system. Repeated relaxation updates each cell from its source value and
its north, south, east, and west neighbors.

### 4.2 Projection

An incompressible velocity field should have zero divergence. Projection performs three operations:

1. Measure the divergence of the current velocity.
2. Solve a Poisson equation for pressure.
3. Subtract the pressure gradient from velocity.

Pressure is globally coupled: changing pressure in one region can affect velocity elsewhere.
Projection is therefore not merely a local correction; repeated pressure relaxation communicates
divergence across the grid.

### 4.3 Semi-Lagrangian advection

For every destination cell, advection follows the velocity backward in time, finds the earlier sample
position, and bilinearly interpolates the four surrounding source cells. This “backtrace and sample”
method remains stable for large time steps, but it introduces numerical dissipation. Sample
positions are clamped to the stored domain before interpolation.

The implementation is in [`Advect`](../../src/jsfluid/cpu_solver.cpp#L189).

## 5. Gauss–Seidel and Jacobi relaxation

JSFluid retains two fixed-iteration relaxation methods:

| Method | Reads during an iteration | Update behavior |
|---|---|---|
| Gauss–Seidel | A mixture of old and newly written neighbor values | Updates in place; traversal order influences an iteration |
| Jacobi | Only the previous complete field | Writes a separate destination field |

Gauss–Seidel stays closest to the historical CPU implementation. Jacobi writes each iteration to a
separate scratch field, applies the boundary conditions, and copies the result back for the next
iteration. Both methods currently run serially. Equal iteration counts do not imply equal
convergence, so the two methods are tested through invariants and tolerances rather than expected to
produce identical fields.

The shared five-point iteration is implemented in
[`linearSolve`](../../src/jsfluid/cpu_solver.cpp#L29), and the numerical contract is summarized in
[`Docs/NUMERICS.md`](../NUMERICS.md).

## 6. From fields to pixels

The solver has no graphics dependency. The viewer uploads density as a single-channel floating-point
texture and draws velocity as line segments. `V` cycles flat density, smooth density, and velocity
views.

<table>
  <tr>
    <td><img src="../jsfluid_density_macos.png" alt="Smooth-density view" width="390"></td>
    <td><img src="../jsfluid_velocity_macos.png" alt="Velocity-vector view" width="390"></td>
  </tr>
  <tr>
    <td align="center"><em>Smooth density</em></td>
    <td align="center"><em>Velocity vectors</em></td>
  </tr>
</table>

The numerical arrays remain authoritative. Rendering does not feed values back into the simulation,
which lets the headless runner, tests, benchmark, and viewer consume the same CPU library.

## 7. Verification and performance

The test suite covers grid indexing, all boundary modes, advection, diffusion, projection,
deterministic scenarios, invalid inputs, rectangular domains, and finite-value checks. Debug,
optimized Release, and ASan/UBSan presets exercise the same headless solver.

`jsfluid_benchmark` measures simulation steps without rendering or file output. Comparisons should
include a warm-up, several repeats, and a stated grid size, relaxation method, iteration count,
compiler, CPU, and build type. The current CPU measurements are recorded in
[`Docs/results/cpu_baseline.md`](../results/cpu_baseline.md).

## 8. Code-reading map

| Topic | Source |
|---|---|
| Grid dimensions, stride, and indexing | [`fluid_grid.hpp`](../../include/jsfluid/fluid_grid.hpp) |
| Numerical operations | [`cpu_solver.cpp`](../../src/jsfluid/cpu_solver.cpp) |
| Solver-owned fields and public API | [`cpu_solver.hpp`](../../include/jsfluid/cpu_solver.hpp) |
| Deterministic scripted inputs | [`scenario.cpp`](../../src/jsfluid/scenario.cpp) |
| Interactive input and fixed-rate stepping | [`app.cpp`](../../src/viewer/app.cpp) |
| Density texture and velocity-line rendering | [`renderer_gl.cpp`](../../src/viewer/renderer_gl.cpp) |
| Numerical and validation tests | [`solver_tests.cpp`](../../tests/solver_tests.cpp) |

## References

1. Jos Stam, [*Stable Fluids*](https://doi.org/10.1145/311535.311548), SIGGRAPH 1999, pp. 121–128.
   Jos Stam's [publication page](https://www.josstam.com/publications) provides historical context.
2. Jos Stam, [*Real-Time Fluid Dynamics for Games*](https://damassets.autodesk.net/content/dam/autodesk/www/autodesk-reasearch/Publications/pdf/realtime-fluid-dynamics-for.pdf),
   Game Developers Conference, 2003.
