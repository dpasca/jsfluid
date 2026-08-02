#include <algorithm>
#include <chrono>
#include <exception>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>

#include "jsfluid/app_config.hpp"
#include "jsfluid/cpu_solver.hpp"

namespace
{

void seed(jsfluid::CpuSolver &solver, const float source, const float force)
{
    const auto &grid = solver.Grid();
    for (std::size_t index = 1; index <= 8; ++index)
    {
        const auto x = 1 + (index * 37) % grid.Width();
        const auto y = 1 + (index * 53) % grid.Height();
        solver.AddDensity(x, y, source * solver.Parameters().timeStep);
        solver.AddVelocity(x, y, force * 0.25F, force * -0.125F);
    }
}

}  // namespace

int main(int argc, char* argv[])
{
    try
    {
        const auto config =
            jsfluid::ParseArguments(argc, argv, jsfluid::ApplicationKind::Benchmark);
        if (config.showHelp)
        {
            std::cout << jsfluid::Usage(argv[0], jsfluid::ApplicationKind::Benchmark);
            return 0;
        }

        jsfluid::CpuSolver warmup(config.width, config.height, config.solver);
        seed(warmup, config.sourceDensity, config.force);
        for (std::size_t step = 0; step < config.warmupSteps; ++step)
        {
            warmup.Step();
        }

        std::vector<double> elapsedMilliseconds;
        elapsedMilliseconds.reserve(config.repeats);
        for (std::size_t repeat = 0; repeat < config.repeats; ++repeat)
        {
            jsfluid::CpuSolver solver(config.width, config.height, config.solver);
            seed(solver, config.sourceDensity, config.force);
            const auto start = std::chrono::steady_clock::now();
            for (std::size_t step = 0; step < config.steps; ++step)
            {
                solver.Step();
            }
            const auto end = std::chrono::steady_clock::now();
            elapsedMilliseconds.push_back(
                std::chrono::duration<double, std::milli>(end - start).count());
            if (!solver.AllFinite())
            {
                throw std::runtime_error("benchmark produced a non-finite field");
            }
        }

        std::sort(elapsedMilliseconds.begin(), elapsedMilliseconds.end());
        const double total =
            std::accumulate(elapsedMilliseconds.begin(), elapsedMilliseconds.end(), 0.0);
        const double median = elapsedMilliseconds[elapsedMilliseconds.size() / 2];
        const double minimum = elapsedMilliseconds.front();
        const double mean = total / static_cast<double>(elapsedMilliseconds.size());
        std::cout << std::fixed << std::setprecision(3) << "grid=" << config.width << 'x'
                  << config.height << " steps=" << config.steps << " repeats=" << config.repeats
                  << " relaxation=" << jsfluid::ToString(config.solver.relaxation)
                  << " iterations=" << config.solver.iterations << '\n'
                  << "simulation_ms min=" << minimum << " median=" << median << " mean=" << mean
                  << " median_per_step=" << median / static_cast<double>(config.steps) << '\n';
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "jsfluid_benchmark: " << error.what() << "\n\n"
                  << jsfluid::Usage(argc > 0 ? argv[0] : "jsfluid_benchmark",
                                    jsfluid::ApplicationKind::Benchmark);
        return 1;
    }
}
