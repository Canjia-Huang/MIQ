//
// Created by huangcanjia <huangcanjia0214@gmail.com> on 2026/9/19.
// Copyright (c) 2026 Graphics@XMU (https://graphics.xmu.edu.cn). All rights reserved.
//
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#include <CLI/CLI.hpp>
#include <geogram/basic/command_line_args.h>
#include <geogram/mesh/mesh_repair.h>
#include <geolio/MIQ/optimized_miq.h>
#include <geolio/io/fra_io.h>

namespace fs = std::filesystem;
using MIQ = geolio::MixedIntegerQuadrangulation;

#ifdef USE_OPTIMIZED_MIQ
constexpr auto program = "OptimizedMIQ";
constexpr auto suffix = "_optimized_miq";
#else
constexpr auto program = "MIQ";
constexpr auto suffix = "_miq";
#endif

static fs::path mesh_output_path(fs::path path, const fs::path& input) {
    if (path.empty() || fs::is_directory(path) || !path.has_filename()) {
        path /= input.stem();
        path += ".obj";
    }
    return path;
}

static bool same_file(const fs::path& a, const fs::path& b) {
    if (a.empty() || b.empty())
        return false;
    if (fs::exists(a) && fs::exists(b))
        return fs::equivalent(a, b);
    return fs::weakly_canonical(fs::absolute(a)) == fs::weakly_canonical(fs::absolute(b));
}

static void add_features(MIQ& solver, const GEO::Mesh& mesh, double angle) {
    if (mesh.vertices.dimension() != 3) {
        std::cerr << "Warning: skipping sharp feature detection on a 2D mesh.\n";
        return;
    }
    const double threshold = (180 - angle) * std::numbers::pi / 180;
    std::vector<GEO::vec3> normals(mesh.facets.nb());
    for (auto f : mesh.facets)
        normals[f] = GEO::Geom::triangle_normal(mesh.facets.point(f, 0), mesh.facets.point(f, 1),
                                                mesh.facets.point(f, 2));
    for (auto f : mesh.facets) {
        for (GEO::index_t edge = 0; edge < 3; ++edge) {
            const auto neighbor = mesh.facets.adjacent(f, edge);
            // Visit each interior edge once, in the original facet order.
            if (neighbor != GEO::NO_FACET && f < neighbor &&
                GEO::Geom::angle(normals[f], normals[neighbor]) > threshold)
                solver.hard_features.push_back({f, edge});
        }
    }
    std::cout << "Sharp feature edges: " << solver.hard_features.size() << '\n';
}

