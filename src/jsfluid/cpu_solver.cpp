#include "jsfluid/cpu_solver.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace jsfluid
{
namespace
{

void requireFieldSize(const FluidGrid &grid, const std::span<const float> field,
                      const std::string_view name)
{
    if (field.size() != grid.CellCount())
    {
        throw std::invalid_argument(std::string(name) + " does not match the fluid grid layout");
    }
}

void requireFieldSize(const FluidGrid &grid, const std::span<float> field,
                      const std::string_view name)
{
    requireFieldSize(grid, std::span<const float>(field), name);
}

void linearSolve(const FluidGrid &grid, const BoundaryType type, const std::span<float> output,
                 const std::span<const float> source, const float horizontalWeight,
                 const float verticalWeight, const float denominator, const RelaxationMethod method,
                 const std::size_t iterations, const std::span<float> scratch)
{
    requireFieldSize(grid, output, "linear-solve output");
    requireFieldSize(grid, source, "linear-solve source");
    requireFieldSize(grid, scratch, "linear-solve scratch");
    if (iterations == 0)
    {
        throw std::invalid_argument("linear-solve iteration count must be positive");
    }
    if (!std::isfinite(denominator) || denominator <= 0.0F)
    {
        throw std::invalid_argument("linear-solve denominator must be finite and positive");
    }

    const float inverseDenominator = 1.0F / denominator;
    for (std::size_t iteration = 0; iteration < iterations; ++iteration)
    {
        auto destination = output;
        std::span<const float> previous = output;
        if (method == RelaxationMethod::Jacobi)
        {
            destination = scratch;
        }

        for (std::size_t y = 1; y <= grid.Height(); ++y)
        {
            for (std::size_t x = 1; x <= grid.Width(); ++x)
            {
                const auto center = grid.Index(x, y);
                destination[center] =
                    (source[center] +
                     horizontalWeight *
                         (previous[grid.Index(x - 1, y)] + previous[grid.Index(x + 1, y)]) +
                     verticalWeight *
                         (previous[grid.Index(x, y - 1)] + previous[grid.Index(x, y + 1)])) *
                    inverseDenominator;
            }
        }

        numerics::SetBoundary(grid, type, destination);
        if (method == RelaxationMethod::Jacobi)
        {
            std::copy(destination.begin(), destination.end(), output.begin());
        }
    }
}

void requireFinite(const float value, const std::string_view name)
{
    if (!std::isfinite(value))
    {
        throw std::invalid_argument(std::string(name) + " must be finite");
    }
}

}  // namespace

std::string_view ToString(const RelaxationMethod method) noexcept
{
    switch (method)
    {
        case RelaxationMethod::GaussSeidel:
            return "gauss-seidel";
        case RelaxationMethod::Jacobi:
            return "jacobi";
    }
    return "unknown";
}

void ValidateSolverParameters(const SolverParameters &parameters)
{
    requireFinite(parameters.timeStep, "time step");
    requireFinite(parameters.diffusion, "diffusion coefficient");
    requireFinite(parameters.viscosity, "viscosity coefficient");
    if (parameters.timeStep <= 0.0F)
    {
        throw std::invalid_argument("time step must be positive");
    }
    if (parameters.diffusion < 0.0F || parameters.viscosity < 0.0F)
    {
        throw std::invalid_argument("diffusion and viscosity coefficients cannot be negative");
    }
    if (parameters.iterations == 0)
    {
        throw std::invalid_argument("relaxation iteration count must be positive");
    }
}

namespace numerics
{

void SetBoundary(const FluidGrid &grid, const BoundaryType type, const std::span<float> field)
{
    requireFieldSize(grid, field, "boundary field");

    const float horizontalSign = type == BoundaryType::HorizontalVelocity ? -1.0F : 1.0F;
    const float verticalSign = type == BoundaryType::VerticalVelocity ? -1.0F : 1.0F;

    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        field[grid.Index(0, y)] = horizontalSign * field[grid.Index(1, y)];
        field[grid.Index(grid.Width() + 1, y)] =
            horizontalSign * field[grid.Index(grid.Width(), y)];
    }
    for (std::size_t x = 1; x <= grid.Width(); ++x)
    {
        field[grid.Index(x, 0)] = verticalSign * field[grid.Index(x, 1)];
        field[grid.Index(x, grid.Height() + 1)] =
            verticalSign * field[grid.Index(x, grid.Height())];
    }

    field[grid.Index(0, 0)] = 0.5F * (field[grid.Index(1, 0)] + field[grid.Index(0, 1)]);
    field[grid.Index(0, grid.Height() + 1)] =
        0.5F * (field[grid.Index(1, grid.Height() + 1)] + field[grid.Index(0, grid.Height())]);
    field[grid.Index(grid.Width() + 1, 0)] =
        0.5F * (field[grid.Index(grid.Width(), 0)] + field[grid.Index(grid.Width() + 1, 1)]);
    field[grid.Index(grid.Width() + 1, grid.Height() + 1)] =
        0.5F * (field[grid.Index(grid.Width(), grid.Height() + 1)] +
                field[grid.Index(grid.Width() + 1, grid.Height())]);
}

void Diffuse(const FluidGrid &grid, const BoundaryType type, const std::span<float> output,
             const std::span<const float> source, const float coefficient, const float timeStep,
             const RelaxationMethod method, const std::size_t iterations,
             const std::span<float> relaxationScratch)
{
    requireFieldSize(grid, output, "diffusion output");
    requireFieldSize(grid, source, "diffusion source");
    requireFieldSize(grid, relaxationScratch, "diffusion scratch");
    requireFinite(coefficient, "diffusion coefficient");
    requireFinite(timeStep, "diffusion time step");
    if (coefficient < 0.0F || timeStep <= 0.0F)
    {
        throw std::invalid_argument(
            "diffusion coefficient must be non-negative and its time step must be positive");
    }
    if (output.data() == source.data())
    {
        throw std::invalid_argument("diffusion output and source fields must be distinct");
    }

    std::copy(source.begin(), source.end(), output.begin());
    if (coefficient == 0.0F)
    {
        SetBoundary(grid, type, output);
        return;
    }

    const float width = static_cast<float>(grid.Width());
    const float height = static_cast<float>(grid.Height());
    const float horizontalWeight = timeStep * coefficient * width * width;
    const float verticalWeight = timeStep * coefficient * height * height;
    const float denominator = 1.0F + 2.0F * (horizontalWeight + verticalWeight);
    linearSolve(grid, type, output, source, horizontalWeight, verticalWeight, denominator, method,
                iterations, relaxationScratch);
}

void Advect(const FluidGrid &grid, const BoundaryType type, const std::span<float> output,
            const std::span<const float> source, const std::span<const float> velocityX,
            const std::span<const float> velocityY, const float timeStep)
{
    requireFieldSize(grid, output, "advection output");
    requireFieldSize(grid, source, "advection source");
    requireFieldSize(grid, velocityX, "horizontal velocity");
    requireFieldSize(grid, velocityY, "vertical velocity");
    requireFinite(timeStep, "advection time step");
    if (timeStep <= 0.0F)
    {
        throw std::invalid_argument("advection time step must be positive");
    }
    if (output.data() == source.data())
    {
        throw std::invalid_argument("advection output and source fields must be distinct");
    }

    const float timeScaleX = timeStep * static_cast<float>(grid.Width());
    const float timeScaleY = timeStep * static_cast<float>(grid.Height());
    const float maximumX = static_cast<float>(grid.Width()) + 0.5F;
    const float maximumY = static_cast<float>(grid.Height()) + 0.5F;

    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            const auto center = grid.Index(x, y);
            const float sampleX =
                std::clamp(static_cast<float>(x) - timeScaleX * velocityX[center], 0.5F, maximumX);
            const float sampleY =
                std::clamp(static_cast<float>(y) - timeScaleY * velocityY[center], 0.5F, maximumY);

            const auto x0 = static_cast<std::size_t>(std::floor(sampleX));
            const auto x1 = x0 + 1;
            const auto y0 = static_cast<std::size_t>(std::floor(sampleY));
            const auto y1 = y0 + 1;
            const float rightWeight = sampleX - static_cast<float>(x0);
            const float leftWeight = 1.0F - rightWeight;
            const float topWeight = sampleY - static_cast<float>(y0);
            const float bottomWeight = 1.0F - topWeight;

            output[center] = leftWeight * (bottomWeight * source[grid.Index(x0, y0)] +
                                           topWeight * source[grid.Index(x0, y1)]) +
                             rightWeight * (bottomWeight * source[grid.Index(x1, y0)] +
                                            topWeight * source[grid.Index(x1, y1)]);
        }
    }
    SetBoundary(grid, type, output);
}

