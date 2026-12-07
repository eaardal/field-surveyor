#pragma once

#include <optional>

namespace FieldSurveyor::Domain
{
    // The grid's size each way. It is fixed: a save numbers its charted tiles by it.
    inline constexpr int GridSize = 6;
    inline constexpr int TileCount = GridSize * GridSize;

    // One cell of the grid over the world map, by column (left to right) and row (top to
    // bottom). Tiles are numbered row by row from the top left, 0 to 35.
    class Tile
    {
    public:
        // Empty off the grid.
        static constexpr std::optional<Tile> At(int column, int row)
        {
            if (column < 0 || column >= GridSize || row < 0 || row >= GridSize)
            {
                return std::nullopt;
            }
            return Tile{column, row};
        }

        // Empty off the grid.
        static constexpr std::optional<Tile> FromIndex(int index)
        {
            if (index < 0 || index >= TileCount)
            {
                return std::nullopt;
            }
            return Tile{index % GridSize, index / GridSize};
        }

        constexpr int Column() const { return ColumnNumber; }
        constexpr int Row() const { return RowNumber; }
        constexpr int Index() const { return RowNumber * GridSize + ColumnNumber; }

        friend constexpr bool operator==(Tile, Tile) = default;

    private:
        constexpr Tile(int column, int row) : ColumnNumber(column), RowNumber(row) {}

        int ColumnNumber = 0;
        int RowNumber = 0;
    };
}
