#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "jsfluid/app_config.hpp"
#include "jsfluid/cpu_solver.hpp"
#include "jsfluid/fluid_grid.hpp"
#include "jsfluid/scenario.hpp"

namespace
{

class TestFailure final : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

void require(const bool condition, const std::string_view message)
{
    if (!condition)
    {
        throw TestFailure(std::string(message));
    }
}

void requireNear(const double actual, const double expected, const double tolerance,
                 const std::string_view message)
{
    if (std::abs(actual - expected) > tolerance)
    {
        throw TestFailure(std::string(message) + ": actual=" + std::to_string(actual) +
                          " expected=" + std::to_string(expected));
    }
}

template <typename Exception, typename Function>
void requireThrows(Function &&function, const std::string_view message)
{
    try
    {
        std::invoke(std::forward<Function>(function));
    }
    catch (const Exception &)
    {
        return;
    }
    throw TestFailure(std::string(message));
}

std::vector<float> fieldFor(const jsfluid::FluidGrid &grid, const float value = 0.0F)
{
    return std::vector<float>(grid.CellCount(), value);
}

void testGridLayoutAndValidation()
{
    const jsfluid::FluidGrid grid(3, 2);
    require(grid.Stride() == 5, "stride includes left and right halo cells");
    require(grid.CellCount() == 20, "cell count includes the full halo");
    require(grid.Index(0, 0) == 0, "origin index is zero");
    require(grid.Index(4, 3) == 19, "last halo index is contiguous");
    require(grid.IsInterior(1, 1), "first interior cell is recognized");
    require(!grid.IsInterior(0, 1), "halo is not interior");
    requireThrows<std::out_of_range>(
        [&]
        {
            static_cast<void>(grid.Index(5, 0));
        },
        "out-of-layout index is rejected");
    requireThrows<std::invalid_argument>(
        []
        {
            static_cast<void>(jsfluid::FluidGrid(1, 2));
        },
        "undersized grids are rejected");
}

void testBoundaryModesAndCorners()
{
    const jsfluid::FluidGrid grid(2, 2);
    auto makeInterior = [&]
    {
        auto field = fieldFor(grid);
        field[grid.Index(1, 1)] = 1.0F;
        field[grid.Index(2, 1)] = 2.0F;
        field[grid.Index(1, 2)] = 3.0F;
        field[grid.Index(2, 2)] = 4.0F;
        return field;
    };

    auto scalar = makeInterior();
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::Scalar, scalar);
    requireNear(scalar[grid.Index(0, 1)], 1.0, 0.0, "scalar copies left edge");
    requireNear(scalar[grid.Index(2, 3)], 4.0, 0.0, "scalar copies top edge");
    requireNear(scalar[grid.Index(0, 0)], 1.0, 0.0, "scalar corner averages adjacent edges");

    auto horizontal = makeInterior();
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::HorizontalVelocity, horizontal);
    requireNear(horizontal[grid.Index(0, 1)], -1.0, 0.0,
                "horizontal velocity reverses at vertical wall");
    requireNear(horizontal[grid.Index(1, 0)], 1.0, 0.0,
                "horizontal velocity copies at horizontal wall");
    requireNear(horizontal[grid.Index(0, 0)], 0.0, 0.0,
                "horizontal velocity corner averages signs");

    auto vertical = makeInterior();
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::VerticalVelocity, vertical);
    requireNear(vertical[grid.Index(0, 1)], 1.0, 0.0, "vertical velocity copies at vertical wall");
    requireNear(vertical[grid.Index(1, 0)], -1.0, 0.0,
                "vertical velocity reverses at horizontal wall");
}

void testClearAndInjectionBoundaries()
{
    jsfluid::CpuSolver solver(8, 5);
    solver.AddDensity(3, 2, 4.0F);
    solver.AddVelocity(3, 2, 1.5F, -2.0F);
    requireNear(solver.DensityAt(3, 2), 4.0, 0.0, "density injection is additive");
    requireNear(solver.VelocityXAt(3, 2), 1.5, 0.0, "horizontal injection is additive");
    requireNear(solver.VelocityYAt(3, 2), -2.0, 0.0, "vertical injection is additive");
    requireThrows<std::out_of_range>(
        [&]
        {
            solver.AddDensity(0, 2, 1.0F);
        },
        "halo injection is rejected");
    requireThrows<std::invalid_argument>(
        [&]
        {
            solver.AddVelocity(2, 2, std::numeric_limits<float>::infinity(), 0.0F);
        },
        "non-finite injection is rejected");

    solver.Clear();
    solver.Step();
    requireNear(solver.TotalDensity(), 0.0, 0.0, "cleared density stays zero through a step");
    requireNear(solver.MaximumSpeed(), 0.0, 0.0, "cleared velocity stays zero through a step");
    require(solver.AllFinite(), "cleared solver remains finite");
}