void Project(const FluidGrid &grid, const std::span<float> velocityX,
             const std::span<float> velocityY, const std::span<float> pressure,
             const std::span<float> divergence, const std::span<float> relaxationScratch,
             const RelaxationMethod method, const std::size_t iterations)
{
    requireFieldSize(grid, velocityX, "projection horizontal velocity");
    requireFieldSize(grid, velocityY, "projection vertical velocity");
    requireFieldSize(grid, pressure, "projection pressure");
    requireFieldSize(grid, divergence, "projection divergence");
    requireFieldSize(grid, relaxationScratch, "projection scratch");

    std::fill(pressure.begin(), pressure.end(), 0.0F);
    std::fill(divergence.begin(), divergence.end(), 0.0F);

    const float width = static_cast<float>(grid.Width());
    const float height = static_cast<float>(grid.Height());
    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            const float horizontalDifference =
                velocityX[grid.Index(x + 1, y)] - velocityX[grid.Index(x - 1, y)];
            const float verticalDifference =
                velocityY[grid.Index(x, y + 1)] - velocityY[grid.Index(x, y - 1)];
            divergence[grid.Index(x, y)] =
                -0.5F * (width * horizontalDifference + height * verticalDifference);
        }
    }
    SetBoundary(grid, BoundaryType::Scalar, divergence);
    SetBoundary(grid, BoundaryType::Scalar, pressure);

    const float horizontalWeight = width * width;
    const float verticalWeight = height * height;
    const float denominator = 2.0F * (horizontalWeight + verticalWeight);
    linearSolve(grid, BoundaryType::Scalar, pressure, divergence, horizontalWeight, verticalWeight,
                denominator, method, iterations, relaxationScratch);

    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            const auto center = grid.Index(x, y);
            velocityX[center] -=
                0.5F * width * (pressure[grid.Index(x + 1, y)] - pressure[grid.Index(x - 1, y)]);
            velocityY[center] -=
                0.5F * height * (pressure[grid.Index(x, y + 1)] - pressure[grid.Index(x, y - 1)]);
        }
    }
    SetBoundary(grid, BoundaryType::HorizontalVelocity, velocityX);
    SetBoundary(grid, BoundaryType::VerticalVelocity, velocityY);
}

