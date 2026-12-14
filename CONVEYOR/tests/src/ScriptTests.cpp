#include <doctest/doctest.h>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* Source -> 4 cells -> Sink */
struct LineRig
{
    Network Net;
    NodeIndex Src = InvalidIndex;
    NodeIndex Belt = InvalidIndex;
    NodeIndex Out = InvalidIndex;
};

LineRig MakeLineRig()
{
    LineRig Rig;
    Rig.Src = Rig.Net.AddSource();
    Rig.Belt = Rig.Net.AddSegment(4);
    Rig.Out = Rig.Net.AddSink();
    REQUIRE(Rig.Net.Link(Rig.Src, 0, Rig.Belt, 0) == Result::Ok);
    REQUIRE(Rig.Net.Link(Rig.Belt, 0, Rig.Out, 0) == Result::Ok);
    return Rig;
}
}

TEST_CASE("Scripted actions run at the start of their tick")
{
    const LineRig Rig = MakeLineRig();
    Simulation Sim(Rig.Net);
    // Given out of order on purpose, the script sorts them by tick
    Sim.SetScript({{10, ActionKind::StartMachine, Rig.Src}, {0, ActionKind::StopMachine, Rig.Src}});

    Run(Sim, 10);
    CHECK(Sim.Produced() == 0);
    CHECK_FALSE(Sim.IsRunning(Rig.Src));

    // Tick 10 restarts the source before moves are decided, so it already produces on that tick
    Run(Sim, 1);
    CHECK(Sim.Produced() == 1);
}

TEST_CASE("Actions on the same tick run in the order given")
{
    const LineRig Rig = MakeLineRig();

    Simulation StopThenStart(Rig.Net);
    StopThenStart.SetScript({{5, ActionKind::StopMachine, Rig.Out}, {5, ActionKind::StartMachine, Rig.Out}});
    Simulation StartThenStop(Rig.Net);
    StartThenStop.SetScript({{5, ActionKind::StartMachine, Rig.Out}, {5, ActionKind::StopMachine, Rig.Out}});

    Run(StopThenStart, 6);
    Run(StartThenStop, 6);
    CHECK(StopThenStart.IsRunning(Rig.Out));
    CHECK_FALSE(StartThenStop.IsRunning(Rig.Out));
}

TEST_CASE("Actions on nodes that aren't machines are ignored")
{
    const LineRig Rig = MakeLineRig();
    Simulation Sim(Rig.Net);
    Sim.SetScript({{0, ActionKind::StopMachine, Rig.Belt}, {0, ActionKind::StopMachine, 42}});

    Run(Sim, 20);
    CHECK(Sim.Consumed() > 0);
}
