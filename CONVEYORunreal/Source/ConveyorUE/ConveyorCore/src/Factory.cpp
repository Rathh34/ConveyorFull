#include "ConveyorCore/Factory.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace ConveyorCore
{
Factory::Factory(std::int32_t Width, std::int32_t Height)
    : m_Layout(Width, Height)
{
    Load(m_Layout);
}

void Factory::Load(const Layout& NewLayout)
{
    const TickMode Mode = m_Sim.Mode();
    m_Layout = NewLayout;
    m_Built = m_Layout.Build(m_Settings);
    m_Sim = Simulation(std::move(m_Built.Net));
    m_Sim.SetMode(Mode);
    m_CameFrom.assign(m_Built.CellTile.size(), InvalidIndex);
}

void Factory::Tick()
{
    m_Sim.Tick();

    m_CameFrom.assign(m_Built.CellTile.size(), InvalidIndex);
    for (const Simulation::Move& Current : m_Sim.LastMoves())
    {
        if (Current.bCancelled || Current.To == InvalidIndex)
        {
            continue;
        }
        const std::int32_t Tile = m_Built.CellTile[Current.To];
        if (Current.From != InvalidIndex)
        {
            m_CameFrom[Current.To] = m_Built.CellTile[Current.From];
            continue;
        }

        // A new item comes out of the source that faces its tile
        m_CameFrom[Current.To] = Tile;
        for (const Direction Facing : {Direction::Right, Direction::Down, Direction::Left, Direction::Up})
        {
            const std::int32_t X = Tile % m_Layout.Width() - StepX(Facing);
            const std::int32_t Y = Tile / m_Layout.Width() - StepY(Facing);
            if (m_Layout.Contains(X, Y) && m_Layout.At(X, Y).bPlaced && m_Layout.At(X, Y).Kind == NodeKind::Source && m_Layout.At(X, Y).Facing == Facing)
            {
                m_CameFrom[Current.To] = m_Layout.TileIndex(X, Y);
                break;
            }
        }
    }
}

Result Factory::Place(std::int32_t X, std::int32_t Y, NodeKind Kind, Direction Facing)
{
    if (!m_Layout.Contains(X, Y))
    {
        return Result::OutOfGrid;
    }
    // Machines own no cell, the item on the tile would have nowhere to stay
    if (IsOccupied(X, Y) && (Kind == NodeKind::Source || Kind == NodeKind::Sink))
    {
        return Result::SegmentOccupied;
    }

    m_Layout.Place(X, Y, Kind, Facing);
    Rebuild();
    return Result::Ok;
}

Result Factory::Remove(std::int32_t X, std::int32_t Y)
{
    if (!m_Layout.Contains(X, Y))
    {
        return Result::OutOfGrid;
    }
    if (IsOccupied(X, Y))
    {
        return Result::SegmentOccupied;
    }

    m_Layout.Clear(X, Y);
    Rebuild();
    return Result::Ok;
}

Result Factory::SetRunning(std::int32_t X, std::int32_t Y, bool bRunning)
{
    if (!m_Layout.Contains(X, Y))
    {
        return Result::OutOfGrid;
    }
    return m_Sim.SetRunning(m_Built.TileNode[m_Layout.TileIndex(X, Y)], bRunning);
}

void Factory::SetSourcePeriod(std::int32_t Period)
{
    m_Settings.SourcePeriod = std::max(Period, 1);
    Rebuild();
}

void Factory::SetSinkPeriod(std::int32_t Period)
{
    m_Settings.SinkPeriod = std::max(Period, 1);
    Rebuild();
}

void Factory::SetMergerWeights(std::int32_t Weight0, std::int32_t Weight1)
{
    m_Settings.MergerWeights = {std::max(Weight0, 1), std::max(Weight1, 1)};
    Rebuild();
}

bool Factory::IsOccupied(std::int32_t X, std::int32_t Y) const
{
    if (!m_Layout.Contains(X, Y))
    {
        return false;
    }
    const CellIndex Cell = m_Built.TileCell[m_Layout.TileIndex(X, Y)];
    return Cell != InvalidIndex && m_Sim.Cells()[Cell] != EmptyItem;
}

void Factory::Rebuild()
{
    BuiltLayout NewBuilt = m_Layout.Build(m_Settings);

    // A tile keeps its item and its machine or junction state, whatever node it now belongs to
    std::vector<CellIndex> PreviousCell(NewBuilt.CellTile.size(), InvalidIndex);
    for (std::size_t Cell = 0; Cell < NewBuilt.CellTile.size(); ++Cell)
    {
        PreviousCell[Cell] = m_Built.TileCell[NewBuilt.CellTile[Cell]];
    }
    std::vector<NodeIndex> PreviousNode(NewBuilt.Net.Nodes().size(), InvalidIndex);
    for (std::size_t Tile = 0; Tile < NewBuilt.TileNode.size(); ++Tile)
    {
        if (NewBuilt.TileNode[Tile] != InvalidIndex)
        {
            PreviousNode[NewBuilt.TileNode[Tile]] = m_Built.TileNode[Tile];
        }
    }

    Simulation NewSim(std::move(NewBuilt.Net));
    NewSim.CarryOver(m_Sim, PreviousCell, PreviousNode);
    m_Sim = std::move(NewSim);
    m_Built = std::move(NewBuilt);
    m_CameFrom.assign(m_Built.CellTile.size(), InvalidIndex);
}
}