double DivergenceL2(const FluidGrid &grid, const std::span<const float> velocityX,
                    const std::span<const float> velocityY)
{
    requireFieldSize(grid, velocityX, "divergence horizontal velocity");
    requireFieldSize(grid, velocityY, "divergence vertical velocity");

    const double width = static_cast<double>(grid.Width());
    const double height = static_cast<double>(grid.Height());
    double squaredSum = 0.0;
    for (std::size_t y = 1; y <= grid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= grid.Width(); ++x)
        {
            const double horizontalDifference = static_cast<double>(
                velocityX[grid.Index(x + 1, y)] - velocityX[grid.Index(x - 1, y)]);
            const double verticalDifference = static_cast<double>(velocityY[grid.Index(x, y + 1)] -
                                                                  velocityY[grid.Index(x, y - 1)]);
            const double divergence =
                0.5 * (width * horizontalDifference + height * verticalDifference);
            squaredSum += divergence * divergence;
        }
    }
    const double sampleCount = static_cast<double>(grid.Width() * grid.Height());
    return std::sqrt(squaredSum / sampleCount);
}

}  // namespace numerics

CpuSolver::CpuSolver(const std::size_t width, const std::size_t height, SolverParameters parameters)
    : mGrid(width, height),
      mParameters(parameters),
      mDensity(mGrid.CellCount(), 0.0F),
      mVelocityX(mGrid.CellCount(), 0.0F),
      mVelocityY(mGrid.CellCount(), 0.0F),
      mDensityScratch(mGrid.CellCount(), 0.0F),
      mVelocityXScratch(mGrid.CellCount(), 0.0F),
      mVelocityYScratch(mGrid.CellCount(), 0.0F),
      mPressure(mGrid.CellCount(), 0.0F),
      mDivergence(mGrid.CellCount(), 0.0F),
      mRelaxationScratch(mGrid.CellCount(), 0.0F)
{
    ValidateSolverParameters(mParameters);
}

void CpuSolver::SetParameters(SolverParameters parameters)
{
    ValidateSolverParameters(parameters);
    mParameters = parameters;
}

void CpuSolver::Clear() noexcept
{
    const auto clearField = [](std::vector<float> &field)
    {
        std::fill(field.begin(), field.end(), 0.0F);
    };
    clearField(mDensity);
    clearField(mVelocityX);
    clearField(mVelocityY);
    clearField(mDensityScratch);
    clearField(mVelocityXScratch);
    clearField(mVelocityYScratch);
    clearField(mPressure);
    clearField(mDivergence);
    clearField(mRelaxationScratch);
}

std::size_t CpuSolver::checkedInteriorIndex(const std::size_t x, const std::size_t y) const
{
    if (!mGrid.IsInterior(x, y))
    {
        throw std::out_of_range("solver coordinate must address an interior cell");
    }
    return mGrid.Index(x, y);
}

void CpuSolver::AddDensity(const std::size_t x, const std::size_t y, const float amount)
{
    requireFinite(amount, "density amount");
    mDensity[checkedInteriorIndex(x, y)] += amount;
}

void CpuSolver::AddVelocity(const std::size_t x, const std::size_t y, const float horizontal,
                            const float vertical)
{
    requireFinite(horizontal, "horizontal velocity amount");
    requireFinite(vertical, "vertical velocity amount");
    const auto index = checkedInteriorIndex(x, y);
    mVelocityX[index] += horizontal;
    mVelocityY[index] += vertical;
}