void testAdvectionConstantAndTranslation()
{
    const jsfluid::FluidGrid grid(6, 4);
    auto source = fieldFor(grid);
    auto output = fieldFor(grid);
    auto velocityX = fieldFor(grid);
    auto velocityY = fieldFor(grid);
    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            source[grid.Index(x, y)] = 2.0F;
        }
    }
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::Scalar, source);
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::HorizontalVelocity, velocityX);
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::VerticalVelocity, velocityY);
    jsfluid::numerics::Advect(grid, jsfluid::BoundaryType::Scalar, output, source, velocityX,
                              velocityY, 0.1F);
    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            requireNear(output[grid.Index(x, y)], 2.0, 1.0e-6,
                        "zero-velocity advection preserves a constant field");
        }
    }

    std::fill(source.begin(), source.end(), 0.0F);
    std::fill(output.begin(), output.end(), 0.0F);
    std::fill(velocityX.begin(), velocityX.end(), 1.0F);
    std::fill(velocityY.begin(), velocityY.end(), 0.0F);
    source[grid.Index(2, 2)] = 1.0F;
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::Scalar, source);
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::HorizontalVelocity, velocityX);
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::VerticalVelocity, velocityY);
    jsfluid::numerics::Advect(grid, jsfluid::BoundaryType::Scalar, output, source, velocityX,
                              velocityY, 1.0F / static_cast<float>(grid.Width()));
    requireNear(output[grid.Index(3, 2)], 1.0, 1.0e-6,
                "one-cell positive velocity translates an impulse right");
    requireNear(output[grid.Index(2, 2)], 0.0, 1.0e-6, "translated impulse leaves its source cell");
}

void testProjectionReducesDivergence()
{
    const jsfluid::FluidGrid grid(18, 14);
    auto velocityX = fieldFor(grid);
    auto velocityY = fieldFor(grid);
    auto pressure = fieldFor(grid);
    auto divergence = fieldFor(grid);
    auto scratch = fieldFor(grid);

    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            const float phaseX = 2.0F * std::numbers::pi_v<float> * static_cast<float>(x) /
                                 static_cast<float>(grid.Width());
            const float phaseY = 2.0F * std::numbers::pi_v<float> * static_cast<float>(y) /
                                 static_cast<float>(grid.Height());
            velocityX[grid.Index(x, y)] = std::sin(phaseX) * std::cos(phaseY);
            velocityY[grid.Index(x, y)] = std::cos(phaseX) * std::sin(phaseY);
        }
    }
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::HorizontalVelocity, velocityX);
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::VerticalVelocity, velocityY);
    const double before = jsfluid::numerics::DivergenceL2(grid, velocityX, velocityY);
    jsfluid::numerics::Project(grid, velocityX, velocityY, pressure, divergence, scratch,
                               jsfluid::RelaxationMethod::GaussSeidel, 40);
    const double after = jsfluid::numerics::DivergenceL2(grid, velocityX, velocityY);
    require(after < before * 0.75, "projection materially reduces L2 divergence");
}

void testDiffusionSmoothsImpulseForBothMethods()
{
    const jsfluid::FluidGrid grid(9, 7);
    auto source = fieldFor(grid);
    source[grid.Index(5, 4)] = 1.0F;
    jsfluid::numerics::SetBoundary(grid, jsfluid::BoundaryType::Scalar, source);

    auto gaussSeidel = fieldFor(grid);
    auto jacobi = fieldFor(grid);
    auto scratch = fieldFor(grid);
    jsfluid::numerics::Diffuse(grid, jsfluid::BoundaryType::Scalar, gaussSeidel, source, 0.001F,
                               0.1F, jsfluid::RelaxationMethod::GaussSeidel, 2, scratch);
    std::fill(scratch.begin(), scratch.end(), 0.0F);
    jsfluid::numerics::Diffuse(grid, jsfluid::BoundaryType::Scalar, jacobi, source, 0.001F, 0.1F,
                               jsfluid::RelaxationMethod::Jacobi, 2, scratch);

    for (const auto &field : {std::cref(gaussSeidel), std::cref(jacobi)})
    {
        require(field.get()[grid.Index(5, 4)] > 0.0F && field.get()[grid.Index(5, 4)] < 1.0F,
                "diffusion lowers but preserves the impulse center");
        require(field.get()[grid.Index(4, 4)] > 0.0F,
                "diffusion spreads an impulse to its neighbor");
        require(std::all_of(field.get().begin(), field.get().end(),
                            [](const float value)
                            {
                                return std::isfinite(value);
                            }),
                "diffusion remains finite");
    }
    require(!std::equal(gaussSeidel.begin(), gaussSeidel.end(), jacobi.begin()),
            "Gauss-Seidel and Jacobi remain separately observable methods");
}

