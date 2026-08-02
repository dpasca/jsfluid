#include <exception>
#include <iomanip>
#include <iostream>

#include "jsfluid/app_config.hpp"
#include "jsfluid/scenario.hpp"

int main(int argc, char* argv[])
{
    try
    {
        const auto config = jsfluid::ParseArguments(argc, argv, jsfluid::ApplicationKind::Headless);
        if (config.showHelp)
        {
            std::cout << jsfluid::Usage(argv[0], jsfluid::ApplicationKind::Headless);
            return 0;
        }

        jsfluid::CpuSolver solver(config.width, config.height, config.solver);
        const auto metrics =
            jsfluid::RunScriptedScenario(solver, config.steps, config.sourceDensity, config.force);
        jsfluid::WritePgm(solver, config.outputPath);
        const auto metricsPath = jsfluid::MetricsPathFor(config.outputPath);
        jsfluid::WriteMetricsJson(metrics, metricsPath);

        std::cout << std::setprecision(10) << "scenario=" << metrics.width << 'x' << metrics.height
                  << " steps=" << metrics.steps
                  << " relaxation=" << jsfluid::ToString(metrics.relaxation)
                  << " total_density=" << metrics.totalDensity
                  << " max_density=" << metrics.maximumDensity
                  << " max_speed=" << metrics.maximumSpeed
                  << " divergence_l2=" << metrics.divergenceL2
                  << " finite=" << (metrics.finite ? "true" : "false") << '\n'
                  << "wrote " << config.outputPath << " and " << metricsPath << '\n';
        return metrics.finite ? 0 : 2;
    }
    catch (const std::exception &error)
    {
        std::cerr << "jsfluid_headless: " << error.what() << "\n\n"
                  << jsfluid::Usage(argc > 0 ? argv[0] : "jsfluid_headless",
                                    jsfluid::ApplicationKind::Headless);
        return 1;
    }
}
