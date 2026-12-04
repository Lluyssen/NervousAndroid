#include "Board.h"
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace ng
{

    namespace
    {
        std::size_t checkedCellCount(int width, int height)
        {
            if (width < kMinGridDimension || width > kMaxGridDimension || height < kMinGridDimension || height > kMaxGridDimension)
                throw std::invalid_argument("La grille doit faire entre 15x15 et 100x100.");

            const std::size_t w = static_cast<std::size_t>(width);
            const std::size_t h = static_cast<std::size_t>(height);
            if (h > std::numeric_limits<std::size_t>::max() / w)
                throw std::length_error("Dimensions de grille trop grandes.");
            return w * h;
        }

    } // namespace

    Board::Board(int width, int height) : w_(width), h_(height), cells_(checkedCellCount(width, height), Cell::Empty) {}

    bool Board::isSquareOf(int x, int y, Player p) const
    {
        return get(x, y) == squareOf(p);
    }

    bool Board::isBaseOf(int x, int y, Player p) const
    {
        return get(x, y) == baseOf(p);
    }

    bool Board::isOwnedBy(int x, int y, Player p) const
    {
        return isSquareOf(x, y, p) || isBaseOf(x, y, p);
    }

} // namespace ng