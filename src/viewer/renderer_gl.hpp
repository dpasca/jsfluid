#pragma once

#include <cstddef>
#include <vector>

#include "jsfluid/cpu_solver.hpp"

namespace jsfluid::viewer
{

enum class VisualizationMode
{
    FlatDensity,
    SmoothDensity,
    Velocity,
};

class Renderer final
{
public:
    explicit Renderer(const FluidGrid &grid);
    ~Renderer();

    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;
    Renderer(Renderer &&) = delete;
    Renderer &operator=(Renderer &&) = delete;

    void Render(const CpuSolver &solver, VisualizationMode mode, int framebufferWidth,
                int framebufferHeight);

private:
    void renderDensity(const CpuSolver &solver, VisualizationMode mode);
    void renderVelocity(const CpuSolver &solver);
    void checkOpenGlErrors() const;

    FluidGrid mGrid;
    unsigned int mDensityProgram{};
    unsigned int mVelocityProgram{};
    unsigned int mDensityVertexArray{};
    unsigned int mVelocityVertexArray{};
    unsigned int mVelocityBuffer{};
    unsigned int mDensityTexture{};
    int mDensitySamplerLocation{-1};
    int mDensityModeLocation{-1};
    std::size_t mVelocityBufferCapacityBytes{};
    std::vector<float> mVelocityVertices;
};

}  // namespace jsfluid::viewer
