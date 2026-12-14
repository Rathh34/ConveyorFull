#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* Two sources, each through one cell into a weighted merger, then one cell and a sink */
struct WeightedRig
{
    Network Net;
    NodeIndex Merge = InvalidIndex;
};

WeightedRig MakeTwoSourcesIntoWeightedMerger(std::int32_t Weight0, std::int32_t Weight1, std::int32_t PeriodB = 1)
{
    WeightedRig Rig;
    Network& Net = Rig.Net;
    const NodeIndex A = Net.AddSegment(1);
    const NodeIndex B = Net.AddSegment(1);
    Rig.Merge = Net.AddMerger(Weight0, Weight1);
    const NodeIndex Out = Net.AddSegment(1);
    REQUIRE(Net.Link(Net.AddSource(), 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(Net.AddSource(PeriodB), 0, B, 0) == Result::Ok);
    REQUIRE(Net.Link(A, 0, Rig.Merge, 0) == Result::Ok);
    REQUIRE(Net.Link(B, 0, Rig.Merge, 1) == Result::Ok);
    REQUIRE(Net.Link(Rig.Merge, 0, Out, 0) == Result::Ok);
    REQUIRE(Net.Link(Out, 0, Net.AddSink(), 0) == Result::Ok);
    return Rig;
}
}

TEST_CASE("Merger weights must be at least 1")
{
    Network Net;
    CHECK(Net.AddMerger(0, 1) == InvalidIndex);
    CHECK(Net.AddMerger(1, -2) == InvalidIndex);
    CHECK(Net.Nodes().empty());
}

TEST_CASE("A weighted merger shares its output by weight when both inputs wait")
{
    const WeightedRig Rig = MakeTwoSourcesIntoWeightedMerger(3, 1);
    Simulation Sim(Rig.Net);
    Run(Sim, 1000);

    const int Taken0 = static_cast<int>(Sim.MergerTaken(Rig.Merge, 0));
    const int Taken1 = static_cast<int>(Sim.MergerTaken(Rig.Merge, 1));
    CHECK(Taken0 + Taken1 >= 400);
    CHECK(std::abs(Taken0 - 3 * Taken1) <= 3);
}

TEST_CASE("Equal weights behave like plain round-robin")
{
    const WeightedRig Rig = MakeTwoSourcesIntoWeightedMerger(1, 1);
    Simulation Sim(Rig.Net);
    Run(Sim, 1000);

    const int Taken0 = static_cast<int>(Sim.MergerTaken(Rig.Merge, 0));
    const int Taken1 = static_cast<int>(Sim.MergerTaken(Rig.Merge, 1));
    CHECK(std::abs(Taken0 - Taken1) <= 1);
}

TEST_CASE("A heavy input never starves the light one")
{
    // Input 1 asks for less than its sixth of the output, so every one of its items must get through
    const WeightedRig Rig = MakeTwoSourcesIntoWeightedMerger(5, 1, 16);
    Simulation Sim(Rig.Net);
    Run(Sim, 1000);
    // Its source fires on ticks 0, 16, 32... so 63 times, the last item may still be on its way
    CHECK(Sim.MergerTaken(Rig.Merge, 1) >= 62);
    CHECK(Sim.MergerTaken(Rig.Merge, 1) <= 63);
}
