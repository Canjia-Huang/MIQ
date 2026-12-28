# MIQ

[![Build and test](https://github.com/Canjia-Huang/MIQ/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Canjia-Huang/MIQ/actions/workflows/ci.yml)

This project builds two command-line tools for surface UV parameterization using [Geolio](https://github.com/Canjia-Huang/geolio/tree/895750ee44a49329729043eb8fd659f1b085ae64/src/geolio/MIQ).

- **MIQ** fits UV gradients to a cross field with quarter-turn transitions across seams.
- **OptimizedMIQ** also adjusts boundary corners and performs continuous symmetric Dirichlet optimization before integer fitting.

Both write per-corner texture coordinates on triangles. Extracting quadrilaterals from the UV grid is a separate step.

| Input mesh | Cross field | Parametrization |
| :---: | :---: | :---: |
| ![Input mesh](.assets/input_mesh.png) | ![Cross field](.assets/cross_field.png) | ![Parametrization](.assets/parametrization.png) |

## Build and test

Use CMake 3.30 or later, a C++20 compiler, Eigen, and Git. On Linux, install BLAS and LAPACK development packages as well. Follow Geolio's build instructions to build Geogram including `geogram_gfx` and set `GEOGRAM_DIR` to the Geogram source directory.

Check out Geolio with its submodules in `../geolio`, or pass `-DGEOLIO_DIR=/path/to/geolio`. CI pins Geolio revision `895750ee44a49329729043eb8fd659f1b085ae64` with the refactored MIQ and OptimizedMIQ APIs. This revision no longer requires a separate libigl checkout.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
./build/bin/MIQ --help
./build/bin/OptimizedMIQ --help
```

With a multi-configuration generator, look for both executables in `build/bin/Release`.

The CLI links to `Geolio::geolio`. CMake loads Geolio's dependencies and library with `GEOLIO_ENABLE_COMISO=ON` and skips Geolio's applications. Geolio fetches its pinned CoMISo revision during configuration. For offline builds, set `-DFETCHCONTENT_SOURCE_DIR_COMISO=/path/to/CoMISo` to a matching checkout named `CoMISo`.

## Usage

Compute a 4-RoSy field on Fandisk (12,946 triangles) and save both outputs. Reuse the field with the optimized solver at the same scale.

```sh
./build/bin/MIQ -i data/fandisk.geogram -o build --out-cross build
./build/bin/OptimizedMIQ -i data/fandisk.geogram -f build/fandisk_miq.fra -o build/optimized.geogram
```

For integer seam translations without boundary alignment, use the grid mode.

```sh
./build/bin/MIQ --in-mesh data/fandisk.geogram --in-cross build/fandisk_miq.fra \
  --mode grid --align-singular-vertices -s 40 --out-mesh build/fandisk_s40.obj
```

### Mesh and cross field

| Option | Behavior |
| --- | --- |
| `-i`, `--in-mesh`, `--i-mesh` | Required nonempty, consistently oriented 2D or 3D manifold surface. Polygonal faces are triangulated before solving. |
| `-f`, `--in-cross`, `--i-cross`, `--in-fra` | Optional FRA in post-triangulation face order. Supply one row per triangle with at least two XYZ axes. MIQ uses the first two. Without a file, Geolio computes a 4-RoSy field constrained by sharp features or the first edge of face zero. |
| `-o`, `--out`, `--out-mesh`, `--o-mesh` | Pass explicit filenames unchanged to Geogram. Use OBJ or Geogram to preserve per-corner UVs. |
| `--out-cross`, `--o-cross` | Save the field before matching as six numbers per triangle in U.x U.y U.z V.x V.y V.z order. |

Both solvers save a mesh on every successful run. The examples below use `-i data/fandisk.geogram`.

| Argument | Mesh written |
| --- | --- |
| Omit `--out` | `fandisk.obj` in the working directory |
| `--out results` (existing directory) or `--out results/` | `results/fandisk.obj` |
| `--out results/map` | `results/map` (Geogram may reject a missing extension) |
| `--out map.obj` or `--out map.geogram` | The specified file |
| `--out map.mesh` | `map.mesh` |

Geogram selects the writer from the filename extension. Some formats discard UVs. Missing parent directories are created. Both solvers use the same default mesh name, so choose different paths to retain both results. If the destination would overwrite the input mesh or field, the command fails. For example, use `-i model.obj -o mapped.obj` when the input is in the working directory.

`--out-cross` remains optional. A directory uses the input stem plus `_miq.fra` or `_optimized_miq.fra`. Explicit field filenames are used as supplied. The field and mesh destinations must be distinct.

### Constraints and rounding

| `--mode` | Seam translations | Boundary edges | Interior singular vertices |
| --- | --- | --- | --- |
| `seamless` | Real | Optional alignment | Optional snapping |
| `grid` | Integer | Optional alignment | Optional snapping |
| `igm` (default) | Integer | Integer grid lines | Integer grid points |

In `seamless` and `grid`, use `--align-boundary` to hold U or V constant along each boundary edge, allowing fractional values. Use `--align-singular-vertices` to snap both coordinates of interior singularities. These flags affect UVs only. The legacy `--snap-bdy` selects `igm` and `--relax-bdy` selects `grid` with singular snapping. Use these shortcuts without `--mode`. Unlike the old implementation, boundary snapping alone no longer constrains automatic field generation.

| Option | Default | Behavior |
| --- | --- | --- |
| `-s`, `--scale` | 30 | Positive finite multiplier divided by the bounding-box diagonal. Larger values produce a finer grid. |
| `--snap-feature` | 180 | Interior dihedral threshold in degrees from 0 to 180. Snap sharper 3D edges to integer lines in all modes. 180 disables detection. |
| `--round-vertices` | None | Space-separated zero-based vertex indices to snap to integer UVs in all modes. |
| `--max-stiffening-iters`, `--stiffening-iterations` | 5 | Nonnegative solve pass limit including the initial solve. 0 and 1 skip stiffening. |
| `--local-iterations` | 5 | Nonnegative local CoMISo rounding iteration count. |
| `--direct-rounding` | Off | Round integer variables simultaneously. |
| `--repair-iterations` | 30 | OptimizedMIQ only. Nonnegative limit on nonlinear steps. Zero disables repair. |
| `--distortion-weight` | 0.1 | OptimizedMIQ only. Finite nonnegative dimensionless symmetric Dirichlet weight. Zero disables repair. |

### Checking the result

Both commands report flipped and flat triangle counts, the minimum signed UV-to-surface area ratio and the RMS and maximum normalized stretch errors. RMS is area-weighted. The CLI returns a nonzero status for invalid inputs, solver exceptions and file errors reported by Geolio or Geogram. Remaining flips or collapses produce a warning and the map is still saved. Integer fitting can reintroduce defects after optimization. Even positive local areas cannot rule out global overlap.

### References

- David Bommes, Henrik Zimmer and Leif Kobbelt. [Mixed-Integer Quadrangulation](https://doi.org/10.1145/1531326.1531383). ACM Transactions on Graphics 28(3), Article 77, 2009.
- H. Brückler, David Bommes and Marcel Campen. [Volume Parametrization Quantization for Hexahedral Meshing](https://doi.org/10.1145/3528223.3530123). ACM Transactions on Graphics 41(4), Article 60, 2022. Geolio adapts the constraint classes in Fig. 2 to surfaces.
- Heng Liu and David Bommes. [Locally Meshable Frame Fields](https://doi.org/10.1145/3592457). ACM Transactions on Graphics 42(4), Article 112, pp. 1–20, 2023. OptimizedMIQ adapts the AlgoHex repair approach to triangle charts.