void CpuSolver::SetDensity(const std::size_t x, const std::size_t y, const float value)
{
    requireFinite(value, "density value");
    mDensity[checkedInteriorIndex(x, y)] = value;
}

void CpuSolver::SetVelocity(const std::size_t x, const std::size_t y, const float horizontal,
                            const float vertical)
{
    requireFinite(horizontal, "horizontal velocity value");
    requireFinite(vertical, "vertical velocity value");
    const auto index = checkedInteriorIndex(x, y);
    mVelocityX[index] = horizontal;
    mVelocityY[index] = vertical;
}

float CpuSolver::DensityAt(const std::size_t x, const std::size_t y) const
{
    return mDensity[mGrid.Index(x, y)];
}

float CpuSolver::VelocityXAt(const std::size_t x, const std::size_t y) const
{
    return mVelocityX[mGrid.Index(x, y)];
}

float CpuSolver::VelocityYAt(const std::size_t x, const std::size_t y) const
{
    return mVelocityY[mGrid.Index(x, y)];
}

void CpuSolver::Step()
{
    StepVelocity();
    StepDensity();
}

void CpuSolver::StepVelocity()
{
    numerics::Diffuse(mGrid, BoundaryType::HorizontalVelocity, mVelocityXScratch, mVelocityX,
                      mParameters.viscosity, mParameters.timeStep, mParameters.relaxation,
                      mParameters.iterations, mRelaxationScratch);
    numerics::Diffuse(mGrid, BoundaryType::VerticalVelocity, mVelocityYScratch, mVelocityY,
                      mParameters.viscosity, mParameters.timeStep, mParameters.relaxation,
                      mParameters.iterations, mRelaxationScratch);
    numerics::Project(mGrid, mVelocityXScratch, mVelocityYScratch, mPressure, mDivergence,
                      mRelaxationScratch, mParameters.relaxation, mParameters.iterations);
    numerics::Advect(mGrid, BoundaryType::HorizontalVelocity, mVelocityX, mVelocityXScratch,
                     mVelocityXScratch, mVelocityYScratch, mParameters.timeStep);
    numerics::Advect(mGrid, BoundaryType::VerticalVelocity, mVelocityY, mVelocityYScratch,
                     mVelocityXScratch, mVelocityYScratch, mParameters.timeStep);
    ProjectVelocity();
}

void CpuSolver::StepDensity()
{
    numerics::Diffuse(mGrid, BoundaryType::Scalar, mDensityScratch, mDensity, mParameters.diffusion,
                      mParameters.timeStep, mParameters.relaxation, mParameters.iterations,
                      mRelaxationScratch);
    numerics::Advect(mGrid, BoundaryType::Scalar, mDensity, mDensityScratch, mVelocityX, mVelocityY,
                     mParameters.timeStep);
}

void CpuSolver::ProjectVelocity()
{
    numerics::Project(mGrid, mVelocityX, mVelocityY, mPressure, mDivergence, mRelaxationScratch,
                      mParameters.relaxation, mParameters.iterations);
}

double CpuSolver::DivergenceL2() const
{
    return numerics::DivergenceL2(mGrid, mVelocityX, mVelocityY);
}

double CpuSolver::TotalDensity() const noexcept
{
    double total = 0.0;
    for (std::size_t y = 1; y <= mGrid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= mGrid.Width(); ++x)
        {
            total += static_cast<double>(mDensity[x + mGrid.Stride() * y]);
        }
    }
    return total;
}

float CpuSolver::MaximumDensity() const noexcept
{
    float maximum = 0.0F;
    for (std::size_t y = 1; y <= mGrid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= mGrid.Width(); ++x)
        {
            maximum = std::max(maximum, mDensity[x + mGrid.Stride() * y]);
        }
    }
    return maximum;
}

float CpuSolver::MaximumSpeed() const noexcept
{
    float maximumSquared = 0.0F;
    for (std::size_t y = 1; y <= mGrid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= mGrid.Width(); ++x)
        {
            const auto index = x + mGrid.Stride() * y;
            maximumSquared = std::max(maximumSquared, mVelocityX[index] * mVelocityX[index] +
                                                          mVelocityY[index] * mVelocityY[index]);
        }
    }
    return std::sqrt(maximumSquared);
}

bool CpuSolver::AllFinite() const noexcept
{
    const auto finiteField = [](const std::vector<float> &field)
    {
        return std::all_of(field.begin(), field.end(),
                           [](const float value)
                           {
                               return std::isfinite(value);
                           });
    };
    return finiteField(mDensity) && finiteField(mVelocityX) && finiteField(mVelocityY);
}

}  // namespace jsfluid
