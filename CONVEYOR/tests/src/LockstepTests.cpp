#include <doctest/doctest.h>

#include <cstdint>
#include <random>
#include <vector>

#include "ConveyorCore/Simulation.h"

using namespace ConveyorCore;

namespace
{
struct RandomRig
{
    Network Net;
    std::vector<NodeIndex> Machines;
};

std::int32_t RandomUpTo(std::mt19937& Rng, std::int32_t Max)
{
    return 1 + static_cast<std::int32_t>(Rng() % static_cast<std::uint32_t>(Max));
}

/* Source -> Feed -> Splitter -> A -> SinkA, Splitter -> B -> SinkB */
RandomRig MakeRandomTwoLanes(std::mt19937& Rng)
{
    RandomRig Y;
    Network& Net = Y.Net;
    const NodeIndex Src = Net.AddSource(RandomUpTo(Rng, 3));
    const NodeIndex Feed = Net.AddSegment(RandomUpTo(Rng, 8));
    const NodeIndex Split = Net.AddSplitter();
    const NodeIndex A = Net.AddSegment(RandomUpTo(Rng, 8));
    const NodeIndex B = Net.AddSegment(RandomUpTo(Rng, 8));
    const NodeIndex SinkA = Net.AddSink(RandomUpTo(Rng, 4));
    const NodeIndex SinkB = Net.AddSink(RandomUpTo(Rng, 4));
    REQUIRE(Net.Link(Src, 0, Feed, 0) == Result::Ok);
    REQUIRE(Net.Link(Feed, 0, Split, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 1, B, 0) == Result::Ok);
    REQUIRE(Net.Link(A, 0, SinkA, 0) == Result::Ok);
    REQUIRE(Net.Link(B, 0, SinkB, 0) == Result::Ok);
    Y.Machines = {Src, SinkA, SinkB};
    return Y;
}

/* SrcA -> A -> Merger, SrcB -> B -> Merger, Merger -> Out -> Sink */
RandomRig MakeRandomMerge(std::mt19937& Rng)
{
    RandomRig Merge;
    Network& Net = Merge.Net;
    const NodeIndex SrcA = Net.AddSource(RandomUpTo(Rng, 3));
    const NodeIndex SrcB = Net.AddSource(RandomUpTo(Rng, 3));
    const NodeIndex A = Net.AddSegment(RandomUpTo(Rng, 6));
    const NodeIndex B = Net.AddSegment(RandomUpTo(Rng, 6));
    const NodeIndex Merger = Net.AddMerger(RandomUpTo(Rng, 3), RandomUpTo(Rng, 3));
    const NodeIndex Out = Net.AddSegment(RandomUpTo(Rng, 6));
    const NodeIndex End = Net.AddSink(RandomUpTo(Rng, 4));
    REQUIRE(Net.Link(SrcA, 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(SrcB, 0, B, 0) == Result::Ok);
    REQUIRE(Net.Link(A, 0, Merger, 0) == Result::Ok);
    REQUIRE(Net.Link(B, 0, Merger, 1) == Result::Ok);
    REQUIRE(Net.Link(Merger, 0, Out, 0) == Result::Ok);
    REQUIRE(Net.Link(Out, 0, End, 0) == Result::Ok);
    Merge.Machines = {SrcA, SrcB, End};
    return Merge;
}

/* Source -> Merger -> Ring -> Splitter, which sends back to the merger or out to the sink */
RandomRig MakeRandomRecirculation(std::mt19937& Rng)
{
    RandomRig Loop;
    Network& Net = Loop.Net;
    const NodeIndex Src = Net.AddSource(RandomUpTo(Rng, 3));
    const NodeIndex Merger = Net.AddMerger();
    const NodeIndex Ring = Net.AddSegment(RandomUpTo(Rng, 8));
    const NodeIndex Split = Net.AddSplitter();
    const NodeIndex Back = Net.AddSegment(RandomUpTo(Rng, 6));
    const NodeIndex Exit = Net.AddSegment(RandomUpTo(Rng, 4));
    const NodeIndex End = Net.AddSink(RandomUpTo(Rng, 4));
    REQUIRE(Net.Link(Src, 0, Merger, 0) == Result::Ok);
    REQUIRE(Net.Link(Merger, 0, Ring, 0) == Result::Ok);
    REQUIRE(Net.Link(Ring, 0, Split, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 0, Back, 0) == Result::Ok);
    REQUIRE(Net.Link(Back, 0, Merger, 1) == Result::Ok);
    REQUIRE(Net.Link(Split, 1, Exit, 0) == Result::Ok);
    REQUIRE(Net.Link(Exit, 0, End, 0) == Result::Ok);
    Loop.Machines = {Src, End};
    return Loop;
}

/* Stops and restarts machines at random ticks */
std::vector<Action> MakeRandomStopStartScript(std::mt19937& Rng, const RandomRig& Target, int Ticks)
{
    std::vector<Action> Script;
    for (int i = 0; i < 30; ++i)
    {
        Action Next;
        Next.Tick = Rng() % static_cast<std::uint32_t>(Ticks);
        Next.Kind = Rng() % 2 == 0 ? ActionKind::StopMachine : ActionKind::StartMachine;
        Next.Target = Target.Machines[Rng() % Target.Machines.size()];
        Script.push_back(Next);
    }
    return Script;
}

/* Runs the full and the active version side by side and compares them after every tick */
void CheckActiveMatchesFull(const RandomRig& Target, const std::vector<Action>& Script, int Ticks)
{
    Simulation Full(Target.Net);
    Simulation Active(Target.Net);
    Active.SetMode(TickMode::Active);
    Full.SetScript(Script);
    Active.SetScript(Script);

    for (int i = 0; i < Ticks; ++i)
    {
        Full.Tick();
        Active.Tick();
        REQUIRE(Full.StateHash() == Active.StateHash());
        REQUIRE(Active.CellsVisited() <= Full.CellsVisited());
    }
    CHECK(Full.Cells() == Active.Cells());
    CHECK(Full.Produced() == Active.Produced());
    CHECK(Full.Consumed() == Active.Consumed());
}
}

TEST_CASE("Active and full versions match tick by tick on a Y")
{
    for (std::uint32_t Seed = 1; Seed <= 25; ++Seed)
    {
        CAPTURE(Seed);
        std::mt19937 Rng(Seed);
        const RandomRig Y = MakeRandomTwoLanes(Rng);
        CheckActiveMatchesFull(Y, MakeRandomStopStartScript(Rng, Y, 400), 400);
    }
}

TEST_CASE("Active and full versions match tick by tick on a merger")
{
    for (std::uint32_t Seed = 1; Seed <= 25; ++Seed)
    {
        CAPTURE(Seed);
        std::mt19937 Rng(Seed);
        const RandomRig Merge = MakeRandomMerge(Rng);
        CheckActiveMatchesFull(Merge, MakeRandomStopStartScript(Rng, Merge, 400), 400);
    }
}

TEST_CASE("Active and full versions match tick by tick on a loop")
{
    for (std::uint32_t Seed = 1; Seed <= 25; ++Seed)
    {
        CAPTURE(Seed);
        std::mt19937 Rng(Seed);
        const RandomRig Loop = MakeRandomRecirculation(Rng);
        CheckActiveMatchesFull(Loop, MakeRandomStopStartScript(Rng, Loop, 400), 400);
    }
}

TEST_CASE("Switching version in the middle of a run changes nothing")
{
    std::mt19937 Rng(7);
    const RandomRig Loop = MakeRandomRecirculation(Rng);
    Simulation Full(Loop.Net);
    Simulation Switching(Loop.Net);

    for (int i = 0; i < 300; ++i)
    {
        if (i % 50 == 0)
        {
            Switching.SetMode(i % 100 == 0 ? TickMode::Active : TickMode::Full);
        }
        Full.Tick();
        Switching.Tick();
        REQUIRE(Full.StateHash() == Switching.StateHash());
    }
}

TEST_CASE("A blocked network costs the active version nothing")
{
    std::mt19937 Rng(3);
    const RandomRig Y = MakeRandomTwoLanes(Rng);
    Simulation Full(Y.Net);
    Simulation Active(Y.Net);
    Active.SetMode(TickMode::Active);
    for (const NodeIndex Sink : {Y.Machines[1], Y.Machines[2]})
    {
        REQUIRE(Full.SetRunning(Sink, false) == Result::Ok);
        REQUIRE(Active.SetRunning(Sink, false) == Result::Ok);
    }

    for (int i = 0; i < 200; ++i)
    {
        Full.Tick();
        Active.Tick();
    }
    // Every belt is full and asleep, only the source is still checked and it owns no cell
    CHECK(Full.CellsVisited() == static_cast<std::uint32_t>(Y.Net.CellCount()));
    CHECK(Active.CellsVisited() == 0);

    // Restarting a sink wakes the jam up again
    REQUIRE(Full.SetRunning(Y.Machines[1], true) == Result::Ok);
    REQUIRE(Active.SetRunning(Y.Machines[1], true) == Result::Ok);
    for (int i = 0; i < 100; ++i)
    {
        Full.Tick();
        Active.Tick();
        REQUIRE(Full.StateHash() == Active.StateHash());
    }
    CHECK(Active.Consumed() > 0);
}
