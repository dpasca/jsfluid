#pragma once

#include <cstddef>

namespace jsfluid
{

class FluidGrid final
{
public:
    FluidGrid(std::size_t width, std::size_t height);

    [[nodiscard]] std::size_t Width() const noexcept
    {
        return mWidth;
    }
    [[nodiscard]] std::size_t Height() const noexcept
    {
        return mHeight;
    }
    [[nodiscard]] std::size_t Stride() const noexcept
    {
        return mStride;
    }
    [[nodiscard]] std::size_t CellCount() const noexcept
    {
        return mCellCount;
    }

    [[nodiscard]] std::size_t Index(std::size_t x, std::size_t y) const;
    [[nodiscard]] bool IsInterior(std::size_t x, std::size_t y) const noexcept;

private:
    std::size_t mWidth{};
    std::size_t mHeight{};
    std::size_t mStride{};
    std::size_t mCellCount{};
};

}  // namespace jsfluid
