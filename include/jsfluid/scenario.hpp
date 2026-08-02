#pragma once

#include <cstddef>
#include <filesystem>

#include "jsfluid/cpu_solver.hpp"

namespace jsfluid
{

struct ScenarioMetrics
{
    std::size_t width{};
    std::size_t height{};
    std::size_t steps{};
    RelaxationMethod relaxation{RelaxationMethod::GaussSeidel};
    double totalDensity{};
    float maximumDensity{};
    float maximumSpeed{};
    double divergenceL2{};
    bool finite{};
};

[[nodiscard]] ScenarioMetrics RunScriptedScenario(CpuSolver &solver, std::size_t steps,
                                                  float sourceDensity, float force);
void WritePgm(const CpuSolver &solver, const std::filesystem::path &path);
void WriteMetricsJson(const ScenarioMetrics &metrics, const std::filesystem::path &path);
[[nodiscard]] std::filesystem::path MetricsPathFor(const std::filesystem::path &imagePath);

}  // namespace jsfluid
