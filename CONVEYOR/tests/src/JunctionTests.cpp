#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* Source -> 1 cell -> Splitter, the splitter's outputs are left to the caller */
NodeIndex AddSplitterFedEveryTick(Network& Net)
{
    const NodeIndex Src = Net.AddSource();
    const NodeIndex Feed = Net.AddSegment(1);
    const NodeIndex Split = Net.AddSplitter();
    REQUIRE(Net.Link(Src, 0, Feed, 0) == Result::Ok);
    REQUIRE(Net.Link(Feed, 0, Split, 0) == Result::Ok);
    return Split;
}

/* SrcA -> A -> Merger input 0, (SrcB ->) B -> Merger input 1, Merger -> 1 cell -> Sink. SrcA makes an item every tick */
struct MergerRig
{
    Network Net;
    NodeIndex A = InvalidIndex;
    NodeIndex B = InvalidIndex;
    NodeIndex Merge = InvalidIndex;
};

MergerRig MakeMergerRig(bool bFeedB, std::int32_t PeriodB = 1, std::int32_t SinkPeriod = 1)
{
    MergerRig Rig;
    Network& Net = Rig.Net;
    const NodeIndex SrcA = Net.AddSource();
    Rig.A = Net.AddSegment(1);
    Rig.B = Net.AddSegment(1);
    Rig.Merge = Net.AddMerger();
    const NodeIndex Out = Net.AddSegment(1);
    REQUIRE(Net.Link(SrcA, 0, Rig.A, 0) == Result::Ok);
    if (bFeedB)
    {
        REQUIRE(Net.Link(Net.AddSource(PeriodB), 0, Rig.B, 0) == Result::Ok);
    }
    REQUIRE(Net.Link(Rig.A, 0, Rig.Merge, 0) == Result::Ok);
    REQUIRE(Net.Link(Rig.B, 0, Rig.Merge, 1) == Result::Ok);
    REQUIRE(Net.Link(Rig.Merge, 0, Out, 0) == Result::Ok);
    REQUIRE(Net.Link(Out, 0, Net.AddSink(SinkPeriod), 0) == Result::Ok);
    return Rig;
}

/* Ticks once and returns the merger input that handed over an item, -1 if none did */
int TickAndSeeWhichInputMerged(Simulation& Sim, const MergerRig& Rig)
{
    const ItemId HeadA = Sim.Cells()[Rig.Net.Nodes()[Rig.A].FirstCell];
    const ItemId HeadB = Sim.Cells()[Rig.Net.Nodes()[Rig.B].FirstCell];
    Sim.Tick();

    const ItemId InMerger = Sim.Cells()[Rig.Net.Nodes()[Rig.Merge].FirstCell];
    if (InMerger == EmptyItem)
    {
        return -1;
    }
    if (InMerger == HeadA)
    {
        return 0;
    }
    return InMerger == HeadB ? 1 : -1;
}
}

TEST_CASE("Splitter has one input and two outputs")
{
    Network Net;
    const NodeIndex Split = Net.AddSplitter();
    const NodeIndex A = Net.AddSegment(1);
    const NodeIndex B = Net.AddSegment(1);

    CHECK(Net.Nodes()[Split].CellCount == 1);
    CHECK(Net.Link(Split, 0, A, 0) == Result::Ok);
    CHECK(Net.Link(Split, 1, B, 0) == Result::Ok);
    CHECK(Net.Link(Split, 2, B, 0) == Result::InvalidPort);
    CHECK(Net.Link(A, 0, Split, 1) == Result::InvalidPort);
}

TEST_CASE("Splitter alternates between free outputs")
{
    Network Net;
    const NodeIndex Split = AddSplitterFedEveryTick(Net);
    const NodeIndex A = Net.AddSegment(20);
    const NodeIndex B = Net.AddSegment(20);
    REQUIRE(Net.Link(Split, 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 1, B, 0) == Result::Ok);

    Simulation Sim(Net);
    for (int i = 0; i < 40; ++i)
    {
        Sim.Tick();
        const int InA = ItemsOnBelt(Sim, Net.Nodes()[A]);
        const int InB = ItemsOnBelt(Sim, Net.Nodes()[B]);
        CHECK(InA - InB >= -1);
        CHECK(InA - InB <= 1);
    }
    CHECK(ItemsOnBelt(Sim, Net.Nodes()[A]) > 0);
}

