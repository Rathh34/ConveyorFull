#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "ConveyorCore/Network.h"
#include "ConveyorCore/Types.h"

namespace ConveyorCore
{
enum class Direction : std::uint8_t
{
    Right,
    Down,
    Left,
    Up,
};

constexpr Direction Clockwise(Direction Facing)
{
    return static_cast<Direction>((static_cast<int>(Facing) + 1) % 4);
}

constexpr Direction Opposite(Direction Facing)
{
    return static_cast<Direction>((static_cast<int>(Facing) + 2) % 4);
}

/* One tile forward in a direction, Y grows downward */
constexpr std::int32_t StepX(Direction Facing)
{
    return Facing == Direction::Right ? 1 : Facing == Direction::Left ? -1 : 0;
}

constexpr std::int32_t StepY(Direction Facing)
{
    return Facing == Direction::Down ? 1 : Facing == Direction::Up ? -1 : 0;
}

/* One grid square. A segment tile is one belt cell */
struct Tile
{
    bool bPlaced = false;
    NodeKind Kind = NodeKind::Segment;
    /* Where items leave. A splitter also sends to the clockwise side */
    Direction Facing = Direction::Right;
};

/* Shared by every tile of a kind */
struct BuildSettings
{
    std::int32_t SourcePeriod = 1;
    std::int32_t SinkPeriod = 1;
    std::array<std::int32_t, MaxPorts> MergerWeights = {1, 1};
};

/* A layout turned into a network, and where each tile ended up in it */
struct BuiltLayout
{
    Network Net;
    /* Per tile, InvalidIndex when empty */
    std::vector<NodeIndex> TileNode;
    /* Per tile, InvalidIndex for empty tiles and machines */
    std::vector<CellIndex> TileCell;
    /* Per cell, the tile it sits on */
    std::vector<std::int32_t> CellTile;
};

/* Grid of tiles, the editable form of a network */
class Layout
{
public:
    explicit Layout(std::int32_t Width = 0, std::int32_t Height = 0);

    /* Puts a tile, replacing whatever was there. OutOfGrid if X, Y is outside */
    Result Place(std::int32_t X, std::int32_t Y, NodeKind Kind, Direction Facing);
    Result Clear(std::int32_t X, std::int32_t Y);

    /* Each tile feeds the tile it faces if that one has a free input and doesn't face back.
     * Belts in a row become one segment, each other tile one node */
    BuiltLayout Build(const BuildSettings& Settings = {}) const;

    bool Contains(std::int32_t X, std::int32_t Y) const { return X >= 0 && Y >= 0 && X < m_Width && Y < m_Height; }
    std::int32_t TileIndex(std::int32_t X, std::int32_t Y) const { return Y * m_Width + X; }
    const Tile& At(std::int32_t X, std::int32_t Y) const { return m_Tiles[TileIndex(X, Y)]; }
    const std::vector<Tile>& Tiles() const { return m_Tiles; }
    std::int32_t Width() const { return m_Width; }
    std::int32_t Height() const { return m_Height; }

private:
    std::int32_t m_Width = 0;
    std::int32_t m_Height = 0;
    std::vector<Tile> m_Tiles;
};
}
