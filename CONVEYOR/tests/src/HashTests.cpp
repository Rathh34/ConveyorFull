#include <doctest/doctest.h>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

TEST_CASE("Two simulations of the same network share their hash on every tick")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    Simulation First(Rig.Net);
    Simulation Second(Rig.Net);

    CHECK(First.StateHash() == Second.StateHash());
    for (int i = 0; i < 100; ++i)
    {
        First.Tick();
        Second.Tick();
        CHECK(First.StateHash() == Second.StateHash());
    }
}

TEST_CASE("The hash follows the items")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    Simulation Sim(Rig.Net);

    const std::uint64_t Before = Sim.StateHash();
    Sim.Tick();
    CHECK(Sim.StateHash() != Before);
}

TEST_CASE("The hash follows machine state")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    Simulation Running(Rig.Net);
    Simulation Stopped(Rig.Net);
    REQUIRE(Stopped.SetRunning(Rig.SinkA, false) == Result::Ok);

    // Same cells and counters, only the running flag differs
    CHECK(Running.StateHash() != Stopped.StateHash());
}

TEST_CASE("The hash follows the tick counter")
{
    const TwoLaneRig Rig = MakeTwoLaneRig();
    Simulation Ahead(Rig.Net);
    Simulation Behind(Rig.Net);
    REQUIRE(Ahead.SetRunning(Rig.Src, false) == Result::Ok);
    REQUIRE(Behind.SetRunning(Rig.Src, false) == Result::Ok);

    // With the source off both stay empty, the tick counter alone tells them apart
    Ahead.Tick();
    CHECK(Ahead.StateHash() != Behind.StateHash());
    Behind.Tick();
    CHECK(Ahead.StateHash() == Behind.StateHash());
}
