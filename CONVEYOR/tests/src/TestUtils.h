#pragma once

#include <doctest/doctest.h>

#include <cstdint>
#include <set>

#include "ConveyorCore/Simulation.h"

/* Ticks a simulation or a factory Ticks times */
template <typename T>
void Run(T& Target, int Ticks)
{
    for (int i = 0; i < Ticks; ++i)
    {
        Target.Tick();
    }
}

inline int ItemsOnBelt(const ConveyorCore::Simulation& Sim, const ConveyorCore::Node& Belt)
{
    int Count = 0;
    for (ConveyorCore::CellIndex Cell = Belt.FirstCell; Cell < Belt.FirstCell + Belt.CellCount; ++Cell)
    {
        Count += Sim.Cells()[Cell] != ConveyorCore::EmptyItem ? 1 : 0;
    }
    return Count;
}

inline bool IsBeltFull(const ConveyorCore::Simulation& Sim, const ConveyorCore::Node& Belt)
{
    return ItemsOnBelt(Sim, Belt) == Belt.CellCount;
}

/* Every produced item is either on a belt or consumed, and no id shows up twice */
inline void CheckNoItemLostOrDuplicated(const ConveyorCore::Simulation& Sim)
{
    std::set<ConveyorCore::ItemId> OnBelts;
    for (const ConveyorCore::ItemId Item : Sim.Cells())
    {
        if (Item == ConveyorCore::EmptyItem)
        {
            continue;
        }
        CHECK(Item <= Sim.Produced());
        CHECK(OnBelts.insert(Item).second);
    }
    CHECK(Sim.Produced() == OnBelts.size() + Sim.Consumed());
}

/* Source -> Feed -> Splitter -> LaneA -> SinkA, Splitter -> LaneB -> SinkB */
struct TwoLaneRig
{
    ConveyorCore::Network Net;
    ConveyorCore::NodeIndex Src = ConveyorCore::InvalidIndex;
    ConveyorCore::NodeIndex LaneA = ConveyorCore::InvalidIndex;
    ConveyorCore::NodeIndex LaneB = ConveyorCore::InvalidIndex;
    ConveyorCore::NodeIndex SinkA = ConveyorCore::InvalidIndex;
    ConveyorCore::NodeIndex SinkB = ConveyorCore::InvalidIndex;
};

inline TwoLaneRig MakeTwoLaneRig(std::int32_t SinkBPeriod = 1)
{
    using namespace ConveyorCore;
    TwoLaneRig Rig;
    Network& Net = Rig.Net;
    Rig.Src = Net.AddSource();
    const NodeIndex Feed = Net.AddSegment(4);
    const NodeIndex Split = Net.AddSplitter();
    Rig.LaneA = Net.AddSegment(5);
    Rig.LaneB = Net.AddSegment(5);
    Rig.SinkA = Net.AddSink();
    Rig.SinkB = Net.AddSink(SinkBPeriod);
    REQUIRE(Net.Link(Rig.Src, 0, Feed, 0) == Result::Ok);
    REQUIRE(Net.Link(Feed, 0, Split, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 0, Rig.LaneA, 0) == Result::Ok);
    REQUIRE(Net.Link(Split, 1, Rig.LaneB, 0) == Result::Ok);
    REQUIRE(Net.Link(Rig.LaneA, 0, Rig.SinkA, 0) == Result::Ok);
    REQUIRE(Net.Link(Rig.LaneB, 0, Rig.SinkB, 0) == Result::Ok);
    return Rig;
}