TEST_CASE("Splitter sends everything to the free output when the other is full")
{
    Network Net;
    const NodeIndex Split = AddSplitterFedEveryTick(Net);
    const NodeIndex A = Net.AddSegment(2);
    const NodeIndex B = Net.AddSegment(40);
    REQUIRE(Net.Link(Split, 0, A, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 1, B, 0) == Result::Ok);

    Simulation Sim(Net);
    Run(Sim, 60);
    CHECK(ItemsOnBelt(Sim, Net.Nodes()[A]) == 2);
    CHECK(ItemsOnBelt(Sim, Net.Nodes()[B]) > 10);
}

TEST_CASE("Splitter feeds sinks directly")
{
    Network Net;
    const NodeIndex Split = AddSplitterFedEveryTick(Net);
    REQUIRE(Net.Link(Split, 0, Net.AddSink(), 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 1, Net.AddSink(), 0) == Result::Ok);

    Simulation Sim(Net);
    Run(Sim, 50);
    CHECK(Sim.Consumed() > 0);
    CHECK(Sim.Produced() - Sim.Consumed() <= 2);
}

TEST_CASE("Merger has two inputs and one output")
{
    Network Net;
    const NodeIndex Merge = Net.AddMerger();
    const NodeIndex A = Net.AddSegment(1);
    const NodeIndex B = Net.AddSegment(1);
    const NodeIndex Out = Net.AddSegment(1);

    CHECK(Net.Nodes()[Merge].CellCount == 1);
    CHECK(Net.Link(A, 0, Merge, 0) == Result::Ok);
    CHECK(Net.Link(B, 0, Merge, 1) == Result::Ok);
    CHECK(Net.Link(Merge, 0, Out, 0) == Result::Ok);
    CHECK(Net.Link(Merge, 1, Out, 0) == Result::InvalidPort);
}

TEST_CASE("Merger alternates inputs when both are waiting")
{
    const MergerRig Rig = MakeMergerRig(true);
    Simulation Sim(Rig.Net);

    std::vector<int> Taken;
    for (int i = 0; i < 60; ++i)
    {
        const int Input = TickAndSeeWhichInputMerged(Sim, Rig);
        if (Input >= 0)
        {
            Taken.push_back(Input);
        }
    }
    REQUIRE(Taken.size() >= 10);
    for (std::size_t i = 1; i < Taken.size(); ++i)
    {
        CHECK(Taken[i] != Taken[i - 1]);
    }
}

TEST_CASE("Merger keeps taking the only fed input")
{
    const MergerRig Rig = MakeMergerRig(false);
    Simulation Sim(Rig.Net);

    int TakenFromA = 0;
    for (int i = 0; i < 60; ++i)
    {
        const int Input = TickAndSeeWhichInputMerged(Sim, Rig);
        CHECK(Input != 1);
        TakenFromA += Input == 0 ? 1 : 0;
    }
    CHECK(TakenFromA >= 10);
}

TEST_CASE("Merger splits a long run evenly when both inputs stay fed")
{
    // A slow sink keeps the merger's output backed up, the shares must stay even either way
    for (const std::int32_t SinkPeriod : {1, 3})
    {
        CAPTURE(SinkPeriod);
        const MergerRig Rig = MakeMergerRig(true, 1, SinkPeriod);
        Simulation Sim(Rig.Net);

        std::array<int, 2> Taken = {0, 0};
        for (int i = 0; i < 1000; ++i)
        {
            const int Input = TickAndSeeWhichInputMerged(Sim, Rig);
            if (Input >= 0)
            {
                ++Taken[Input];
            }
        }
        CHECK(Taken[0] + Taken[1] >= 300);
        CHECK(std::abs(Taken[0] - Taken[1]) <= 1);
    }
}

TEST_CASE("A slow merger input is never starved by a busy one")
{
    const MergerRig Rig = MakeMergerRig(true, 4);
    Simulation Sim(Rig.Net);

    std::array<int, 2> Taken = {0, 0};
    for (int i = 0; i < 1000; ++i)
    {
        const int Input = TickAndSeeWhichInputMerged(Sim, Rig);
        if (Input >= 0)
        {
            ++Taken[Input];
        }
    }
    // B's source fires on ticks 0, 4, 8... so 250 times, and every one of those items gets through
    CHECK(Taken[1] == 250);
    // The merger hands over an item every 2 ticks, A fills every slot B leaves
    CHECK(Taken[0] + Taken[1] == 500);
}
