#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "jsfluid/cpu_solver.hpp"

namespace jsfluid
{

enum class ApplicationKind
{
    Viewer,
    Headless,
    Benchmark,
};

struct AppConfig
{
    std::size_t width{64};
    std::size_t height{64};
    SolverParameters solver{};
    float force{5.0F};
    float sourceDensity{100.0F};
    float updatesPerSecond{60.0F};
    std::size_t steps{120};
    std::size_t warmupSteps{10};
    std::size_t repeats{5};
    std::filesystem::path outputPath{"out/jsfluid.pgm"};
    bool verticalSync{true};
    bool showHelp{false};
};

[[nodiscard]] AppConfig DefaultConfig(ApplicationKind kind);
[[nodiscard]] AppConfig ParseArguments(std::span<const std::string_view> arguments,
                                       ApplicationKind kind);
[[nodiscard]] AppConfig ParseArguments(int argc, char* const argv[], ApplicationKind kind);
[[nodiscard]] std::string Usage(std::string_view executable, ApplicationKind kind);

}  // namespace jsfluid