void testScriptDeterminismAndRuntimeSizes()
{
    for (const auto dimensions :
         {std::pair<std::size_t, std::size_t>{64, 64}, {256, 256}, {37, 23}})
    {
        jsfluid::SolverParameters parameters;
        parameters.iterations = 4;
        parameters.relaxation = jsfluid::RelaxationMethod::Jacobi;
        jsfluid::CpuSolver solver(dimensions.first, dimensions.second, parameters);
        const auto metrics = jsfluid::RunScriptedScenario(solver, 2, 100.0F, 5.0F);
        require(metrics.finite, "representative runtime-sized grid remains finite");
        require(solver.Density().size() == (dimensions.first + 2) * (dimensions.second + 2),
                "runtime-sized field uses the documented halo layout");
    }

    jsfluid::CpuSolver first(24, 18);
    jsfluid::CpuSolver second(24, 18);
    const auto firstMetrics = jsfluid::RunScriptedScenario(first, 16, 80.0F, 3.0F);
    const auto secondMetrics = jsfluid::RunScriptedScenario(second, 16, 80.0F, 3.0F);
    require(std::equal(first.Density().begin(), first.Density().end(), second.Density().begin()),
            "scripted density output is deterministic");
    require(
        std::equal(first.VelocityX().begin(), first.VelocityX().end(), second.VelocityX().begin()),
        "scripted velocity output is deterministic");
    require(firstMetrics.totalDensity == secondMetrics.totalDensity,
            "scripted metrics are deterministic");
}

void testArgumentParsing()
{
    const std::vector<std::string_view> arguments{
        "jsfluid",     "--width", "32",          "--height", "20",           "--dt", "0.05",
        "--diffusion", "0.001",   "--viscosity", "0.002",    "--iterations", "8",    "--relaxation",
        "jacobi",      "--steps", "9",           "--output", "result.pgm",
    };
    const auto config = jsfluid::ParseArguments(arguments, jsfluid::ApplicationKind::Headless);
    require(config.width == 32 && config.height == 20, "named grid dimensions parse");
    requireNear(config.solver.timeStep, 0.05, 1.0e-6, "named time step parses");
    require(config.solver.relaxation == jsfluid::RelaxationMethod::Jacobi,
            "named relaxation method parses");
    require(config.steps == 9, "named step count parses");
    require(config.outputPath == "result.pgm", "named output path parses");

    const std::vector<std::string_view> viewerArguments{
        "jsfluid",
        "--updates-per-second",
        "120",
        "--no-vsync",
    };
    const auto viewerConfig =
        jsfluid::ParseArguments(viewerArguments, jsfluid::ApplicationKind::Viewer);
    requireNear(viewerConfig.updatesPerSecond, 120.0, 1.0e-6,
                "viewer update rate parses independently of numerical time step");
    requireNear(viewerConfig.solver.timeStep, 0.1, 1.0e-6,
                "viewer update rate does not alter numerical time step");
    require(!viewerConfig.verticalSync, "viewer vertical synchronization option parses");

    const std::vector<std::string_view> invalidUpdateRate{
        "jsfluid",
        "--updates-per-second",
        "0",
    };
    requireThrows<std::invalid_argument>(
        [&]
        {
            static_cast<void>(
                jsfluid::ParseArguments(invalidUpdateRate, jsfluid::ApplicationKind::Viewer));
        },
        "non-positive viewer update rates are rejected");

    const std::vector<std::string_view> help{"jsfluid", "--help"};
    require(jsfluid::ParseArguments(help, jsfluid::ApplicationKind::Viewer).showHelp,
            "help option is recognized");
    const std::vector<std::string_view> invalid{"jsfluid", "64", "0.1"};
    requireThrows<std::invalid_argument>(
        [&]
        {
            static_cast<void>(jsfluid::ParseArguments(invalid, jsfluid::ApplicationKind::Viewer));
        },
        "fragile positional arguments are rejected");
}

}  // namespace

int main()
{
    using Test = std::pair<std::string_view, std::function<void()>>;
    const std::vector<Test> tests{
        {"grid layout and validation", testGridLayoutAndValidation},
        {"boundary modes and corners", testBoundaryModesAndCorners},
        {"clear and injection boundaries", testClearAndInjectionBoundaries},
        {"advection constant and translation", testAdvectionConstantAndTranslation},
        {"projection divergence", testProjectionReducesDivergence},
        {"diffusion methods", testDiffusionSmoothsImpulseForBothMethods},
        {"determinism and runtime sizes", testScriptDeterminismAndRuntimeSizes},
        {"argument parsing", testArgumentParsing},
    };

    std::size_t failures = 0;
    for (const auto &[name, test] : tests)
    {
        try
        {
            test();
            std::cout << "[PASS] " << name << '\n';
        }
        catch (const std::exception &error)
        {
            ++failures;
            std::cerr << "[FAIL] " << name << ": " << error.what() << '\n';
        }
    }

    std::cout << (tests.size() - failures) << '/' << tests.size() << " tests passed\n";
    return failures == 0 ? 0 : 1;
}
