# CFD Solver

A C++20 finite-volume solver for scalar transport on structured hexahedral
meshes. The current implementation supports:

- steady diffusion and convection;
- transient scalar transport using implicit Euler time integration;
- multiple scalar fields with individual diffusivities and boundary conditions;
- Upwind, Central Difference, and Linear Upwind convection schemes;
- structured mesh generation and native mesh serialization;
- VTU field output and line-sampled CSV output;
- C++ tests and Python tools for scheme comparison and plotting.

This is not yet a Navier–Stokes solver. Velocity is an input field, currently
uniform over the mesh; the solver does not compute velocity or pressure.

Work is in progress...

## Contents

- [Requirements and build](#requirements-and-build)
- [Project structure](#project-structure)
- [Mesh generation and loading](#mesh-generation-and-loading)
- [Preparing a simulation case](#preparing-a-simulation-case)
- [Running a simulation](#running-a-simulation)
- [Numerical methods](#numerical-methods)
- [Output and plotting](#output-and-plotting)
- [Tests](#tests)
- [Current scope and limitations](#current-scope-and-limitations)

## Requirements and build

Requirements:

- a C++ compiler with C++20 support;
- CMake 3.20 or newer;
- Ninja;
- Eigen 3 available in the system include paths;
- Python 3, NumPy, and Matplotlib for the analysis scripts.

From the repository root:

```bash
cmake -S Source -B Source/build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build Source/build
ctest --test-dir Source/build --output-on-failure
```

The application executables are placed in `Bin/`:

- `Bin/Main.exe` runs the case found in the current working directory;
- `Bin/Grid.exe` generates the mesh configured in `Source/apps/grid.cpp`.

## Project structure

| Path | Responsibility |
| --- | --- |
| `Source/apps/` | Simulation and mesh-generation applications |
| `Source/include/mesh/`, `Source/src/mesh/` | Mesh entities and connectivity, geometry, and boundary-patch construction |
| `Source/include/meshio/`, `Source/src/meshio/` | Mesh generation and native mesh file conversion |
| `Source/include/fields/` | Scalar and vector fields |
| `Source/include/physics/` | Dirichlet and Neumann boundary conditions |
| `Source/include/numerics/` | Sparse linear system and gradient methods |
| `Source/include/process/`, `Source/src/process/` | Diffusion, convection, time derivative, and solver support |
| `Source/include/io/`, `Source/src/io/` | Case reader, output configuration, VTU writer, and CSV exporter |
| `Source/tests/` | Tests grouped by component |
| `Examples/` | Example case definitions and associated local data |

The main simulation flow is:

1. `CaseReader` parses `simulation.info`, loads the `.mesh` file, and builds
   physics, field, and output configuration.
2. `MeshConverter` reconstructs faces, cell adjacency, geometry, and boundary
   patches from the native mesh file.
3. For each time step and scalar field, `main.cpp` assembles diffusion and
   convection contributions, adding the transient term when applicable.
4. `LinearSystem` assembles the sparse matrix and Eigen's BiCGSTAB solver
   computes the updated field.
5. Linear Upwind recomputes the Green–Gauss gradient and deferred correction in
   an outer iteration.
6. `SimulationRunner` reports iteration statistics and writes requested
   outputs.

## Mesh generation and loading

The mesh contains nodes, hexahedral cells, faces, owner/neighbour connectivity,
geometric quantities, and boundary-patch identifiers. The native `.mesh`
format stores the information required to reconstruct the mesh at simulation
startup.

The current `Grid.exe` configuration is hard-coded in
`Source/apps/grid.cpp`; domain lengths, cell counts, and output name are not
command-line arguments. To generate a different mesh, edit its `MeshConfig`
and mesh name, rebuild, and run `Grid.exe` from the directory where the files
should be written. The application builds connectivity, face/cell geometry,
and Cartesian boundary patches, then writes both a native `.mesh` file and a
VTU file.

In `simulation.info`, `mesh = MeshName` resolves to `MeshName.mesh` relative to
the case file. A relative or absolute path can also be supplied, with or
without the `.mesh` extension.

## Preparing a simulation case

`Main.exe` does not currently accept a case path as a command-line argument.
Run it from the directory containing `simulation.info`. If that exact file
does not exist, the reader accepts a single `.info` file in the current
directory; it reports an error if multiple candidates are present.

The following is a generic steady scalar-transport case definition:

```ini
name = Example.vtu
type = scalarTransport
mesh = Box
scalar fields = C1

density = 1.0
diffusivity = 0.1
initial velocity = 1.0, 0.0, 0.0
initial values = 0.0

dt = 0
timesteps = 0

convection scheme = Upwind
tolerance = 1e-10
maxIterations = 10000

xmin
type = Dirichlet
value = 1.0

xmax
type = Dirichlet
value = 0.0

ymin
type = Neumann
value = 0.0

ymax
type = Neumann
value = 0.0

zmin
type = Neumann
value = 0.0

zmax
type = Neumann
value = 0.0

vtk = true, 1
csv = true, 1
csv start points = (0, 0.5, 0.5)
csv end points = (2, 0.5, 0.5)
csv resolution = 101
```

### Input keys

| Key | Meaning |
| --- | --- |
| `name` | Base name used for output files |
| `type` | Case type; scalar transport is currently implemented |
| `mesh` | Name or path of the native `.mesh` file |
| `scalar fields` | Comma-separated field names |
| `diffusivity` | One diffusivity per scalar field, in matching order |
| `initial values` | One uniform initial value per scalar field |
| `density` | Uniform density; defaults to 1 if omitted |
| `initial velocity` | Uniform vector components `u, v, w` |
| `dt`, `timesteps` | Time step size and number of time steps |
| `convection scheme` | `Upwind`, `Central Difference`, or `Linear Upwind` |
| `tolerance`, `maxIterations` | Shared/default solver tolerance and iteration limit |
| `inner tolerance`, `max inner iterations` | Linear solver settings |
| `outer tolerance`, `max outer iterations` | Linear Upwind outer-loop settings |

The supported boundary patches are the six Cartesian sides:
`xmin`, `xmax`, `ymin`, `ymax`, `zmin`, and `zmax`. For each patch, `type` and
`value` may contain comma-separated entries, one per scalar field in the order
declared by `scalar fields`. Dirichlet specifies the face value. Neumann
specifies the normal derivative used by the boundary discretization. Inflow
convection requires a Dirichlet condition.

The convection scheme must be specified. `timesteps = 0` selects a steady
solve; a positive number enables a transient solve and requires `dt > 0`.
Transient integration currently uses implicit Euler only; there is no time
integration method selector.

## Running a simulation

Build the application, change to a case directory containing
`simulation.info`, and invoke the executable, for example:

```bash
cd /path/to/case
/path/to/CFD_solver/Bin/Main.exe
```

The current working directory is used to locate the case and to write outputs.
The mesh path, in contrast, is resolved relative to the `.info` file.

When enabled, output is written for the initial configuration before the
solution loop. During a transient run, output is then written at the configured
interval and always at the final time step. For example, 10 steps with an
interval of 3 produce output at the initial state and steps 3, 6, 9, and 10.

For Linear Upwind, the solver prints a per-field summary for each outer
iteration: BiCGSTAB inner iterations, linear residual, RMS field change, and
convergence status. Upwind and Central Difference do not require this outer
correction loop.

## Numerical methods

The implemented equation transports scalar fields with diffusion and
convection, using specified density and velocity. Face convection fluxes use
`rho * U · S`; the diffusion contribution uses diffusivity, face area, and
the distance between cell centres. In transient cases, the implicit time term
contributes `rho * cell_volume / dt` to the matrix diagonal.

### Convection schemes

Choose a scheme with the `convection scheme` key.

#### Upwind

The face value is taken from the upstream cell. This is robust and generally
avoids spurious oscillations in convection-dominated problems, but it is
**first-order accurate** and introduces numerical diffusion. Sharp profiles
and boundary layers may therefore look smeared; mesh refinement is needed to
reduce this error.

#### Central Difference

At internal faces, the face value is the average of the neighbouring cell
values. It can be more accurate for smooth, resolved solutions, but it is not
monotone. For a uniform one-dimensional mesh, the classical boundedness
criterion is a local cell Péclet number of approximately 2 or less:

```text
Pe_cell = |u| h / Gamma
```

Here `h` is the cell size and `Gamma` is diffusivity. When `Pe_cell > 2`,
non-physical oscillations may occur, especially near steep fronts and boundary
layers. Refining the mesh or increasing physical diffusion reduces the local
Péclet number. The threshold is a reference for the uniform 1D case, not a
general guarantee for multidimensional flows or arbitrary meshes.

#### Linear Upwind

Linear Upwind uses Upwind as its implicit base scheme and adds a deferred
correction reconstructed from the Green–Gauss gradient in the upstream cell.
An outer iteration updates the gradient and correction; `outer tolerance`
controls the volume-weighted RMS change in the field between outer iterations.
When the solution is adequately resolved, this reduces Upwind's numerical
diffusion, at the cost of additional work per solve.

The linear reconstruction is not limited and does not guarantee boundedness:
overshoots may still occur near strong gradients or on coarse meshes. A
formally higher-order scheme does not guarantee second-order global
convergence in a pre-asymptotic regime, near discontinuities, or when
gradients and boundary layers are under-resolved. Green–Gauss is the gradient
method used by the main solver. Least Squares is available in the numerics
module but is not selectable in `simulation.info` and is not used by the main
simulation loop.

### Interpreting the scheme-comparison plots

For a steady 1D problem with constant velocity and diffusivity, and boundary
values `phi(0) = 1`, `phi(L) = 0`, the comparison script uses:

```text
phi(x) = [exp(Pe) - exp(Pe x/L)] / [exp(Pe) - 1]
Pe    = u L / Gamma
```

The global Péclet number `Pe` compares convection and diffusion over the full
domain. `Pe_cell` measures the same balance at the cell scale. A high global
Péclet number can still be resolved if the mesh is fine enough to keep the
local value small. If a boundary layer spans only a few cells, the measured
error may be dominated by resolution and may not yet show the asymptotic
convergence order.

The comparison utility is `Examples/Diffusion_Convection/testSchemes.py`. It
loads nine prepared cases (three schemes and three mesh resolutions), compares
their sampled profiles with the analytical solution, reports local Péclet
numbers and MSE, and estimates observed orders from pairwise meshes and a
three-grid fit. The reported convergence orders use RMSE, the square root of
MSE; a fit including coarse pre-asymptotic grids can be much lower than the
order between the finest grids.

The profile plot uses a colour for each convection scheme and a line style for
each mesh resolution. The analytic solution is shown in black, and the legend
includes the local Péclet number for each numerical case:

![Convection schemes compared with the analytical profile](docs/images/convection-schemes.png)

The log-log convergence plot shows MSE versus the number of cells in x:

![Mean-square error convergence for the three convection schemes](docs/images/convection-convergence.png)

Run the comparison and display the plots with:

```bash
python3 Examples/Diffusion_Convection/testSchemes.py
```

To also save PNG copies, pass an output directory:

```bash
python3 Examples/Diffusion_Convection/testSchemes.py --save-dir docs/images
```

The script expects its prepared mesh and CSV inputs to be present under the
scheme subdirectories. These generated inputs are not included in the
repository; the documentation figures are the saved plots, not copies of the
mesh or simulation output data.

## Output and plotting

### VTU output

`vtk = true, N` enables VTU output every `N` transient steps; the interval must
be positive. In a steady case, the output is written once. The writer exports
the hexahedral mesh, boundary-patch identifiers, and scalar fields as cell
data. VTU is for visualization; simulation startup reads the native `.mesh`
format.

The VTU writer uses `name` literally and does not append `.vtu`. Include the
extension in `name` if desired, for example `name = Example.vtu`. For
transient output the step is inserted before the extension, producing names
such as `Examplet10.vtu`.

### CSV line sampling

`csv = true, N` enables CSV sampling every `N` steps. The lists `csv start
points`, `csv end points`, and `csv resolution` must contain the same number
of entries. Entry `i` in the start list is paired with entry `i` in the end
list; the resolution is the number of uniformly spaced samples, including
both endpoints. Sampled segments must lie within the mesh.

Each CSV contains a `point` column and one column per scalar field. Interior
samples use trilinear interpolation from cell-centred values. Boundary samples
use the Dirichlet face value or, for Neumann, the adjacent cell value. Sampling
currently requires a structured, axis-aligned Cartesian mesh; it is not a
general interpolator for unstructured or skewed meshes.

Current CSV names are `<name>Line1.csv`, `<name>Line2.csv`, and so on for a
steady run. In a transient run, the step suffix is added after the line number,
for example `<name>Line1t10.csv`. Outputs are written to the current working
directory. The `directory` setting is parsed but is not currently applied by
the exporters.

The generic root-level `plot.py` searches for `lineN.csv` and `lineNtX.csv`.
That naming convention does not match the current exporter's `<name>LineN`
prefix. Use filenames in the expected form or update the plotter to work with
the configured case name.

## Tests

Run the test suite with:

```bash
ctest --test-dir Source/build --output-on-failure
```

Test runners are grouped by component:

- `MeshTests`: mesh entities, connectivity, and geometry;
- `MeshIOTests`: mesh generation/conversion, case reading, and CSV export;
- `NumericsTests`: linear system and gradient methods;
- `FieldsTests`: scalar fields;
- `ProcessTests`: diffusion, convection, and time derivative.

## Current scope and limitations

- The solver computes scalar fields only. Velocity is prescribed and uniform;
  pressure and momentum equations are not implemented.
- The application mesh generator is configured in `grid.cpp` and creates a
  uniform structured Cartesian mesh.
- Boundary patches correspond to the six Cartesian domain sides.
- Implicit Euler is the only implemented time-integration scheme.
- The linear system is solved with Eigen BiCGSTAB.
- Linear Upwind uses an un-limited deferred correction; check outer
  convergence, overshoots, and mesh resolution for each case.
- CSV sampling is restricted to structured, axis-aligned Cartesian meshes.
- The output directory setting is not yet honoured, and the generic
  `plot.py` filename pattern does not directly match exporter output names.
