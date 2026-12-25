# MIQ

[![Build and test](https://github.com/Canjia-Huang/MIQ/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Canjia-Huang/MIQ/actions/workflows/ci.yml)

MIQ computes a mixed-integer UV parameterization of a surface mesh using [Geolio](https://github.com/Canjia-Huang/geolio). The output OBJ contains triangles with texture coordinates. Extracting quadrilaterals from the UV grid is a separate step.

## Build and test

Use CMake 3.30 or later, a C++20 compiler, Eigen, and Git. On Linux, install BLAS and LAPACK development packages as well. Follow Geolio's build instructions to build Geogram including `geogram_gfx` and set `GEOGRAM_DIR` to the Geogram source directory.

Check out Geolio with its submodules in `../geolio` and [libigl](https://github.com/libigl/libigl) in `../libigl`. For other locations, pass `-DGEOLIO_DIR=/path/to/geolio` and `-DLIBIGL_DIR=/path/to/libigl` when configuring. Geolio also supports an installed libigl package.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
./build/bin/MIQ --help
```

With a multi-configuration generator, look for the executable in `build/bin/Release`.

The CLI links to `Geolio::geolio`. CMake loads Geolio's dependencies and library with `GEOLIO_ENABLE_COMISO=ON` and skips Geolio's applications. Geolio fetches its pinned CoMISo revision during configuration. For offline builds, set `-DFETCHCONTENT_SOURCE_DIR_COMISO=/path/to/CoMISo` to a matching checkout named `CoMISo`.

## Usage

Compute a cross field and parameterize the included four-triangle square.

```sh
./build/bin/MIQ --in-mesh data/square.obj --out-mesh build --out-cross build
```

Reuse the saved field with a different grid scale and a free boundary.

```sh
./build/bin/MIQ --in-mesh data/square.obj --in-cross build/square_miq.fra \
  --relax-bdy -s 12 --out-mesh build/relaxed.obj
```

| Option | Behavior |
| --- | --- |
| `--in-mesh`, `--i-mesh` | Required surface mesh. Polygonal faces are triangulated before solving. |
| `--in-cross`, `--i-cross` | Optional FRA field in triangle order. Use one row per triangle with two XYZ directions per row. Omit to compute a 4-RoSy field. |
| `--scale`, `-s` | Positive gradient scale. Larger values produce a finer grid. Default is 30. |
| `--snap-bdy`, `--relax-bdy` | Align open boundaries to the integer grid by default. Use `--relax-bdy` to disable alignment. |
| `--snap-feature` | For 3D meshes, constrain edges with an interior dihedral angle below the specified angle in degrees. The default of 180 disables feature detection. |
| `--out-mesh`, `--o-mesh` | Save the parameterized mesh. Use a format that supports per-corner UVs, such as OBJ. |
| `--out-cross`, `--o-cross` | Save the cross field as two XYZ vectors per triangle. |

Each output is optional. Pass a file path or an existing directory. For directory outputs, MIQ appends `_miq.obj` or `_miq.fra` to the input mesh stem.
