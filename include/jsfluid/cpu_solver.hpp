#pragma once

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "jsfluid/fluid_grid.hpp"

namespace jsfluid
{

enum class BoundaryType
{
    Scalar,
    HorizontalVelocity,
    VerticalVelocity,
};

enum class RelaxationMethod
{
    GaussSeidel,
    Jacobi,
};

[[nodiscard]] std::string_view ToString(RelaxationMethod method) noexcept;

struct SolverParameters
{
    float timeStep{0.1F};
    float diffusion{0.0F};
    float viscosity{0.0F};
    std::size_t iterations{20};
    RelaxationMethod relaxation{RelaxationMethod::GaussSeidel};
};

void ValidateSolverParameters(const SolverParameters &parameters);

namespace numerics
{

void SetBoundary(const FluidGrid &grid, BoundaryType type, std::span<float> field);

void Diffuse(const FluidGrid &grid, BoundaryType type, std::span<float> output,
             std::span<const float> source, float coefficient, float timeStep,
             RelaxationMethod method, std::size_t iterations, std::span<float> relaxationScratch);

void Advect(const FluidGrid &grid, BoundaryType type, std::span<float> output,
            std::span<const float> source, std::span<const float> velocityX,
            std::span<const float> velocityY, float timeStep);

void Project(const FluidGrid &grid, std::span<float> velocityX, std::span<float> velocityY,
             std::span<float> pressure, std::span<float> divergence,
             std::span<float> relaxationScratch, RelaxationMethod method, std::size_t iterations);

[[nodiscard]] double DivergenceL2(const FluidGrid &grid, std::span<const float> velocityX,
                                  std::span<const float> velocityY);

}  // namespace numerics

class CpuSolver final
{
public:
    CpuSolver(std::size_t width, std::size_t height, SolverParameters parameters = {});

    [[nodiscard]] const FluidGrid &Grid() const noexcept
    {
        return mGrid;
    }
    [[nodiscard]] const SolverParameters &Parameters() const noexcept
    {
        return mParameters;
    }
    void SetParameters(SolverParameters parameters);

    void Clear() noexcept;
    void AddDensity(std::size_t x, std::size_t y, float amount);
    void AddVelocity(std::size_t x, std::size_t y, float horizontal, float vertical);
    void SetDensity(std::size_t x, std::size_t y, float value);
    void SetVelocity(std::size_t x, std::size_t y, float horizontal, float vertical);

    [[nodiscard]] float DensityAt(std::size_t x, std::size_t y) const;
    [[nodiscard]] float VelocityXAt(std::size_t x, std::size_t y) const;
    [[nodiscard]] float VelocityYAt(std::size_t x, std::size_t y) const;

    [[nodiscard]] std::span<const float> Density() const noexcept
    {
        return mDensity;
    }
    [[nodiscard]] std::span<const float> VelocityX() const noexcept
    {
        return mVelocityX;
    }
    [[nodiscard]] std::span<const float> VelocityY() const noexcept
    {
        return mVelocityY;
    }

    void Step();
    void StepVelocity();
    void StepDensity();
    void ProjectVelocity();

    [[nodiscard]] double DivergenceL2() const;
    [[nodiscard]] double TotalDensity() const noexcept;
    [[nodiscard]] float MaximumDensity() const noexcept;
    [[nodiscard]] float MaximumSpeed() const noexcept;
    [[nodiscard]] bool AllFinite() const noexcept;

private:
    [[nodiscard]] std::size_t checkedInteriorIndex(std::size_t x, std::size_t y) const;

    FluidGrid mGrid;
    SolverParameters mParameters;
    std::vector<float> mDensity;
    std::vector<float> mVelocityX;
    std::vector<float> mVelocityY;
    std::vector<float> mDensityScratch;
    std::vector<float> mVelocityXScratch;
    std::vector<float> mVelocityYScratch;
    std::vector<float> mPressure;
    std::vector<float> mDivergence;
    std::vector<float> mRelaxationScratch;
};

}  // namespace jsfluid
