#include <doctest/doctest.h>

#include <cstdint>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

TEST_CASE("A stopped lane fills up and the other lane takes the whole flow")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    const Node& LaneA = Rig.Net.Nodes()[Rig.LaneA];
    Simulation Sim(Rig.Net);
    REQUIRE(Sim.SetRunning(Rig.SinkA, false) == Result::Ok);
    Run(Sim, 100);
    CHECK(IsBeltFull(Sim, LaneA));

    // SinkA is stopped, so everything consumed from now on goes through B.
    // A packed belt moves one item every 2 ticks, so B tops out at 50 items per 100 ticks
    const std::uint32_t ConsumedBefore = Sim.Consumed();
    Run(Sim, 100);
    CHECK(IsBeltFull(Sim, LaneA));
    CHECK(Sim.Consumed() - ConsumedBefore >= 45);
}

TEST_CASE("Two stopped lanes jam the line back to the source")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    Simulation Sim(Rig.Net);
    REQUIRE(Sim.SetRunning(Rig.SinkA, false) == Result::Ok);
    REQUIRE(Sim.SetRunning(Rig.SinkB, false) == Result::Ok);
    Run(Sim, 200);

    // Every cell holds an item and the source can't place a new one
    for (const ItemId Item : Sim.Cells())
    {
        CHECK(Item != EmptyItem);
    }
    const std::uint32_t ProducedBefore = Sim.Produced();
    Run(Sim, 50);
    CHECK(Sim.Produced() == ProducedBefore);
    CHECK(Sim.Consumed() == 0);
}

TEST_CASE("Restarting the sinks drains the jam and the flow comes back")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    Simulation Sim(Rig.Net);
    REQUIRE(Sim.SetRunning(Rig.SinkA, false) == Result::Ok);
    REQUIRE(Sim.SetRunning(Rig.SinkB, false) == Result::Ok);
    Run(Sim, 200);
    const std::uint32_t ProducedBefore = Sim.Produced();

    REQUIRE(Sim.SetRunning(Rig.SinkA, true) == Result::Ok);
    REQUIRE(Sim.SetRunning(Rig.SinkB, true) == Result::Ok);
    Run(Sim, 100);
    CHECK(Sim.Produced() > ProducedBefore);
    CHECK(Sim.Consumed() >= 50);
    CHECK_FALSE(IsBeltFull(Sim, Rig.Net.Nodes()[Rig.LaneA]));
}
