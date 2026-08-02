#include "jsfluid/app_config.hpp"

#include <charconv>
#include <cmath>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <vector>

#include "jsfluid/fluid_grid.hpp"

namespace jsfluid
{
namespace
{

std::size_t parseSize(const std::string_view text, const std::string_view option)
{
    std::size_t value{};
    const char* const begin = text.data();
    const char* const end = text.data() + text.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end || value == 0)
    {
        throw std::invalid_argument(std::string(option) + " requires a positive integer");
    }
    return value;
}

float parseFloat(const std::string_view text, const std::string_view option)
{
    std::string owned(text);
    std::size_t consumed{};
    float value{};
    try
    {
        value = std::stof(owned, &consumed);
    }
    catch (const std::exception &)
    {
        throw std::invalid_argument(std::string(option) + " requires a finite number");
    }
    if (consumed != owned.size() || !std::isfinite(value))
    {
        throw std::invalid_argument(std::string(option) + " requires a finite number");
    }
    return value;
}

RelaxationMethod parseRelaxation(const std::string_view text)
{
    if (text == "gauss-seidel")
    {
        return RelaxationMethod::GaussSeidel;
    }
    if (text == "jacobi")
    {
        return RelaxationMethod::Jacobi;
    }
    throw std::invalid_argument("--relaxation must be 'gauss-seidel' or 'jacobi'");
}

void validateConfig(const AppConfig &config)
{
    if (config.width > 16'384 || config.height > 16'384)
    {
        throw std::invalid_argument("grid dimensions cannot exceed 16384 cells per axis");
    }
    static_cast<void>(FluidGrid(config.width, config.height));
    ValidateSolverParameters(config.solver);
    if (!std::isfinite(config.force) || config.force < 0.0F)
    {
        throw std::invalid_argument("force must be finite and non-negative");
    }
    if (!std::isfinite(config.sourceDensity) || config.sourceDensity < 0.0F)
    {
        throw std::invalid_argument("source density must be finite and non-negative");
    }
    if (!std::isfinite(config.updatesPerSecond) || config.updatesPerSecond <= 0.0F)
    {
        throw std::invalid_argument("updates per second must be finite and positive");
    }
    if (config.steps == 0 || config.repeats == 0)
    {
        throw std::invalid_argument("steps and repeats must be positive");
    }
    if (config.outputPath.empty())
    {
        throw std::invalid_argument("output path cannot be empty");
    }
}

}  // namespace

AppConfig DefaultConfig(const ApplicationKind kind)
{
    AppConfig config;
    if (kind == ApplicationKind::Benchmark)
    {
        config.width = 256;
        config.height = 256;
        config.steps = 40;
        config.warmupSteps = 5;
    }
    return config;
}

AppConfig ParseArguments(const std::span<const std::string_view> arguments,
                         const ApplicationKind kind)
{
    AppConfig config = DefaultConfig(kind);

    for (std::size_t index = 1; index < arguments.size(); ++index)
    {
        const auto option = arguments[index];
        const auto takeValue = [&]() -> std::string_view
        {
            if (index + 1 >= arguments.size())
            {
                throw std::invalid_argument(std::string(option) + " requires a value");
            }
            ++index;
            return arguments[index];
        };

        if (option == "--help" || option == "-h")
        {
            config.showHelp = true;
        }
        else if (option == "--width")
        {
            config.width = parseSize(takeValue(), option);
        }
        else if (option == "--height")
        {
            config.height = parseSize(takeValue(), option);
        }
        else if (option == "--dt")
        {
            config.solver.timeStep = parseFloat(takeValue(), option);
        }
        else if (option == "--diffusion")
        {
            config.solver.diffusion = parseFloat(takeValue(), option);
        }
        else if (option == "--viscosity")
        {
            config.solver.viscosity = parseFloat(takeValue(), option);
        }
        else if (option == "--iterations")
        {
            config.solver.iterations = parseSize(takeValue(), option);
        }
        else if (option == "--relaxation")
        {
            config.solver.relaxation = parseRelaxation(takeValue());
        }
        else if (option == "--force")
        {
            config.force = parseFloat(takeValue(), option);
        }
        else if (option == "--source")
        {
            config.sourceDensity = parseFloat(takeValue(), option);
        }
        else if (option == "--updates-per-second")
        {
            config.updatesPerSecond = parseFloat(takeValue(), option);
        }
        else if (option == "--steps")
        {
            config.steps = parseSize(takeValue(), option);
        }
        else if (option == "--warmup")
        {
            config.warmupSteps = parseSize(takeValue(), option);
        }
        else if (option == "--repeats")
        {
            config.repeats = parseSize(takeValue(), option);
        }
        else if (option == "--output")
        {
            config.outputPath = std::filesystem::path(takeValue());
        }
        else if (option == "--no-vsync")
        {
            config.verticalSync = false;
        }
        else if (option == "--vsync")
        {
            config.verticalSync = true;
        }
        else
        {
            throw std::invalid_argument("unknown option: " + std::string(option));
        }
    }

    validateConfig(config);
    return config;
}

AppConfig ParseArguments(const int argc, char* const argv[], const ApplicationKind kind)
{
    if (argc <= 0 || argv == nullptr)
    {
        throw std::invalid_argument("argument vector is empty");
    }
    std::vector<std::string_view> arguments;
    arguments.reserve(static_cast<std::size_t>(argc));
    for (int index = 0; index < argc; ++index)
    {
        arguments.emplace_back(argv[index]);
    }
    return ParseArguments(arguments, kind);
}

std::string Usage(const std::string_view executable, const ApplicationKind kind)
{
    std::ostringstream output;
    output << "Usage: " << executable << " [options]\n\n"
           << "Grid and solver options:\n"
           << "  --width N               Interior grid width (default: "
           << DefaultConfig(kind).width << ")\n"
           << "  --height N              Interior grid height (default: "
           << DefaultConfig(kind).height << ")\n"
           << "  --dt SECONDS            Fixed simulation time step (default: 0.1)\n"
           << "  --diffusion VALUE       Density diffusion coefficient (default: 0)\n"
           << "  --viscosity VALUE       Velocity viscosity coefficient (default: 0)\n"
           << "  --iterations N          Relaxation iterations (default: 20)\n"
           << "  --relaxation METHOD     gauss-seidel or jacobi (default: gauss-seidel)\n"
           << "  --force VALUE           Velocity injection scale (default: 5)\n"
           << "  --source VALUE          Density injection scale (default: 100)\n";

    if (kind == ApplicationKind::Viewer)
    {
        output
            << "  --updates-per-second N  Simulation updates per wall-clock second (default: 60)\n"
            << "  --no-vsync              Disable vertical synchronization\n";
    }
    else if (kind == ApplicationKind::Headless)
    {
        output << "  --steps N               Scripted simulation steps (default: 120)\n"
               << "  --output PATH           PGM output path (default: out/jsfluid.pgm)\n";
    }
    else
    {
        output << "  --steps N               Timed steps per repeat (default: 40)\n"
               << "  --warmup N              Untimed warm-up steps (default: 5)\n"
               << "  --repeats N             Timing repeats (default: 5)\n";
    }
    output << "  -h, --help              Show this help\n";
    return output.str();
}

}  // namespace jsfluid
