#pragma once

#include <cstdint>
#include <vector>

#include "ConveyorCore/Layout.h"
#include "ConveyorCore/Simulation.h"
#include "ConveyorCore/Types.h"

namespace ConveyorCore
{
/* An editable grid and the simulation running on it. Every edit rebuilds the network and puts each item back on its tile */
class Factory
{
public:
    explicit Factory(std::int32_t Width = 0, std::int32_t Height = 0);

    /* Starts over from another grid, items and counters are dropped */
    void Load(const Layout& NewLayout);

    /* SegmentOccupied if the tile holds an item and the new tile couldn't keep it */
    Result Place(std::int32_t X, std::int32_t Y, NodeKind Kind, Direction Facing);
    /* SegmentOccupied if the tile holds an item, nothing changes then */
    Result Remove(std::int32_t X, std::int32_t Y);

    /* Stops or restarts the source or sink on a tile */
    Result SetRunning(std::int32_t X, std::int32_t Y, bool bRunning);

    /* Applied to every source, sink or merger. Values below 1 are raised to 1 */
    void SetSourcePeriod(std::int32_t Period);
    void SetSinkPeriod(std::int32_t Period);
    void SetMergerWeights(std::int32_t Weight0, std::int32_t Weight1);
    const BuildSettings& Settings() const { return m_Settings; }

    void SetMode(TickMode Mode) { m_Sim.SetMode(Mode); }
    void Tick();

    const Layout& Grid() const { return m_Layout; }
    const Simulation& Sim() const { return m_Sim; }
    /* Node and cell under each tile, and the tile under each cell. Its network is empty, the simulation owns it */
    const BuiltLayout& Built() const { return m_Built; }

    /* Per cell, the tile its item was on before the last tick, InvalidIndex if it stayed. A view uses it to slide items between two ticks */
    const std::vector<std::int32_t>& CameFrom() const { return m_CameFrom; }

    bool IsOccupied(std::int32_t X, std::int32_t Y) const;

private:
    void Rebuild();

    Layout m_Layout;
    BuildSettings m_Settings;
    BuiltLayout m_Built;
    Simulation m_Sim;
    std::vector<std::int32_t> m_CameFrom;
};
}
