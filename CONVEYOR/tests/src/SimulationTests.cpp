#include <doctest/doctest.h>

#include <map>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* Cell an item reaches by moving one step from Cell, InvalidIndex when that step leaves the belts */
CellIndex CellOneStepAhead(const Network& Net, CellIndex Cell)
{
    for (const Node& Current : Net.Nodes())
    {
        const CellIndex End = Current.FirstCell + Current.CellCount;
        if (Cell < Current.FirstCell || Cell >= End)
        {
            continue;
        }
        if (Cell + 1 < End)
        {
            return Cell + 1;
        }
        const PortRef& Out = Current.Outputs[0];
        if (!Out.IsLinked() || Net.Nodes()[Out.Node].CellCount == 0)
        {
            return InvalidIndex;
        }
        return Net.Nodes()[Out.Node].FirstCell;
    }
    return InvalidIndex;
}

std::map<ItemId, CellIndex> ItemPositions(const Simulation& Sim)
{
    std::map<ItemId, CellIndex> Positions;
    for (CellIndex Cell = 0; Cell < static_cast<CellIndex>(Sim.Cells().size()); ++Cell)
    {
        if (Sim.Cells()[Cell] != EmptyItem)
        {
            Positions[Sim.Cells()[Cell]] = Cell;
        }
    }
    return Positions;
}
}

TEST_CASE("Tick advances the tick counter")
{
    Simulation Sim;
    Run(Sim, 10);
    CHECK(Sim.TickCount() == 10);
}

TEST_CASE("Items flow from source to sink across segments")
{
    // Source -> 2 cells -> 1 cell -> Sink, so the item crosses a segment boundary
    Network Net;
    const NodeIndex Src = Net.AddSource();
    const NodeIndex A = Net.AddSegment(2);
    const NodeIndex B = Net.AddSegment(1);
    const NodeIndex Out = Net.AddSink();
    REQUIRE(Net.Link(Src, 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(A, 0, B, 0) == Result::Ok);
    REQUIRE(Net.Link(B, 0, Out, 0) == Result::Ok);

    Simulation Sim(Net);
    const std::vector<std::vector<ItemId>> Expected = {
        {1, 0, 0},
        {0, 1, 0},
        // Cell 0 was busy at the start of the previous tick, so the source waited one tick
        {2, 0, 1},
        {0, 2, 0},
        {3, 0, 2},
    };
    for (const std::vector<ItemId>& State : Expected)
    {
        Sim.Tick();
        CHECK(Sim.Cells() == State);
    }
    CHECK(Sim.Produced() == 3);
    CHECK(Sim.Consumed() == 1);
}

TEST_CASE("No item moves more than one cell per tick")
{
    // Slow sink so the line both flows and backs up
    Network Net;
    const NodeIndex Src = Net.AddSource();
    const NodeIndex A = Net.AddSegment(4);
    const NodeIndex B = Net.AddSegment(3);
    const NodeIndex C = Net.AddSegment(5);
    const NodeIndex Out = Net.AddSink(3);
    REQUIRE(Net.Link(Src, 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(A, 0, B, 0) == Result::Ok);
    REQUIRE(Net.Link(B, 0, C, 0) == Result::Ok);
    REQUIRE(Net.Link(C, 0, Out, 0) == Result::Ok);

    Simulation Sim(Net);
    for (int i = 0; i < 300; ++i)
    {
        const std::map<ItemId, CellIndex> Before = ItemPositions(Sim);
        Sim.Tick();
        const std::map<ItemId, CellIndex> After = ItemPositions(Sim);

        for (const auto& [Item, Cell] : After)
        {
            const auto Previous = Before.find(Item);
            if (Previous == Before.end())
            {
                // New items only appear in the cell the source feeds
                CHECK(Cell == Net.Nodes()[A].FirstCell);
            }
            else
            {
                CHECK((Cell == Previous->second || Cell == CellOneStepAhead(Net, Previous->second)));
            }
        }

        // Items only disappear into the sink, from the last cell
        for (const auto& [Item, Cell] : Before)
        {
            if (After.count(Item) == 0)
            {
                CHECK(CellOneStepAhead(Net, Cell) == InvalidIndex);
            }
        }
    }
    CHECK(Sim.Consumed() > 0);
}

TEST_CASE("A stopped source produces nothing until restarted")
{
    Network Net;
    const NodeIndex Src = Net.AddSource();
    const NodeIndex Belt = Net.AddSegment(3);
    REQUIRE(Net.Link(Src, 0, Belt, 0) == Result::Ok);
    REQUIRE(Net.Link(Belt, 0, Net.AddSink(), 0) == Result::Ok);

    Simulation Sim(Net);
    REQUIRE(Sim.SetRunning(Src, false) == Result::Ok);
    CHECK_FALSE(Sim.IsRunning(Src));
    Run(Sim, 10);
    CHECK(Sim.Produced() == 0);

    REQUIRE(Sim.SetRunning(Src, true) == Result::Ok);
    Run(Sim, 10);
    CHECK(Sim.Produced() > 0);
}

TEST_CASE("A stopped sink backs the line up until restarted")
{
    Network Net;
    const NodeIndex Src = Net.AddSource();
    const NodeIndex Belt = Net.AddSegment(4);
    const NodeIndex Out = Net.AddSink();
    REQUIRE(Net.Link(Src, 0, Belt, 0) == Result::Ok);
    REQUIRE(Net.Link(Belt, 0, Out, 0) == Result::Ok);

    Simulation Sim(Net);
    REQUIRE(Sim.SetRunning(Out, false) == Result::Ok);
    Run(Sim, 30);
    // Belt full and the source blocked behind it
    CHECK(Sim.Consumed() == 0);
    CHECK(Sim.Produced() == 4);

    REQUIRE(Sim.SetRunning(Out, true) == Result::Ok);
    Run(Sim, 10);
    CHECK(Sim.Consumed() > 0);
}

TEST_CASE("Only machines can be stopped")
{
    Network Net;
    const NodeIndex Belt = Net.AddSegment(2);

    Simulation Sim(Net);
    CHECK(Sim.SetRunning(Belt, false) == Result::InvalidNode);
    CHECK(Sim.SetRunning(42, false) == Result::InvalidNode);
}