int main(int argc, char** argv) try {
    CLI::App app{"Compute per-corner surface UVs using Geolio " + std::string(program) + "."};
    argv = app.ensure_utf8(argv);
    std::string input, field, output, field_output, mode = "igm";
    double scale = 30, angle = 180;
    bool boundary = false, singular = false, snap = false, relax = false, direct = false;
    int passes = 5, local = 5;
    std::vector<GEO::index_t> vertices;
    app.add_option("-i,--in-mesh,--i-mesh", input, "Surface mesh")->required()->check(CLI::ExistingFile);
    app.add_option("-f,--in-cross,--i-cross,--in-fra", field, "FRA per triangle (default: compute 4-RoSy)")
        ->check(CLI::ExistingFile);
    app.add_option("-o,--out,--out-mesh,--o-mesh", output,
                   "Mesh file or directory. Geogram uses explicit filenames as given. Default: <input stem>.obj");
    app.add_option("--out-cross,--o-cross", field_output, "FRA file or directory");
    app.add_option("-s,--scale", scale, "Positive gradient multiplier relative to the bounding-box diagonal")
        ->capture_default_str();
    app.add_option("--mode", mode, "Parameterization constraints")
        ->check(CLI::IsMember({"seamless", "grid", "igm"}))->capture_default_str();
    app.add_flag("--align-boundary", boundary, "Keep U or V constant on each boundary edge (integer in igm)");
    app.add_flag("--align-singular-vertices", singular, "Snap interior singular vertices (always on in igm)");
    app.add_flag("--snap-bdy", snap, "Legacy shortcut for --mode igm")->excludes("--mode");
    app.add_flag("--relax-bdy", relax, "Legacy shortcut for --mode grid --align-singular-vertices")
        ->excludes("--mode")->excludes("--snap-bdy")->excludes("--align-boundary");
    app.add_option("--snap-feature", angle, "Snap 3D interior edges below this dihedral angle in degrees (180 disables)")
        ->capture_default_str();
    app.add_option("--round-vertices", vertices, "Zero-based vertex indices to snap to integer UVs");
    app.add_option("--max-stiffening-iters,--stiffening-iterations", passes, "Solve passes (0 or 1 skips stiffening)")
        ->check(CLI::NonNegativeNumber)->capture_default_str();
    app.add_option("--local-iterations", local, "Local CoMISo rounding iterations")
        ->check(CLI::NonNegativeNumber)->capture_default_str();
    app.add_flag("--direct-rounding", direct, "Round integer variables simultaneously");
#ifdef USE_OPTIMIZED_MIQ
    int repair = 30;
    double weight = 0.1;
    app.add_option("--repair-iterations", repair, "Maximum nonlinear steps (0 disables repair)")
        ->check(CLI::NonNegativeNumber)->capture_default_str();
    app.add_option("--distortion-weight", weight, "Symmetric Dirichlet weight (0 disables repair)")
        ->capture_default_str();
#endif
    CLI11_PARSE(app, argc, argv);

    if (!std::isfinite(scale) || scale <= 0)
        throw std::invalid_argument("Scale must be finite and positive.");
    if (!std::isfinite(angle) || angle < 0 || angle > 180)
        throw std::invalid_argument("Feature angle must be between 0 and 180 degrees.");
#ifdef USE_OPTIMIZED_MIQ
    if (!std::isfinite(weight) || weight < 0)
        throw std::invalid_argument("Distortion weight must be finite and nonnegative.");
#endif
    const auto mesh_path = mesh_output_path(output, input);
    fs::path fra(field_output);
    if (!fra.empty() && (fs::is_directory(fra) || !fra.has_filename()))
        fra /= fs::path(input).stem().string() + suffix + ".fra";
    if (same_file(mesh_path, input) || same_file(mesh_path, field) || same_file(fra, input) || same_file(fra, field) ||
        same_file(mesh_path, fra))
        throw std::invalid_argument("Outputs must be distinct from each other and from the inputs.");

    GEO::initialize(GEO::GEOGRAM_INSTALL_ALL);
    GEO::CmdLine::import_arg_group("standard");
    GEO::CmdLine::import_arg_group("algo");
    GEO::Mesh mesh;
    if (!mesh.load(input))
        throw std::runtime_error("Cannot load " + input);
    if (!mesh.facets.nb() || (mesh.vertices.dimension() != 2 && mesh.vertices.dimension() != 3))
        throw std::invalid_argument("Expected a nonempty 2D or 3D surface mesh.");
    mesh.vertices.set_double_precision();
    if (!mesh.facets.are_simplices()) {
        std::cerr << "Warning: triangulating polygonal faces before matching the field.\n";
        GEO::mesh_repair(mesh, GEO::MESH_REPAIR_TRIANGULATE);
        if (!mesh.facets.nb() || !mesh.facets.are_simplices())
            throw std::runtime_error("Triangulation failed.");
    }
    mesh.facets.connect();
    for (auto v : vertices)
        if (v >= mesh.vertices.nb())
            throw std::invalid_argument("Vertex index out of range: " + std::to_string(v));

    auto& attributes = mesh.facet_corners.attributes();
    GEO::Attribute<double> uv;
    if (attributes.is_defined("tex_coord")) {
        if (!GEO::Attribute<double>::is_defined(attributes, "tex_coord", 2))
            throw std::invalid_argument("Incompatible facet corner tex_coord attribute.");
        uv.bind(attributes, "tex_coord");
    } else
        uv.create_vector_attribute(attributes, "tex_coord", 2);

#ifdef USE_OPTIMIZED_MIQ
    geolio::OptimizedMIQ solver(mesh, uv);
    solver.repair_iterations = repair;
    solver.distortion_weight = weight;
#else
    MIQ solver(mesh, uv);
#endif
    solver.scale = scale;
    solver.mode = relax || mode == "grid" ? MIQ::Mode::GridAutomorphism :
                  mode == "igm" ? MIQ::Mode::IntegerGridMap : MIQ::Mode::Seamless;
    solver.align_boundary = boundary;
    solver.align_singular_vertices = singular || relax;
    solver.stiffening_iterations = passes;
    solver.local_iterations = local;
    solver.direct_rounding = direct;
    solver.round_vertices = std::move(vertices);
    if (angle < 180)
        add_features(solver, mesh, angle);
    if (!field.empty()) {
        GEO::index_t axes;
        std::vector<double> frames;
        if (!geolio::fra_load(field, axes, frames) || axes == GEO::NO_INDEX || axes < 2 ||
            frames.size() != std::size_t{3} * axes * mesh.facets.nb())
            throw std::invalid_argument("Expected one FRA frame per triangle (" +
                                        std::to_string(mesh.facets.nb()) + " frames).");
        solver.initialize_cross_field(axes, frames.data());
    }
    solver.compute();
    const auto quality = solver.quality();
    std::cout << "Triangles: " << mesh.facets.nb()
              << "\nFlipped triangles: " << quality.flipped
              << "\nFlat triangles: " << quality.flat
              << "\nMinimum Jacobian determinant: " << quality.min_determinant
              << "\nRMS stretch error: " << quality.rms_distortion
              << "\nMaximum stretch error: " << quality.max_distortion << '\n';

    for (const auto& path : {mesh_path, fra})
        if (path.has_parent_path())
            fs::create_directories(path.parent_path());
    if (!mesh.save(mesh_path.string()))
        throw std::runtime_error("Cannot save " + mesh_path.string());
    std::cout << "Saved " << mesh_path.string() << '\n';
    if (!fra.empty()) {
        std::vector<double> frames;
        solver.get_cross_field(frames);
        if (!geolio::fra_save(fra.string(), 2, frames))
            throw std::runtime_error("Cannot save " + fra.string());
        std::cout << "Saved " << fra.string() << '\n';
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << program << ": " << error.what() << '\n';
    return 1;
}
