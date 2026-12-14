#include "ConveyorCore/Layout.h"

#include <cstddef>

namespace ConveyorCore
{
namespace
{
struct TileLink
{
    std::int32_t Tile = InvalidIndex;
    PortIndex Port = 0;
};

Direction OutputDirection(const Tile& Current, PortIndex Port)
{
    return Port == 0 ? Current.Facing : Clockwise(Current.Facing);
}

bool FacesToward(const Tile& Current, Direction Wanted)
{
    for (PortIndex Port = 0; Port < OutputCount(Current.Kind); ++Port)
    {
        if (OutputDirection(Current, Port) == Wanted)
        {
            return true;
        }
    }
    return false;
}
}

Layout::Layout(std::int32_t Width, std::int32_t Height)
    : m_Width(Width)
    , m_Height(Height)
    , m_Tiles(static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height))
{
}

Result Layout::Place(std::int32_t X, std::int32_t Y, NodeKind Kind, Direction Facing)
{
    if (!Contains(X, Y))
    {
        return Result::OutOfGrid;
    }
    m_Tiles[TileIndex(X, Y)] = {true, Kind, Facing};
    return Result::Ok;
}

Result Layout::Clear(std::int32_t X, std::int32_t Y)
{
    if (!Contains(X, Y))
    {
        return Result::OutOfGrid;
    }
    m_Tiles[TileIndex(X, Y)] = {};
    return Result::Ok;
}

BuiltLayout Layout::Build(const BuildSettings& Settings) const
{
    const std::int32_t TileCount = m_Width * m_Height;
    std::vector<std::array<TileLink, MaxPorts>> Outputs(TileCount);
    std::vector<std::array<TileLink, MaxPorts>> Inputs(TileCount);
    std::vector<PortIndex> InputsUsed(TileCount, 0);

    // Tiles are read row by row, so the first tile to reach a merger gets its input 0
    for (std::int32_t Y = 0; Y < m_Height; ++Y)
    {
        for (std::int32_t X = 0; X < m_Width; ++X)
        {
            const std::int32_t From = TileIndex(X, Y);
            const Tile& Current = m_Tiles[From];
            if (!Current.bPlaced)
            {
                continue;
            }
            for (PortIndex Port = 0; Port < OutputCount(Current.Kind); ++Port)
            {
                const Direction Facing = OutputDirection(Current, Port);
                const std::int32_t NextX = X + StepX(Facing);
                const std::int32_t NextY = Y + StepY(Facing);
                if (!Contains(NextX, NextY))
                {
                    continue;
                }
                const std::int32_t To = TileIndex(NextX, NextY);
                const Tile& Next = m_Tiles[To];
                // Two tiles facing each other stay unlinked
                if (!Next.bPlaced || InputsUsed[To] >= InputCount(Next.Kind) || FacesToward(Next, Opposite(Facing)))
                {
                    continue;
                }
                const PortIndex InPort = InputsUsed[To]++;
                Outputs[From][Port] = {To, InPort};
                Inputs[To][InPort] = {From, Port};
            }
        }
    }

    BuiltLayout Built;
    Built.TileNode.assign(TileCount, InvalidIndex);
    Built.TileCell.assign(TileCount, InvalidIndex);

    const auto IsBelt = [this](std::int32_t Index) { return Index != InvalidIndex && m_Tiles[Index].bPlaced && m_Tiles[Index].Kind == NodeKind::Segment; };

    // Follows the belts from Head until they end, or come back to it on a loop
    const auto AddChain = [&](std::int32_t Head)
    {
        std::vector<std::int32_t> Chain;
        std::int32_t Current = Head;
        while (true)
        {
            Chain.push_back(Current);
            const std::int32_t Next = Outputs[Current][0].Tile;
            if (!IsBelt(Next) || Next == Head)
            {
                break;
            }
            Current = Next;
        }

        const NodeIndex Segment = Built.Net.AddSegment(static_cast<std::int32_t>(Chain.size()));
        const CellIndex FirstCell = Built.Net.Nodes()[Segment].FirstCell;
        for (std::size_t Offset = 0; Offset < Chain.size(); ++Offset)
        {
            Built.TileNode[Chain[Offset]] = Segment;
            Built.TileCell[Chain[Offset]] = FirstCell + static_cast<CellIndex>(Offset);
        }
    };

    for (std::int32_t Index = 0; Index < TileCount; ++Index)
    {
        const Tile& Current = m_Tiles[Index];
        if (!Current.bPlaced)
        {
            continue;
        }
        if (Current.Kind == NodeKind::Segment)
        {
            // A belt fed by another belt belongs to that one's segment
            if (!IsBelt(Inputs[Index][0].Tile))
            {
                AddChain(Index);
            }
            continue;
        }

        NodeIndex Added = InvalidIndex;
        switch (Current.Kind)
        {
        case NodeKind::Source: Added = Built.Net.AddSource(Settings.SourcePeriod); break;
        case NodeKind::Sink: Added = Built.Net.AddSink(Settings.SinkPeriod); break;
        case NodeKind::Splitter: Added = Built.Net.AddSplitter(); break;
        default: Added = Built.Net.AddMerger(Settings.MergerWeights[0], Settings.MergerWeights[1]); break;
        }
        Built.TileNode[Index] = Added;
        if (Added != InvalidIndex && Built.Net.Nodes()[Added].CellCount > 0)
        {
            Built.TileCell[Index] = Built.Net.Nodes()[Added].FirstCell;
        }
    }

    // Belts still without a node form closed loops, any tile of the loop can start it
    for (std::int32_t Index = 0; Index < TileCount; ++Index)
    {
        if (IsBelt(Index) && Built.TileNode[Index] == InvalidIndex)
        {
            AddChain(Index);
        }
    }

    for (std::int32_t From = 0; From < TileCount; ++From)
    {
        for (PortIndex Port = 0; Port < MaxPorts; ++Port)
        {
            const TileLink& Link = Outputs[From][Port];
            if (Link.Tile == InvalidIndex || Built.TileNode[From] == InvalidIndex || Built.TileNode[Link.Tile] == InvalidIndex)
            {
                continue;
            }
            // Two cells in a row of the same segment need no link
            if (Built.TileNode[From] == Built.TileNode[Link.Tile] && Built.TileCell[Link.Tile] == Built.TileCell[From] + 1)
            {
                continue;
            }
            Built.Net.Link(Built.TileNode[From], Port, Built.TileNode[Link.Tile], Link.Port);
        }
    }

    Built.CellTile.assign(static_cast<std::size_t>(Built.Net.CellCount()), InvalidIndex);
    for (std::int32_t Index = 0; Index < TileCount; ++Index)
    {
        if (Built.TileCell[Index] != InvalidIndex)
        {
            Built.CellTile[Built.TileCell[Index]] = Index;
        }
    }
    return Built;
}
}
