#include "jsfluid/scenario.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace jsfluid
{
namespace
{

void ensureParentDirectory(const std::filesystem::path &path)
{
    if (path.has_parent_path())
    {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error)
        {
            throw std::runtime_error("cannot create output directory '" +
                                     path.parent_path().string() + "': " + error.message());
        }
    }
}

}  // namespace

ScenarioMetrics RunScriptedScenario(CpuSolver &solver, const std::size_t steps,
                                    const float sourceDensity, const float force)
{
    if (steps == 0)
    {
        throw std::invalid_argument("scripted scenario step count must be positive");
    }
    if (!std::isfinite(sourceDensity) || sourceDensity < 0.0F || !std::isfinite(force) ||
        force < 0.0F)
    {
        throw std::invalid_argument(
            "scripted scenario source and force must be finite and non-negative");
    }

    solver.Clear();
    const auto &grid = solver.Grid();
    const float timeStep = solver.Parameters().timeStep;
    for (std::size_t step = 0; step < steps; ++step)
    {
        if (step % 4 == 0)
        {
            const std::size_t x = 1 + (step * 17) % grid.Width();
            const std::size_t y = 1 + (step * 31) % grid.Height();
            const int horizontalPattern = static_cast<int>(step % 7) - 3;
            const int verticalPattern = static_cast<int>((step * 3) % 7) - 3;
            solver.AddDensity(x, y, sourceDensity * timeStep);
            solver.AddVelocity(x, y,
                               force * static_cast<float>(horizontalPattern) * timeStep / 3.0F,
                               force * static_cast<float>(verticalPattern) * timeStep / 3.0F);
        }
        solver.Step();
    }

    return ScenarioMetrics{
        .width = grid.Width(),
        .height = grid.Height(),
        .steps = steps,
        .relaxation = solver.Parameters().relaxation,
        .totalDensity = solver.TotalDensity(),
        .maximumDensity = solver.MaximumDensity(),
        .maximumSpeed = solver.MaximumSpeed(),
        .divergenceL2 = solver.DivergenceL2(),
        .finite = solver.AllFinite(),
    };
}

void WritePgm(const CpuSolver &solver, const std::filesystem::path &path)
{
    ensureParentDirectory(path);
    std::ofstream output(path, std::ios::out | std::ios::trunc);
    if (!output)
    {
        throw std::runtime_error("cannot open PGM output '" + path.string() + "'");
    }

    const auto &grid = solver.Grid();
    const float maximum = solver.MaximumDensity();
    const float scale = maximum > 0.0F ? 255.0F / maximum : 0.0F;
    output << "P2\n" << grid.Width() << ' ' << grid.Height() << "\n255\n";
    for (std::size_t y = grid.Height(); y >= 1; --y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            const float normalized = std::clamp(solver.DensityAt(x, y) * scale, 0.0F, 255.0F);
            output << static_cast<int>(std::lround(normalized));
            output << (x == grid.Width() ? '\n' : ' ');
        }
        if (y == 1)
        {
            break;
        }
    }
    if (!output)
    {
        throw std::runtime_error("failed while writing PGM output '" + path.string() + "'");
    }
}

void WriteMetricsJson(const ScenarioMetrics &metrics, const std::filesystem::path &path)
{
    ensureParentDirectory(path);
    std::ofstream output(path, std::ios::out | std::ios::trunc);
    if (!output)
    {
        throw std::runtime_error("cannot open metrics output '" + path.string() + "'");
    }

    output << std::setprecision(17) << "{\n"
           << "  \"width\": " << metrics.width << ",\n"
           << "  \"height\": " << metrics.height << ",\n"
           << "  \"steps\": " << metrics.steps << ",\n"
           << "  \"relaxation\": \"" << ToString(metrics.relaxation) << "\",\n"
           << "  \"total_density\": " << metrics.totalDensity << ",\n"
           << "  \"maximum_density\": " << metrics.maximumDensity << ",\n"
           << "  \"maximum_speed\": " << metrics.maximumSpeed << ",\n"
           << "  \"divergence_l2\": " << metrics.divergenceL2 << ",\n"
           << "  \"finite\": " << (metrics.finite ? "true" : "false") << "\n"
           << "}\n";
    if (!output)
    {
        throw std::runtime_error("failed while writing metrics output '" + path.string() + "'");
    }
}

std::filesystem::path MetricsPathFor(const std::filesystem::path &imagePath)
{
    auto metricsPath = imagePath;
    metricsPath.replace_extension(".metrics.json");
    return metricsPath;
}

}  // namespace jsfluid
