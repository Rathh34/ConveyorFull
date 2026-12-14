#include <doctest/doctest.h>

#include <vector>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* One lane blocked, then both, then the flow comes back */
std::vector<Action> MakeJamAndRecoverScript(const TwoLaneRig& Rig)
{
    return {
        {20, ActionKind::StopMachine, Rig.SinkA},
        {60, ActionKind::StopMachine, Rig.SinkB},
        {120, ActionKind::StartMachine, Rig.SinkA},
        {150, ActionKind::StartMachine, Rig.SinkB},
        {200, ActionKind::StopMachine, Rig.Src},
        {220, ActionKind::StartMachine, Rig.Src},
    };
}

std::uint64_t HashAfter(int Ticks, const TwoLaneRig& Rig, std::vector<Action> Script)
{
    Simulation Sim(Rig.Net);
    Sim.SetScript(std::move(Script));
    Run(Sim, Ticks);
    return Sim.StateHash();
}
}

TEST_CASE("Same network and same script give the same state on every tick")
{
    const TwoLaneRig Rig = MakeTwoLaneRig(2);
    Simulation First(Rig.Net);
    Simulation Second(Rig.Net);
    First.SetScript(MakeJamAndRecoverScript(Rig));
    Second.SetScript(MakeJamAndRecoverScript(Rig));

    for (int i = 0; i < 400; ++i)
    {
        First.Tick();
        Second.Tick();
        REQUIRE(First.StateHash() == Second.StateHash());
    }
    CHECK(First.Cells() == Second.Cells());
    CHECK(First.Produced() == Second.Produced());
    CHECK(First.Consumed() == Second.Consumed());
    CHECK(First.Consumed() > 0);
}

TEST_CASE("The order a script is written in doesn't change the result")
{
    const TwoLaneRig Rig = MakeTwoLaneRig(2);
    const std::vector<Action> Script = MakeJamAndRecoverScript(Rig);
    const std::vector<Action> Reversed(Script.rbegin(), Script.rend());

    CHECK(HashAfter(400, Rig, Script) == HashAfter(400, Rig, Reversed));
}

TEST_CASE("A different script gives a different state")
{
    const TwoLaneRig Rig = MakeTwoLaneRig(2);
    std::vector<Action> LateRestart = MakeJamAndRecoverScript(Rig);
    LateRestart[2].Tick = 130;

    CHECK(HashAfter(400, Rig, MakeJamAndRecoverScript(Rig)) != HashAfter(400, Rig, LateRestart));
}
