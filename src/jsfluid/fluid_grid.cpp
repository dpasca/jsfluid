#include "jsfluid/fluid_grid.hpp"

#include <limits>
#include <stdexcept>

namespace jsfluid
{

FluidGrid::FluidGrid(const std::size_t width, const std::size_t height)
    : mWidth(width), mHeight(height)
{
    if (width < 2 || height < 2)
    {
        throw std::invalid_argument("fluid grid dimensions must both be at least 2");
    }

    constexpr auto maxSize = std::numeric_limits<std::size_t>::max();
    if (width > maxSize - 2 || height > maxSize - 2)
    {
        throw std::length_error("fluid grid dimensions overflow the halo layout");
    }

    mStride = width + 2;
    const auto rows = height + 2;
    if (rows > maxSize / mStride)
    {
        throw std::length_error("fluid grid allocation is too large");
    }
    mCellCount = mStride * rows;
}

std::size_t FluidGrid::Index(const std::size_t x, const std::size_t y) const
{
    if (x > mWidth + 1 || y > mHeight + 1)
    {
        throw std::out_of_range("fluid grid coordinate is outside the grid and its one-cell halo");
    }
    return x + mStride * y;
}

bool FluidGrid::IsInterior(const std::size_t x, const std::size_t y) const noexcept
{
    return x >= 1 && x <= mWidth && y >= 1 && y <= mHeight;
}

}  // namespace jsfluid
